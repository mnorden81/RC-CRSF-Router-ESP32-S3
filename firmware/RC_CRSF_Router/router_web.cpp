// router_web.cpp - CRSF-Router, siehe router_web.h
#include "router_web.h"
#include <WiFi.h>
#include <WebServer.h>
#include "router_config.h"
#include "webui.h"
#include "src/RC_Common/web_common.h"
#include "src/RC_Common/config_backup.h"
#include "src/RC_Common/funk_link.h"
#include "src/RC_Common/factory_reset.h"
#include "src/RC_Common/wifi_ap.h"   // RC_Common 1.10.2: DHCP ohne Router, Seite mit Zeitlimit

extern FunkLink funk;   // RC_CRSF_Router.ino (v0.4.0)

static WebServer server(80);
static bool      apActive = false;

static void sendJson(const String& s) { server.send(200, "application/json", s); }
static void sendError(const char* code) {
    server.send(400, "application/json", String("{\"ok\":false,\"error\":\"") + code + "\"}");
}

// v0.5.4: beide Leckfuehler (Port B = Platz 0, Port C = Platz 1)
static String leakConfigJsonAll() {
    return leakConfigJson(cfg.leak[0], 0) + "," + leakConfigJson(cfg.leak[1], 1);
}

static String configJson() {
    const RcCommonSettings& s = cfg.common;
    String j = "{\"type\":\"crsf-router\"";
    j += ",\"ssid\":\"" + webJsonEscape(s.ssid) + "\"";
    j += ",\"pass\":\"" + webJsonEscape(s.pass) + "\"";
    j += ",\"ip\":\"" + webJsonEscape(s.ip) + "\"";
    j += ",\"devName\":\"" + webJsonEscape(s.devName) + "\"";
    j += ",\"moduleAddr\":" + String(s.moduleAddr);
    j += ",\"wifiAuto\":" + String(s.wifiAuto ? "true" : "false");
    j += ",\"wifiTimeout\":" + String(s.wifiTimeout);
    j += ",\"wifiAlways\":" + String(s.wifiAlways ? "true" : "false");
    j += ",\"portb_role\":" + String(s.role[0]);
    j += ",\"portb_baud\":" + String(s.baud[0]);
    j += ",\"portc_role\":" + String(s.role[1]);
    j += ",\"portc_baud\":" + String(s.baud[1]);
    j += ",\"voltMode\":" + String(cfg.voltMode);
    j += ",\"voltCorr\":" + String(cfg.voltCorr);
    j += ",\"tempSend\":" + String(cfg.tempSend ? "true" : "false");
    j += ",\"sportId0\":" + String(cfg.sportPollId[0]);
    j += ",\"sportId1\":" + String(cfg.sportPollId[1]);
    j += ",\"sportSrc\":" + String(cfg.sportSrc);
    j += "," + leakConfigJsonAll();         // v0.4.5: Leckagesensor; v0.5.4: Port B (leak_*) und C (leak2_*)
    j += ",\"input\":" + String(cfg.input);
    j += ",\"funk_id\":" + String(cfg.funk.id) + ",\"funk_ch\":" + String(cfg.funk.ch);
    j += ",\"funk_pwr\":" + String(cfg.funk.pwr) + ",\"funk_rate\":" + String(cfg.funk.rateMs);
    j += ",\"funk_back\":" + String(cfg.funk.back ? "true" : "false");
    { char u[18]; funkUidText(cfg.funk, u, cfg.input == IN_WM); j += ",\"funk_uid\":\"" + String(u) + "\""; }   // v0.5.2
    j += ",\"outEnable\":" + String(cfg.outEnable ? "true" : "false");   // v0.5.0: Ausgaenge
    j += ",\"out\":\"" + outCfgString(cfg.out) + "\"";
    j += "}";
    return j;
}

static void copyStr(char* dst, size_t n, const String& v) {
    strncpy(dst, v.c_str(), n - 1);
    dst[n - 1] = '\0';
}

// Nur Schluessel, die im Body stehen, werden uebernommen (Teil-Updates aus
// den einzelnen Karten der Seite und kompletter Import gehen beide).
static void handleConfigPost() {
    String b = server.arg("plain");
    if (b.length() == 0 || b.length() > 4096) { sendError("bad_data"); return; }
    RcCommonSettings& s = cfg.common;
    int i; bool f; String t;
    if (webJsonString(b, "ssid", t) && t.length())    copyStr(s.ssid, sizeof(s.ssid), t);
    if (webJsonString(b, "pass", t) && t.length() >= 8) copyStr(s.pass, sizeof(s.pass), t);
    if (webJsonString(b, "ip", t) && t.length())      copyStr(s.ip, sizeof(s.ip), t);
    if (webJsonString(b, "devName", t) && t.length()) copyStr(s.devName, sizeof(s.devName), t);
    if (webJsonInt(b, "moduleAddr", i))  s.moduleAddr = i;
    if (webJsonBool(b, "wifiAuto", f))   s.wifiAuto = f;
    if (webJsonInt(b, "wifiTimeout", i)) s.wifiTimeout = (uint16_t)i;
    if (webJsonBool(b, "wifiAlways", f)) s.wifiAlways = f;
    if (webJsonInt(b, "portb_role", i))  s.role[0] = uartRoleClamp(i);
    if (webJsonInt(b, "portb_baud", i))  s.baud[0] = (uint32_t)i;
    if (webJsonInt(b, "portc_role", i))  s.role[1] = uartRoleClamp(i);
    if (webJsonInt(b, "portc_baud", i))  s.baud[1] = (uint32_t)i;
    if (webJsonInt(b, "voltMode", i))    cfg.voltMode = (uint8_t)i;
    if (webJsonInt(b, "voltCorr", i))    cfg.voltCorr = (int8_t)i;
    if (webJsonBool(b, "tempSend", f))   cfg.tempSend = f;
    if (webJsonInt(b, "sportId0", i))    cfg.sportPollId[0] = (uint8_t)i;
    if (webJsonInt(b, "sportId1", i))    cfg.sportPollId[1] = (uint8_t)i;
    if (webJsonInt(b, "sportSrc", i))    cfg.sportSrc = (uint8_t)i;   // cfgSave() prueft die Grenzen
    if (webJsonInt(b, "input", i))       cfg.input = (uint8_t)i;
    if (webJsonInt(b, "funk_id", i))     cfg.funk.id = (uint8_t)constrain(i, 1, 255);
    if (webJsonInt(b, "funk_ch", i))     cfg.funk.ch = (uint8_t)constrain(i, 1, 13);
    if (webJsonInt(b, "funk_pwr", i))    cfg.funk.pwr = (uint8_t)constrain(i, 2, 20);
    if (webJsonInt(b, "funk_rate", i))   cfg.funk.rateMs = (uint8_t)constrain(i, 0, 50);
    if (webJsonBool(b, "funk_back", f))  cfg.funk.back = f;
    if (webJsonString(b, "funk_phrase", t) && t.length()) {   // v0.5.2: Bindephrase -> UID (wie ELRS), nur die UID wird gespeichert
        uint8_t u[6]; wmUidFromPhrase(t.c_str(), u); funkSetPhraseUid(cfg.funk, cfg.input == IN_WM, u);   // RC_Common 1.12.2: WM getrennt
    }
    if (webJsonBool(b, "funk_phrase_clear", f) && f) {   // v0.5.3: Bindephrase loeschen -> wieder Kennung
        funkSetPhraseUid(cfg.funk, cfg.input == IN_WM, nullptr);
    }
    if (webJsonBool(b, "outEnable", f))  cfg.outEnable = f;   // v0.5.0: Ausgaenge
    if (webJsonString(b, "out", t) && !outCfgFromString(t, cfg.out)) { sendError("bad_data"); return; }
    leakConfigApply(b, cfg.leak[0], 0);  // v0.4.5: Leckagesensor, leak_test = 10 s Test-Alarm
    leakConfigApply(b, cfg.leak[1], 1);  // v0.5.4: Port C, leak2_*
    cfgSave();
    sendJson("{\"ok\":true}");
}

void webBegin() {
    server.on("/", HTTP_GET, []() { rcSendPage(server, "text/html", (const uint8_t*)WEBUI_HTML, strlen(WEBUI_HTML)); });   // RC_Common 1.10.2: 3 s Zeitlimit
    server.on("/api/status", HTTP_GET, []() { sendJson(routerStatusJson()); });
    server.on("/api/config", HTTP_GET, []() { sendJson(configJson()); });
    server.on("/api/config", HTTP_POST, handleConfigPost);
    server.on("/api/restart", HTTP_POST, []() { sendJson("{\"ok\":true}"); routerRequestRestart(); });
    webCommonRegister(server, cfgSave);
    cfgBackupRegister(server);
    funk.registerWeb(server);   // v0.4.0: /api/funk, /api/funk/reset
    rcFactoryRegister(server);  // v0.4.4: /api/factory, Werkseinstellung + Rueckholen
    server.onNotFound([]() { server.send(404, "text/plain", "Nicht gefunden"); });
}

void webEnableAP() {
    if (apActive) return;
    // v0.4.0: mit Funk auf dessen Kanal (ein Funkteil fuer beides)
    WiFi.softAP(cfg.common.ssid, cfg.common.pass, funk.active() ? funk.channel() : 1);
    funk.wifiChanged();
    IPAddress ip, mask(255, 255, 255, 0);
    if (!ip.fromString(cfg.common.ip)) ip.fromString("192.168.1.1");
    WiFi.softAPConfig(ip, ip, mask);
    rcApDhcpOhneRouter();   // RC_Common 1.10.2: Windows trennt sonst nach einigen Minuten
    server.begin();
    apActive = true;
    Serial.printf("WLAN an: \"%s\", http://%s\n", cfg.common.ssid, WiFi.softAPIP().toString().c_str());
}

void webDisableAP() {
    if (!apActive) return;
    server.stop();
    WiFi.softAPdisconnect(true);   // mit Funk bleibt die STA-Seite (ESP-NOW) an
    funk.wifiChanged();
    apActive = false;
    Serial.println("WLAN aus");
}

bool webApActive() { return apActive; }

void webLoop() {
    if (apActive) server.handleClient();
}
