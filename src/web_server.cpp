#include "web_server.h"
#include "web_ui.h"
#include "config.h"
#include "blocklist.h"
#include "stats.h"
#include "dns_server.h"

#include <WebServer.h>
#include <WiFi.h>
#include <Update.h>
#include <esp_partition.h>

WebDashboardServer gWebServer;
static WebServer sHttp(80);
static volatile uint32_t sRebootAtMs = 0;

static bool sOtaOk = false;
static String sOtaErr;
static size_t sBlWritten = 0;
static size_t sBlErasedTo = 0;
static size_t sBlExpectedBytes = 0;
static uint32_t sBlCount = 0;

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

    // Web OTA: Firmware upload (.bin)
    sHttp.on(
        "/api/ota/firmware", HTTP_POST,
        []() {
            if (sOtaOk && !Update.hasError()) {
                sendJson("{\"ok\":true,\"rebooting\":true}");
                sRebootAtMs = millis() + 800;
            } else {
                String msg = sOtaErr.length() ? sOtaErr : String(Update.errorString());
                sendJson("{\"ok\":false,\"error\":\"" + StatsManager::jsonEscape(msg.c_str()) + "\"}", 400);
            }
        },
        []() {
            HTTPUpload& upload = sHttp.upload();
            if (upload.status == UPLOAD_FILE_START) {
                sOtaOk = true;
                sOtaErr = "";
                Serial.printf("[OTA] Starting firmware update: %s\n", upload.filename.c_str());
                if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
                    sOtaOk = false;
                    sOtaErr = Update.errorString();
                }
            } else if (upload.status == UPLOAD_FILE_WRITE && sOtaOk) {
                if (upload.totalSize == 0 && (upload.currentSize < 1 || upload.buf[0] != 0xE9)) {
                    sOtaOk = false;
                    sOtaErr = "Invalid ESP32 firmware image (bad magic byte)";
                    Update.abort();
                    return;
                }
                if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
                    sOtaOk = false;
                    sOtaErr = Update.errorString();
                }
            } else if (upload.status == UPLOAD_FILE_END && sOtaOk) {
                if (!Update.end(true)) {
                    sOtaOk = false;
                    sOtaErr = Update.errorString();
                } else {
                    Serial.printf("[OTA] Firmware update complete (%u bytes)\n", upload.totalSize);
                }
            } else if (upload.status == UPLOAD_FILE_ABORTED) {
                Update.abort();
                sOtaOk = false;
                sOtaErr = "Upload aborted";
            }
        });

    // Web OTA: Blocklist binary upload (blocklist.bin)
    sHttp.on(
        "/api/ota/blocklist", HTTP_POST,
        []() {
            if (sOtaOk) {
                sendJson("{\"ok\":true,\"count\":" + String(sBlCount) + ",\"rebooting\":true}");
                sRebootAtMs = millis() + 800;
            } else {
                sendJson("{\"ok\":false,\"error\":\"" + StatsManager::jsonEscape(sOtaErr.c_str()) + "\"}", 400);
            }
        },
        []() {
            HTTPUpload& upload = sHttp.upload();
            const esp_partition_t* part = gBlocklist.partition();
            if (upload.status == UPLOAD_FILE_START) {
                sOtaOk = (part != nullptr);
                sOtaErr = part ? "" : "Blocklist partition not found";
                sBlWritten = 0;
                sBlErasedTo = 0;
                sBlExpectedBytes = 0;
                sBlCount = 0;
                Serial.printf("[OTA] Starting blocklist update: %s\n", upload.filename.c_str());
            } else if (upload.status == UPLOAD_FILE_WRITE && sOtaOk) {
                if (sBlWritten == 0) {
                    if (upload.currentSize < sizeof(BlocklistHeader)) {
                        sOtaOk = false;
                        sOtaErr = "File too small for EHBL header";
                        return;
                    }
                    BlocklistHeader hdr{};
                    memcpy(&hdr, upload.buf, sizeof(hdr));
                    size_t expected = sizeof(BlocklistHeader) + static_cast<size_t>(hdr.count) * sizeof(uint64_t);
                    if (hdr.magic != 0x4548424C || hdr.version != 1 || hdr.count == 0 || expected > part->size) {
                        sOtaOk = false;
                        sOtaErr = "Invalid blocklist.bin header or exceeds partition size";
                        return;
                    }
                    sBlExpectedBytes = expected;
                    sBlCount = hdr.count;
                    gBlocklist.prepareForFlashWrite();
                }
                if (sBlWritten + upload.currentSize > part->size) {
                    sOtaOk = false;
                    sOtaErr = "Blocklist exceeds partition size";
                    return;
                }
                // Erase 4KB sectors on demand as data streams in
                size_t neededEnd = (sBlWritten + upload.currentSize + 4095) & ~static_cast<size_t>(4095);
                if (neededEnd > part->size) neededEnd = part->size;
                if (neededEnd > sBlErasedTo) {
                    esp_err_t err = esp_partition_erase_range(part, sBlErasedTo, neededEnd - sBlErasedTo);
                    if (err != ESP_OK) {
                        sOtaOk = false;
                        sOtaErr = "Flash erase failed";
                        return;
                    }
                    sBlErasedTo = neededEnd;
                }
                esp_err_t err = esp_partition_write(part, sBlWritten, upload.buf, upload.currentSize);
                if (err != ESP_OK) {
                    sOtaOk = false;
                    sOtaErr = "Flash write failed";
                    return;
                }
                sBlWritten += upload.currentSize;
            } else if (upload.status == UPLOAD_FILE_END && sOtaOk) {
                if (sBlExpectedBytes == 0 || sBlWritten != sBlExpectedBytes) {
                    sOtaOk = false;
                    sOtaErr = "Incomplete blocklist upload";
                } else {
                    Serial.printf("[OTA] Blocklist updated (%u domains, %u bytes)\n", sBlCount, sBlWritten);
                }
            } else if (upload.status == UPLOAD_FILE_ABORTED) {
                sOtaOk = false;
                sOtaErr = "Upload aborted";
            }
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
