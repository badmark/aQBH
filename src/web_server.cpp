#include "web_server.h"
#include "web_ui.h"
#include "config.h"
#include "blocklist.h"
#include "stats.h"
#include "dns_server.h"

#include <WebServer.h>
#include <WiFi.h>

WebDashboardServer gWebServer;
static WebServer sHttp(80);
static volatile uint32_t sRebootAtMs = 0;

static void sendJson(const String& body, int code = 200) {
    sHttp.sendHeader("Cache-Control", "no-store");
    sHttp.send(code, "application/json", body);
}

void WebDashboardServer::begin() {
    sHttp.on("/", HTTP_GET, []() {
        sHttp.sendHeader("Cache-Control", "no-cache");
        sHttp.send_P(200, "text/html", WEB_UI_HTML);
    });

    sHttp.on("/favicon.svg", HTTP_GET, []() {
        sHttp.sendHeader("Cache-Control", "public, max-age=86400");
        sHttp.send_P(200, "image/svg+xml", AQBH_FAVICON_SVG);
    });

    sHttp.on("/api/stats", HTTP_GET, []() {
        sendJson(gStats.buildStatsJson());
    });

    sHttp.on("/api/stats/reset", HTTP_POST, []() {
        gStats.reset();
        sendJson("{\"ok\":true}");
    });

    sHttp.on("/api/queries", HTTP_GET, []() {
        sendJson(gStats.buildQueriesJson());
    });

    sHttp.on("/api/toggle", HTTP_POST, []() {
        if (sHttp.hasArg("minutes")) {
            uint32_t mins = static_cast<uint32_t>(sHttp.arg("minutes").toInt());
            if (mins > 0) {
                gPauseUntilMs = millis() + mins * 60000UL;
                gConfig.blockingEnabled = true;
            } else {
                gPauseUntilMs = 0;
            }
        } else if (sHttp.hasArg("enabled")) {
            gConfig.blockingEnabled = (sHttp.arg("enabled") == "1");
            gPauseUntilMs = 0;
            gConfig.save();
        }
        sendJson("{\"ok\":true}");
    });

    sHttp.on("/api/lists", HTTP_GET, []() {
        auto blocks = gBlocklist.getCustomBlocks();
        auto allows = gBlocklist.getCustomAllows();
        String json = "{\"block\":[";
        for (size_t i = 0; i < blocks.size(); ++i) {
            if (i > 0) json += ",";
            json += "\"" + StatsManager::jsonEscape(blocks[i].c_str()) + "\"";
        }
        json += "],\"allow\":[";
        for (size_t i = 0; i < allows.size(); ++i) {
            if (i > 0) json += ",";
            json += "\"" + StatsManager::jsonEscape(allows[i].c_str()) + "\"";
        }
        json += "]}";
        sendJson(json);
    });

    sHttp.on("/api/lists/add", HTTP_POST, []() {
        String kind = sHttp.arg("kind");
        String domain = sHttp.arg("domain");
        bool ok = false;
        if (kind == "block") ok = gBlocklist.addCustomBlock(domain);
        else if (kind == "allow") ok = gBlocklist.addCustomAllow(domain);
        sendJson(ok ? "{\"ok\":true}" : "{\"ok\":false}", ok ? 200 : 400);
    });

    sHttp.on("/api/lists/remove", HTTP_POST, []() {
        String kind = sHttp.arg("kind");
        String domain = sHttp.arg("domain");
        bool ok = false;
        if (kind == "block") ok = gBlocklist.removeCustomBlock(domain);
        else if (kind == "allow") ok = gBlocklist.removeCustomAllow(domain);
        sendJson(ok ? "{\"ok\":true}" : "{\"ok\":false}", ok ? 200 : 400);
    });

    sHttp.on("/api/settings", HTTP_GET, []() {
        String json = "{";
        json += "\"ssid\":\"" + StatsManager::jsonEscape(gConfig.wifiSsid.c_str()) + "\"";
        json += ",\"use_static\":" + String(gConfig.useStaticIp ? "true" : "false");
        json += ",\"static_ip\":\"" + StatsManager::jsonEscape(gConfig.staticIp.c_str()) + "\"";
        json += ",\"static_gw\":\"" + StatsManager::jsonEscape(gConfig.staticGw.c_str()) + "\"";
        json += ",\"static_mk\":\"" + StatsManager::jsonEscape(gConfig.staticMask.c_str()) + "\"";
        json += ",\"upstream1\":\"" + StatsManager::jsonEscape(gConfig.upstream1.c_str()) + "\"";
        json += ",\"upstream2\":\"" + StatsManager::jsonEscape(gConfig.upstream2.c_str()) + "\"";
        json += ",\"blocking_mode\":" + String(gConfig.blockingMode);
        json += "}";
        sendJson(json);
    });

    sHttp.on("/api/settings", HTTP_POST, []() {
        if (sHttp.hasArg("ssid") && sHttp.arg("ssid").length() > 0) {
            gConfig.wifiSsid = sHttp.arg("ssid");
        }
        if (sHttp.hasArg("pass") && sHttp.arg("pass").length() > 0) {
            gConfig.wifiPass = sHttp.arg("pass");
        }
        if (sHttp.hasArg("use_static")) {
            gConfig.useStaticIp = (sHttp.arg("use_static") == "1");
        }
        if (sHttp.hasArg("static_ip") && sHttp.arg("static_ip").length() > 0) {
            gConfig.staticIp = sHttp.arg("static_ip");
        }
        if (sHttp.hasArg("static_gw") && sHttp.arg("static_gw").length() > 0) {
            gConfig.staticGw = sHttp.arg("static_gw");
        }
        if (sHttp.hasArg("static_mk") && sHttp.arg("static_mk").length() > 0) {
            gConfig.staticMask = sHttp.arg("static_mk");
        }
        if (sHttp.hasArg("upstream1") && sHttp.arg("upstream1").length() > 0) {
            gConfig.upstream1 = sHttp.arg("upstream1");
        }
        if (sHttp.hasArg("upstream2")) {
            gConfig.upstream2 = sHttp.arg("upstream2");
        }
        if (sHttp.hasArg("blocking_mode")) {
            gConfig.blockingMode = static_cast<uint8_t>(sHttp.arg("blocking_mode").toInt());
        }
        gConfig.save();
        gDnsServer.updateUpstreams(gConfig.upstream1, gConfig.upstream2);
        sendJson("{\"ok\":true,\"rebooting\":true}");
        sRebootAtMs = millis() + 800;
    });

    sHttp.on("/api/wifi/scan", HTTP_GET, []() {
        int n = WiFi.scanNetworks(false, false);
        String json = "{\"networks\":[";
        bool first = true;
        for (int i = 0; i < n && i < 15; ++i) {
            String ssid = WiFi.SSID(i);
            if (ssid.length() == 0) continue;
            if (!first) json += ",";
            first = false;
            json += "{\"ssid\":\"" + StatsManager::jsonEscape(ssid.c_str()) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
        }
        json += "]}";
        WiFi.scanDelete();
        sendJson(json);
    });

    sHttp.on("/api/reboot", HTTP_POST, []() {
        sendJson("{\"ok\":true}");
        sRebootAtMs = millis() + 500;
    });

    // Captive portal detection handlers (Android, iOS, Windows)
    auto captiveRedirect = []() {
        if (gApMode) {
            sHttp.sendHeader("Location", "http://192.168.4.1/", true);
            sHttp.send(302, "text/plain", "");
        } else {
            sHttp.send(404, "text/plain", "Not Found");
        }
    };
    sHttp.on("/generate_204", HTTP_GET, captiveRedirect);
    sHttp.on("/hotspot-detect.html", HTTP_GET, captiveRedirect);
    sHttp.on("/ncsi.txt", HTTP_GET, captiveRedirect);
    sHttp.on("/connecttest.txt", HTTP_GET, captiveRedirect);
    sHttp.onNotFound(captiveRedirect);

    sHttp.begin();
    Serial.println("[HTTP] Web dashboard listening on port 80");
}

void WebDashboardServer::handleClient() {
    sHttp.handleClient();
    if (sRebootAtMs != 0 && static_cast<int32_t>(millis() - sRebootAtMs) >= 0) {
        ESP.restart();
    }
}
