#include "dns_server.h"
#include "config.h"
#include "blocklist.h"
#include "stats.h"

#include <WiFi.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <cstring>

DnsBlackholeServer gDnsServer;

static constexpr size_t MAX_DNS_PKT = 512;
static constexpr size_t PENDING_SLOTS = 32;
static constexpr uint32_t RETRY_MS = 1200;
static constexpr uint32_t TIMEOUT_MS = 3500;

struct PendingQuery {
    bool active = false;
    uint16_t origId = 0;
    uint16_t upId = 0;
    struct sockaddr_in clientAddr{};
    uint32_t sentMs = 0;
    uint8_t retries = 0;
    uint16_t pktLen = 0;
    uint8_t pkt[MAX_DNS_PKT]{};
};

static PendingQuery sPending[PENDING_SLOTS];

static bool parseDnsQuestion(const uint8_t* buf, int len, char* domainOut, size_t domainCap,
                             uint16_t& qtype, uint16_t& qclass, int& questionEnd) {
    if (len < 12) return false;
    // Must be a query (QR == 0)
    if (buf[2] & 0x80) return false;
    uint16_t qdcount = (static_cast<uint16_t>(buf[4]) << 8) | buf[5];
    if (qdcount == 0) return false;

    int pos = 12;
    size_t outPos = 0;
    while (pos < len) {
        uint8_t labelLen = buf[pos++];
        if (labelLen == 0) break;
        // Compression pointers aren't valid in the first question; reject malformed packets
        if ((labelLen & 0xC0) != 0) return false;
        if (pos + labelLen > len) return false;
        if (outPos > 0) {
            if (outPos + 1 >= domainCap) return false;
            domainOut[outPos++] = '.';
        }
        if (outPos + labelLen >= domainCap) return false;
        for (int i = 0; i < labelLen; ++i) {
            char c = static_cast<char>(buf[pos++]);
            if (c >= 'A' && c <= 'Z') c += 32;
            domainOut[outPos++] = c;
        }
    }
    if (pos + 4 > len) return false;
    domainOut[outPos] = '\0';
    qtype = (static_cast<uint16_t>(buf[pos]) << 8) | buf[pos + 1];
    qclass = (static_cast<uint16_t>(buf[pos + 2]) << 8) | buf[pos + 3];
    questionEnd = pos + 4;
    return outPos > 0;
}

void DnsBlackholeServer::updateUpstreams(const String& up1, const String& up2) {
    IPAddress ip1, ip2;
    if (ip1.fromString(up1)) {
        _upstream1Ip = static_cast<uint32_t>(ip1);
    } else {
        IPAddress fallback(1, 1, 1, 1);
        _upstream1Ip = static_cast<uint32_t>(fallback);
    }
    if (up2.length() > 0 && ip2.fromString(up2)) {
        _upstream2Ip = static_cast<uint32_t>(ip2);
    } else {
        _upstream2Ip = 0;
    }
}

bool DnsBlackholeServer::begin() {
    updateUpstreams(gConfig.upstream1, gConfig.upstream2);

    _listenSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (_listenSock < 0) {
        Serial.printf("[DNS] Failed to create listen socket (errno=%d)\n", errno);
        return false;
    }

    int reuse = 1;
    setsockopt(_listenSock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    int flags = fcntl(_listenSock, F_GETFL, 0);
    fcntl(_listenSock, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_in bindAddr{};
    bindAddr.sin_family = AF_INET;
    bindAddr.sin_port = htons(53);
    bindAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(_listenSock, reinterpret_cast<struct sockaddr*>(&bindAddr), sizeof(bindAddr)) < 0) {
        Serial.printf("[DNS] Failed to bind UDP port 53 (errno=%d)\n", errno);
        close(_listenSock);
        _listenSock = -1;
        return false;
    }

    _upstreamSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (_upstreamSock < 0) {
        Serial.printf("[DNS] Failed to create upstream socket (errno=%d)\n", errno);
        close(_listenSock);
        _listenSock = -1;
        return false;
    }
    flags = fcntl(_upstreamSock, F_GETFL, 0);
    fcntl(_upstreamSock, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_in upBind{};
    upBind.sin_family = AF_INET;
    upBind.sin_port = htons(0);
    upBind.sin_addr.s_addr = htonl(INADDR_ANY);
    bind(_upstreamSock, reinterpret_cast<struct sockaddr*>(&upBind), sizeof(upBind));

    BaseType_t ok = xTaskCreate(taskEntry, "dns_task", 8192, this, 2, nullptr);
    if (ok != pdPASS) {
        Serial.println("[DNS] Failed to create DNS task");
        return false;
    }
    Serial.printf("[DNS] Server listening on UDP port 53 (fd=%d, up=%d)\n", _listenSock, _upstreamSock);
    return true;
}

void DnsBlackholeServer::taskEntry(void* arg) {
    static_cast<DnsBlackholeServer*>(arg)->runLoop();
}

int DnsBlackholeServer::buildReplyHeaderAndQuestion(const uint8_t* req, int questionEnd,
                                                    uint8_t* resp, uint8_t rcode, uint16_t ancount) {
    if (questionEnd > static_cast<int>(MAX_DNS_PKT - 32)) return -1;
    memcpy(resp, req, questionEnd);
    // Flags: QR=1, Opcode=0, AA=0, TC=0, RD=preserved
    resp[2] = 0x80 | (req[2] & 0x01);
    // RA=1, Z=0, RCODE=rcode
    resp[3] = 0x80 | (rcode & 0x0F);
    // QDCOUNT = 1
    resp[4] = 0;
    resp[5] = 1;
    // ANCOUNT
    resp[6] = (ancount >> 8) & 0xFF;
    resp[7] = ancount & 0xFF;
    // NSCOUNT = 0, ARCOUNT = 0
    resp[8] = 0;
    resp[9] = 0;
    resp[10] = 0;
    resp[11] = 0;
    return questionEnd;
}

void DnsBlackholeServer::sendIpReply(const uint8_t* req, int questionEnd, uint16_t qtype,
                                     const uint8_t* ipBytes, int ipLen, uint32_t ttl,
                                     const struct sockaddr_in& clientAddr) {
    uint8_t resp[MAX_DNS_PKT];
    int pos = buildReplyHeaderAndQuestion(req, questionEnd, resp, 0, 1);
    if (pos < 0 || pos + 12 + ipLen > static_cast<int>(MAX_DNS_PKT)) return;

    // Name pointer to offset 12 (0xC00C)
    resp[pos++] = 0xC0;
    resp[pos++] = 0x0C;
    // TYPE
    resp[pos++] = (qtype >> 8) & 0xFF;
    resp[pos++] = qtype & 0xFF;
    // CLASS = IN (1)
    resp[pos++] = 0x00;
    resp[pos++] = 0x01;
    // TTL
    resp[pos++] = (ttl >> 24) & 0xFF;
    resp[pos++] = (ttl >> 16) & 0xFF;
    resp[pos++] = (ttl >> 8) & 0xFF;
    resp[pos++] = ttl & 0xFF;
    // RDLENGTH
    resp[pos++] = (ipLen >> 8) & 0xFF;
    resp[pos++] = ipLen & 0xFF;
    // RDATA
    memcpy(resp + pos, ipBytes, ipLen);
    pos += ipLen;

    sendto(_listenSock, resp, pos, 0,
           reinterpret_cast<const struct sockaddr*>(&clientAddr), sizeof(clientAddr));
}

void DnsBlackholeServer::sendEmptyReply(const uint8_t* req, int questionEnd, uint8_t rcode,
                                        const struct sockaddr_in& clientAddr) {
    uint8_t resp[MAX_DNS_PKT];
    int pos = buildReplyHeaderAndQuestion(req, questionEnd, resp, rcode, 0);
    if (pos < 0) return;
    sendto(_listenSock, resp, pos, 0,
           reinterpret_cast<const struct sockaddr*>(&clientAddr), sizeof(clientAddr));
}

void DnsBlackholeServer::handleClientPacket(uint8_t* buf, int len, const struct sockaddr_in& clientAddr) {
    char domain[256];
    uint16_t qtype = 0, qclass = 0;
    int questionEnd = 0;

    if (!parseDnsQuestion(buf, len, domain, sizeof(domain), qtype, qclass, questionEnd)) {
        return;
    }

    // In AP Setup Mode (captive portal): resolve all A queries to 192.168.4.1
    if (gApMode) {
        if (qtype == 1 && qclass == 1) {
            IPAddress apIp = WiFi.softAPIP();
            uint8_t ip4[4] = {apIp[0], apIp[1], apIp[2], apIp[3]};
            sendIpReply(buf, questionEnd, 1, ip4, 4, 30, clientAddr);
        } else {
            sendEmptyReply(buf, questionEnd, 0, clientAddr);
        }
        return;
    }

    // Local hostname convenience: aqbh.lan / aqbh.local -> ESP32's own IP
    if (strcmp(domain, "aqbh.lan") == 0 || strcmp(domain, "aqbh.local") == 0) {
        if (qtype == 1 && qclass == 1) {
            IPAddress localIp = WiFi.localIP();
            uint8_t ip4[4] = {localIp[0], localIp[1], localIp[2], localIp[3]};
            sendIpReply(buf, questionEnd, 1, ip4, 4, 60, clientAddr);
        } else {
            sendEmptyReply(buf, questionEnd, 0, clientAddr);
        }
        return;
    }

    uint32_t nowMs = millis();
    if (gPauseUntilMs != 0 && static_cast<int32_t>(gPauseUntilMs - nowMs) <= 0) {
        gPauseUntilMs = 0;
    }
    bool blockingActive = gConfig.blockingEnabled && (gPauseUntilMs == 0);

    BlockDecision decision = gBlocklist.checkDomain(domain, blockingActive);
    gStats.recordQuery(clientAddr.sin_addr.s_addr, domain, qtype, decision);

    if (decision == DECISION_BLOCKED_LIST || decision == DECISION_BLOCKED_CUSTOM) {
        if (gConfig.blockingMode == BLOCK_MODE_NXDOMAIN) {
            sendEmptyReply(buf, questionEnd, 3 /* NXDOMAIN */, clientAddr);
        } else {
            // Pi-hole NULL blocking mode: 0.0.0.0 for A, :: for AAAA, NODATA for other types
            if (qtype == 1 && qclass == 1) {
                static const uint8_t zero4[4] = {0, 0, 0, 0};
                sendIpReply(buf, questionEnd, 1, zero4, 4, 60, clientAddr);
            } else if (qtype == 28 && qclass == 1) {
                static const uint8_t zero16[16] = {0};
                sendIpReply(buf, questionEnd, 28, zero16, 16, 60, clientAddr);
            } else {
                sendEmptyReply(buf, questionEnd, 0 /* NOERROR / NODATA */, clientAddr);
            }
        }
        return;
    }

    // Forward allowed query to upstream DNS
    if (len > static_cast<int>(MAX_DNS_PKT)) return;

    int slotIdx = -1;
    int oldestIdx = 0;
    uint32_t oldestAge = 0;
    for (size_t i = 0; i < PENDING_SLOTS; ++i) {
        if (!sPending[i].active) {
            slotIdx = static_cast<int>(i);
            break;
        }
        uint32_t age = nowMs - sPending[i].sentMs;
        if (age >= oldestAge) {
            oldestAge = age;
            oldestIdx = static_cast<int>(i);
        }
    }
    if (slotIdx < 0) slotIdx = oldestIdx;

    PendingQuery& pq = sPending[slotIdx];
    pq.active = true;
    pq.origId = (static_cast<uint16_t>(buf[0]) << 8) | buf[1];
    pq.upId = _nextTxId++;
    if (_nextTxId == 0) _nextTxId = 1;
    pq.clientAddr = clientAddr;
    pq.sentMs = nowMs;
    pq.retries = 0;
    pq.pktLen = static_cast<uint16_t>(len);
    memcpy(pq.pkt, buf, len);
    pq.pkt[0] = (pq.upId >> 8) & 0xFF;
    pq.pkt[1] = pq.upId & 0xFF;

    struct sockaddr_in upAddr{};
    upAddr.sin_family = AF_INET;
    upAddr.sin_port = htons(53);
    upAddr.sin_addr.s_addr = _upstream1Ip;

    sendto(_upstreamSock, pq.pkt, pq.pktLen, 0,
           reinterpret_cast<const struct sockaddr*>(&upAddr), sizeof(upAddr));
}

void DnsBlackholeServer::handleUpstreamPacket(uint8_t* buf, int len) {
    if (len < 12) return;
    uint16_t upId = (static_cast<uint16_t>(buf[0]) << 8) | buf[1];
    for (size_t i = 0; i < PENDING_SLOTS; ++i) {
        if (sPending[i].active && sPending[i].upId == upId) {
            buf[0] = (sPending[i].origId >> 8) & 0xFF;
            buf[1] = sPending[i].origId & 0xFF;
            sendto(_listenSock, buf, len, 0,
                   reinterpret_cast<const struct sockaddr*>(&sPending[i].clientAddr),
                   sizeof(sPending[i].clientAddr));
            sPending[i].active = false;
            return;
        }
    }
}

void DnsBlackholeServer::checkTimeouts() {
    uint32_t nowMs = millis();
    for (size_t i = 0; i < PENDING_SLOTS; ++i) {
        if (!sPending[i].active) continue;
        uint32_t age = nowMs - sPending[i].sentMs;
        if (age >= TIMEOUT_MS) {
            sPending[i].active = false;
            gStats.recordTimeout();
        } else if (age >= RETRY_MS && sPending[i].retries == 0) {
            sPending[i].retries = 1;
            uint32_t targetIp = (_upstream2Ip != 0) ? _upstream2Ip : _upstream1Ip;
            struct sockaddr_in upAddr{};
            upAddr.sin_family = AF_INET;
            upAddr.sin_port = htons(53);
            upAddr.sin_addr.s_addr = targetIp;
            sendto(_upstreamSock, sPending[i].pkt, sPending[i].pktLen, 0,
                   reinterpret_cast<const struct sockaddr*>(&upAddr), sizeof(upAddr));
        }
    }
}

void DnsBlackholeServer::runLoop() {
    uint8_t buf[MAX_DNS_PKT];
    uint32_t lastCheckMs = 0;

    while (true) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(_listenSock, &rfds);
        FD_SET(_upstreamSock, &rfds);
        int maxFd = (_listenSock > _upstreamSock) ? _listenSock : _upstreamSock;

        struct timeval tv{};
        tv.tv_sec = 0;
        tv.tv_usec = 50000; // 50ms

        int ready = select(maxFd + 1, &rfds, nullptr, nullptr, &tv);
        if (ready < 0) {
            vTaskDelay(pdMS_TO_TICKS(5));
        } else if (ready > 0) {
            if (FD_ISSET(_listenSock, &rfds)) {
                while (true) {
                    struct sockaddr_in clientAddr{};
                    socklen_t addrLen = sizeof(clientAddr);
                    int n = recvfrom(_listenSock, buf, sizeof(buf), 0,
                                     reinterpret_cast<struct sockaddr*>(&clientAddr), &addrLen);
                    if (n <= 0) break;
                    handleClientPacket(buf, n, clientAddr);
                }
            }
            if (FD_ISSET(_upstreamSock, &rfds)) {
                while (true) {
                    struct sockaddr_in fromAddr{};
                    socklen_t addrLen = sizeof(fromAddr);
                    int n = recvfrom(_upstreamSock, buf, sizeof(buf), 0,
                                     reinterpret_cast<struct sockaddr*>(&fromAddr), &addrLen);
                    if (n <= 0) break;
                    handleUpstreamPacket(buf, n);
                }
            }
        }

        uint32_t nowMs = millis();
        if (nowMs - lastCheckMs >= 100) {
            lastCheckMs = nowMs;
            checkTimeouts();
        }
    }
}
