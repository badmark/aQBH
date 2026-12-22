#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include "config.h"
#include "blocklist.h"
#include "stats.h"
#include "dns_server.h"
#include "web_server.h"

AppConfig gConfig;
volatile uint32_t gPauseUntilMs = 0;
volatile bool gApMode = false;

static String sSerialLine;
static uint32_t sLastWifiCheckMs = 0;

static void startSetupAp() {
    gApMode = true;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP_STA);
#ifdef ESP32C3_SUPERMINI
    WiFi.setTxPower(WIFI_POWER_15dBm);
#endif
    WiFi.softAP("aQBH-Setup");
    delay(150);
    Serial.println();
    Serial.println("============================================");
    Serial.println("  aQBH Setup Mode (Captive Portal)");
    Serial.println("  1. Connect to Wi-Fi: aQBH-Setup");
    Serial.print  ("  2. Open browser:     http://");
    Serial.println(WiFi.softAPIP());
    Serial.println("  OR configure via USB Serial:");
    Serial.println("     wifi <SSID> <PASSWORD>");
    Serial.println("============================================");
}

static bool connectWifiSta() {
    if (gConfig.wifiSsid.length() == 0) {
        return false;
    }

    gApMode = false;
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("aqbh");
#ifdef ESP32C3_SUPERMINI
    // C3 Super Mini's compact ceramic antenna/regulator is much more reliable slightly below max TX power
    WiFi.setTxPower(WIFI_POWER_15dBm);
#endif
    WiFi.setSleep(false);  // Keep Wi-Fi latency low (<2ms) for DNS queries!

    if (gConfig.useStaticIp) {
        IPAddress ip, gw, mk, dns;
        if (ip.fromString(gConfig.staticIp) && gw.fromString(gConfig.staticGw) &&
            mk.fromString(gConfig.staticMask)) {
            dns.fromString(gConfig.upstream1);
            WiFi.config(ip, gw, mk, dns);
            Serial.printf("[WiFi] Using static IP %s (GW %s)\n",
                          gConfig.staticIp.c_str(), gConfig.staticGw.c_str());
        }
    }

    Serial.printf("[WiFi] Connecting to '%s'", gConfig.wifiSsid.c_str());
    WiFi.begin(gConfig.wifiSsid.c_str(), gConfig.wifiPass.c_str());

    uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startMs < 18000) {
        delay(250);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("============================================");
        Serial.println("  aQBH (ads Quantum Black Hole) is ONLINE!");
        Serial.print  ("  DNS Server IP:   ");
        Serial.println(WiFi.localIP());
        Serial.print  ("  Web Dashboard:   http://");
        Serial.println(WiFi.localIP());
        Serial.println("  mDNS Hostname:   http://aqbh.local");
        Serial.printf ("  Blocklist Size:  %u domains\n", gBlocklist.flashCount());
        Serial.printf ("  Upstream DNS:    %s / %s\n", gConfig.upstream1.c_str(), gConfig.upstream2.c_str());
        Serial.println("============================================");
        MDNS.begin("aqbh");
        MDNS.addService("http", "tcp", 80);
        return true;
    }

    Serial.println("[WiFi] Connection timed out; falling back to Setup AP.");
    return false;
}

static void printStatus() {
    Serial.println("--- aQBH Status ---");
    Serial.printf("Mode:       %s\n", gApMode ? "AP Setup (aQBH-Setup)" : "Wi-Fi STA");
    Serial.printf("IP:         %s\n", gApMode ? WiFi.softAPIP().toString().c_str() : WiFi.localIP().toString().c_str());
    Serial.printf("SSID:       %s\n", gConfig.wifiSsid.c_str());
    Serial.printf("Upstream:   %s, %s\n", gConfig.upstream1.c_str(), gConfig.upstream2.c_str());
    Serial.printf("Blocklist:  %u domains (mmap=%s)\n", gBlocklist.flashCount(), gBlocklist.isMmapActive() ? "yes" : "no");
    Serial.printf("Queries:    total=%u blocked=%u forwarded=%u timeouts=%u\n",
                  gStats.totalQueries(), gStats.blockedQueries(), gStats.forwardedQueries(), gStats.upstreamTimeouts());
    Serial.printf("Free Heap:  %u bytes\n", ESP.getFreeHeap());
    Serial.printf("Uptime:     %lu s\n", millis() / 1000UL);
}

static void handleSerialCommand(String line) {
    line.trim();
    if (line.length() == 0) return;

    int sp1 = line.indexOf(' ');
    String cmd = (sp1 < 0) ? line : line.substring(0, sp1);
    String rest = (sp1 < 0) ? "" : line.substring(sp1 + 1);
    cmd.toLowerCase();
    rest.trim();

    if (cmd == "help") {
        Serial.println("Commands:");
        Serial.println("  status                      Show status & stats");
        Serial.println("  wifi <ssid> <password>      Save Wi-Fi credentials & reboot");
        Serial.println("  static <ip> <gw> <mask>     Enable static IP & reboot");
        Serial.println("  dhcp                        Use DHCP & reboot");
        Serial.println("  dns <ip1> [ip2]             Set upstream DNS servers");
        Serial.println("  block <domain>              Add domain to custom blocklist");
        Serial.println("  allow <domain>              Add domain to custom allowlist");
        Serial.println("  test <domain>               Test if a domain is blocked");
        Serial.println("  reboot                      Reboot ESP32");
    } else if (cmd == "status") {
        printStatus();
    } else if (cmd == "wifi") {
        int sp = rest.indexOf(' ');
        if (sp < 0) {
            Serial.println("Usage: wifi <ssid> <password>");
            return;
        }
        gConfig.wifiSsid = rest.substring(0, sp);
        gConfig.wifiPass = rest.substring(sp + 1);
        gConfig.save();
        Serial.printf("Saved Wi-Fi SSID '%s'. Rebooting...\n", gConfig.wifiSsid.c_str());
        delay(300);
        ESP.restart();
    } else if (cmd == "static") {
        int s1 = rest.indexOf(' ');
        int s2 = (s1 >= 0) ? rest.indexOf(' ', s1 + 1) : -1;
        if (s1 < 0 || s2 < 0) {
            Serial.println("Usage: static <ip> <gw> <mask>");
            return;
        }
        gConfig.useStaticIp = true;
        gConfig.staticIp = rest.substring(0, s1);
        gConfig.staticGw = rest.substring(s1 + 1, s2);
        gConfig.staticMask = rest.substring(s2 + 1);
        gConfig.save();
        Serial.printf("Saved static IP %s. Rebooting...\n", gConfig.staticIp.c_str());
        delay(300);
        ESP.restart();
    } else if (cmd == "dhcp") {
        gConfig.useStaticIp = false;
        gConfig.save();
        Serial.println("Switched to DHCP. Rebooting...");
        delay(300);
        ESP.restart();
    } else if (cmd == "dns") {
        int sp = rest.indexOf(' ');
        if (sp < 0) {
            gConfig.upstream1 = rest;
            gConfig.upstream2 = "";
        } else {
            gConfig.upstream1 = rest.substring(0, sp);
            gConfig.upstream2 = rest.substring(sp + 1);
        }
        gConfig.save();
        gDnsServer.updateUpstreams(gConfig.upstream1, gConfig.upstream2);
        Serial.printf("Updated upstream DNS: %s / %s\n", gConfig.upstream1.c_str(), gConfig.upstream2.c_str());
    } else if (cmd == "block") {
        Serial.println(gBlocklist.addCustomBlock(rest) ? "Blocked." : "Invalid domain.");
    } else if (cmd == "allow") {
        Serial.println(gBlocklist.addCustomAllow(rest) ? "Allowed." : "Invalid domain.");
    } else if (cmd == "test") {
        BlockDecision d = gBlocklist.checkDomain(rest.c_str(), true);
        Serial.printf("test '%s' -> %s\n", rest.c_str(), StatsManager::decisionName(static_cast<uint8_t>(d)));
    } else if (cmd == "reboot") {
        Serial.println("Rebooting...");
        delay(200);
        ESP.restart();
    } else {
        Serial.printf("Unknown command '%s'. Type 'help'.\n", cmd.c_str());
    }
}

void setup() {
    Serial.begin(115200);
    delay(800);
    Serial.printf("\n[aQBH] Booting %s — ads Quantum Black Hole...\n", ESP.getChipModel());

    gConfig.load();
    gStats.begin();
    gBlocklist.begin();

    if (!connectWifiSta()) {
        startSetupAp();
    }

    gDnsServer.begin();
    gWebServer.begin();
    Serial.println("[aQBH] Ready. Type 'help' in serial monitor for CLI commands.");
}

void loop() {
    gWebServer.handleClient();

    // Handle USB-C Serial CLI
    while (Serial.available()) {
        char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (sSerialLine.length() > 0) {
                handleSerialCommand(sSerialLine);
                sSerialLine = "";
            }
        } else if (sSerialLine.length() < 160) {
            sSerialLine += c;
        }
    }

    // Reconnect Wi-Fi if STA drops
    if (!gApMode && millis() - sLastWifiCheckMs > 15000) {
        sLastWifiCheckMs = millis();
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("[WiFi] Disconnected, reconnecting...");
            WiFi.reconnect();
        }
    }

    delay(2);
}
