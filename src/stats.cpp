#include "stats.h"
#include "config.h"
#include <WiFi.h>
#include <algorithm>
#include <cstring>

StatsManager gStats;

void StatsManager::begin() {
    _mutex = xSemaphoreCreateMutex();
}

void StatsManager::reset() {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    _totalQueries = 0;
    _blockedQueries = 0;
    _forwardedQueries = 0;
    _upstreamTimeouts = 0;
    _logHead = 0;
    _logCount = 0;
    memset(_topBlocked, 0, sizeof(_topBlocked));
    memset(_topClients, 0, sizeof(_topClients));
    if (_mutex) xSemaphoreGive(_mutex);
}

void StatsManager::recordTimeout() {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    _upstreamTimeouts++;
    if (_mutex) xSemaphoreGive(_mutex);
}

void StatsManager::recordQuery(uint32_t clientIp, const char* domain, uint16_t qtype, BlockDecision decision) {
    bool isBlocked = (decision == DECISION_BLOCKED_LIST || decision == DECISION_BLOCKED_CUSTOM);

    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);

    _totalQueries++;
    if (isBlocked) {
        _blockedQueries++;
    } else {
        _forwardedQueries++;
    }

    // Ring buffer entry
    QueryLogEntry& e = _log[_logHead];
    e.uptimeSec = millis() / 1000;
    e.clientIp = clientIp;
    e.qtype = qtype;
    e.decision = static_cast<uint8_t>(decision);
    strncpy(e.domain, domain, sizeof(e.domain) - 1);
    e.domain[sizeof(e.domain) - 1] = '\0';
    _logHead = (_logHead + 1) % LOG_CAPACITY;
    if (_logCount < LOG_CAPACITY) _logCount++;

    // Update top blocked domains
    if (isBlocked) {
        int emptyIdx = -1;
        int minIdx = 0;
        bool found = false;
        for (size_t i = 0; i < TOP_DOMAINS_CAP; ++i) {
            if (_topBlocked[i].count == 0) {
                if (emptyIdx < 0) emptyIdx = static_cast<int>(i);
                continue;
            }
            if (strncmp(_topBlocked[i].domain, domain, sizeof(_topBlocked[i].domain) - 1) == 0) {
                _topBlocked[i].count++;
                found = true;
                break;
            }
            if (_topBlocked[i].count < _topBlocked[minIdx].count) {
                minIdx = static_cast<int>(i);
            }
        }
        if (!found) {
            int slot = (emptyIdx >= 0) ? emptyIdx : minIdx;
            strncpy(_topBlocked[slot].domain, domain, sizeof(_topBlocked[slot].domain) - 1);
            _topBlocked[slot].domain[sizeof(_topBlocked[slot].domain) - 1] = '\0';
            _topBlocked[slot].count = 1;
        }
    }

    // Update top clients
    int emptyClient = -1;
    int minClient = 0;
    bool clientFound = false;
    for (size_t i = 0; i < TOP_CLIENTS_CAP; ++i) {
        if (_topClients[i].count == 0) {
            if (emptyClient < 0) emptyClient = static_cast<int>(i);
            continue;
        }
        if (_topClients[i].clientIp == clientIp) {
            _topClients[i].count++;
            if (isBlocked) _topClients[i].blocked++;
            clientFound = true;
            break;
        }
        if (_topClients[i].count < _topClients[minClient].count) {
            minClient = static_cast<int>(i);
        }
    }
    if (!clientFound) {
        int slot = (emptyClient >= 0) ? emptyClient : minClient;
        _topClients[slot].clientIp = clientIp;
        _topClients[slot].count = 1;
        _topClients[slot].blocked = isBlocked ? 1 : 0;
    }

    if (_mutex) xSemaphoreGive(_mutex);
}

const char* StatsManager::qtypeName(uint16_t qtype) {
    switch (qtype) {
        case 1: return "A";
        case 2: return "NS";
        case 5: return "CNAME";
        case 6: return "SOA";
        case 12: return "PTR";
        case 15: return "MX";
        case 16: return "TXT";
        case 28: return "AAAA";
        case 33: return "SRV";
        case 64: return "SVCB";
        case 65: return "HTTPS";
        case 255: return "ANY";
        default: return "OTHER";
    }
}

const char* StatsManager::decisionName(uint8_t d) {
    switch (d) {
        case DECISION_BLOCKED_LIST: return "blocked";
        case DECISION_BLOCKED_CUSTOM: return "blocked_custom";
        case DECISION_ALLOWED_CUSTOM: return "allowed_custom";
        case DECISION_ALLOWED_PAUSED: return "paused";
        default: return "forwarded";
    }
}

String StatsManager::ipToString(uint32_t netOrderIp) {
    uint8_t b0 = netOrderIp & 0xFF;
    uint8_t b1 = (netOrderIp >> 8) & 0xFF;
    uint8_t b2 = (netOrderIp >> 16) & 0xFF;
    uint8_t b3 = (netOrderIp >> 24) & 0xFF;
    char buf[20];
    snprintf(buf, sizeof(buf), "%u.%u.%u.%u", b0, b1, b2, b3);
    return String(buf);
}

String StatsManager::jsonEscape(const char* s) {
    String out;
    if (!s) return out;
    out.reserve(strlen(s) + 8);
    for (; *s; ++s) {
        char c = *s;
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<uint8_t>(c) >= 0x20) {
            out += c;
        }
    }
    return out;
}

String StatsManager::buildStatsJson() const {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);

    uint32_t total = _totalQueries;
    uint32_t blocked = _blockedQueries;
    uint32_t forwarded = _forwardedQueries;
    uint32_t timeouts = _upstreamTimeouts;

    DomainCount domainsCopy[TOP_DOMAINS_CAP];
    memcpy(domainsCopy, _topBlocked, sizeof(domainsCopy));

    ClientCount clientsCopy[TOP_CLIENTS_CAP];
    memcpy(clientsCopy, _topClients, sizeof(clientsCopy));

    if (_mutex) xSemaphoreGive(_mutex);

    std::sort(domainsCopy, domainsCopy + TOP_DOMAINS_CAP,
              [](const DomainCount& a, const DomainCount& b) { return a.count > b.count; });
    std::sort(clientsCopy, clientsCopy + TOP_CLIENTS_CAP,
              [](const ClientCount& a, const ClientCount& b) { return a.count > b.count; });

    uint32_t nowMs = millis();
    bool paused = (gPauseUntilMs != 0 && static_cast<int32_t>(gPauseUntilMs - nowMs) > 0);
    bool active = gConfig.blockingEnabled && !paused;
    uint32_t pauseRemSec = paused ? (gPauseUntilMs - nowMs) / 1000 : 0;

    float pct = total > 0 ? (100.0f * static_cast<float>(blocked) / static_cast<float>(total)) : 0.0f;
    String ipStr = gApMode ? WiFi.softAPIP().toString() : WiFi.localIP().toString();

    String json;
    json.reserve(2048);
    json += "{";
    json += "\"total\":" + String(total);
    json += ",\"blocked\":" + String(blocked);
    json += ",\"forwarded\":" + String(forwarded);
    json += ",\"timeouts\":" + String(timeouts);
    json += ",\"percent\":" + String(pct, 1);
    json += ",\"blocklist_count\":" + String(gBlocklist.flashCount());
    json += ",\"mmap\":" + String(gBlocklist.isMmapActive() ? "true" : "false");
    json += ",\"blocking_active\":" + String(active ? "true" : "false");
    json += ",\"blocking_enabled\":" + String(gConfig.blockingEnabled ? "true" : "false");
    json += ",\"pause_remaining_sec\":" + String(pauseRemSec);
    json += ",\"uptime_sec\":" + String(nowMs / 1000);
    json += ",\"free_heap\":" + String(ESP.getFreeHeap());
#ifdef ESP32C3_SUPERMINI
    json += ",\"hardware\":\"ESP32-C3 Super Mini\"";
#else
    json += ",\"hardware\":\"" + jsonEscape(ESP.getChipModel()) + "\"";
#endif
    json += ",\"chip\":\"" + jsonEscape(ESP.getChipModel()) + "\"";
    json += ",\"ip\":\"" + ipStr + "\"";
    json += ",\"ssid\":\"" + jsonEscape(gApMode ? "aQBH-Setup (AP)" : gConfig.wifiSsid.c_str()) + "\"";
    json += ",\"rssi\":" + String(gApMode ? 0 : WiFi.RSSI());
    json += ",\"ap_mode\":" + String(gApMode ? "true" : "false");
    json += ",\"upstream1\":\"" + jsonEscape(gConfig.upstream1.c_str()) + "\"";
    json += ",\"upstream2\":\"" + jsonEscape(gConfig.upstream2.c_str()) + "\"";
    json += ",\"blocking_mode\":" + String(gConfig.blockingMode);

    json += ",\"top_blocked\":[";
    bool first = true;
    for (size_t i = 0; i < 12 && i < TOP_DOMAINS_CAP; ++i) {
        if (domainsCopy[i].count == 0) break;
        if (!first) json += ",";
        first = false;
        json += "{\"domain\":\"" + jsonEscape(domainsCopy[i].domain) + "\",\"count\":" + String(domainsCopy[i].count) + "}";
    }
    json += "]";

    json += ",\"top_clients\":[";
    first = true;
    for (size_t i = 0; i < 10 && i < TOP_CLIENTS_CAP; ++i) {
        if (clientsCopy[i].count == 0) break;
        if (!first) json += ",";
        first = false;
        json += "{\"ip\":\"" + ipToString(clientsCopy[i].clientIp) + "\",\"count\":" +
                String(clientsCopy[i].count) + ",\"blocked\":" + String(clientsCopy[i].blocked) + "}";
    }
    json += "]}";
    return json;
}

String StatsManager::buildQueriesJson() const {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);

    QueryLogEntry copy[LOG_CAPACITY];
    size_t count = _logCount;
    size_t head = _logHead;
    memcpy(copy, _log, sizeof(copy));

    if (_mutex) xSemaphoreGive(_mutex);

    uint32_t nowSec = millis() / 1000;
    String json;
    json.reserve(4096);
    json += "{\"uptime_sec\":" + String(nowSec) + ",\"queries\":[";
    for (size_t i = 0; i < count; ++i) {
        size_t idx = (head + LOG_CAPACITY - 1 - i) % LOG_CAPACITY;
        const QueryLogEntry& e = copy[idx];
        if (i > 0) json += ",";
        uint32_t age = (nowSec >= e.uptimeSec) ? (nowSec - e.uptimeSec) : 0;
        json += "{\"age\":" + String(age) +
                ",\"client\":\"" + ipToString(e.clientIp) +
                "\",\"domain\":\"" + jsonEscape(e.domain) +
                "\",\"type\":\"" + qtypeName(e.qtype) +
                "\",\"status\":\"" + decisionName(e.decision) + "\"}";
    }
    json += "]}";
    return json;
}
