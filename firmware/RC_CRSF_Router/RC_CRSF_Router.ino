/*
   RC_CRSF_Router - CRSF-Verteiler fuer ELRS-Empfaenger (ESP32-S3-Zero)
   PiperPilot

   Der Router haengt an einem freien CRSF-Port des Empfaengers (Uplink) und
   verteilt CRSF auf Port B und Port C. An jedem Port: weiteres Modul,
   weiterer Router (Kette) oder Sensor. Die Weiterleitung kommt aus
   RC_Common (CRSF_ESP32 1.1.0, gleiche Basis wie Multiswitch und
   Soundmodule):
     - vom Empfaenger nach unten: alles ausser Anfragen an die eigene Adresse
     - von unten nach oben: alles
     - zwischen Port B und Port C: nie (keine Schleifen)
     - nur vollstaendige Frames mit gueltiger CRC, unveraendert

   ── Ports (pins.h) ────────────────────────────────────────────────────
   Port A  = Eingang (Uplink) CRSF zum Empfaenger, Serial0, RX 44 / TX 43, fest
   Port B  = Serial1, RX 5 / TX 6      Rolle Aus/CRSF/S.Port/GPS/Raw
   Port C  = Serial2, RX 7 / TX 8      Rolle wie Port B
   Rolle und Baudrate von Port B/C im Lua-Menue (Ordner "Ports") oder WebUI.
   Rollen und Baudraten gelten nach einem Neustart. S.Port, GPS und Raw
   nur auf einem Port (doppelt gewaehlt laeuft die Rolle auf Port B).
   Leck darf ab v0.5.4 an Port B und C laufen (je ein Fuehler, eigene
   Einstellungen und Telemetrie-ID, ab Werk 5 bzw. 6).

   ── Funk (v0.4.0, RC_Common 1.5.0 funk_link) ───────────────────────────
   Eingang "Kabel + Funk (Zentrale)": CRSF vom Empfaenger an Port A geht
   zusaetzlich per ESP-NOW an Teilnehmer (Router-Port D). Eingang "Funk
   (Teilnehmer)": CRSF kommt nur aus dem Funk, Port A bleibt frei, Port B/C
   verteilen wie gewohnt. Kennung und Funkkanal ueberall gleich einstellen.
   WLAN laeuft dann auf dem Funkkanal.

   ── Adresse ───────────────────────────────────────────────────────────
   Eigene WM-Moduladresse 0-15 -> CRSF-Adresse 0xC0+Adresse, Vorgabe 15
   (0xCF). Mehrere Router im Modell bekommen verschiedene Adressen (z. B.
   15, 14, 13). Meldet ein Geraet weiter hinten dieselbe Adresse, blinkt
   die LED blau (Doppelblitz); Lua "Status" > "Adresskonflikt" zeigt den Port.

   ── Status-LED (WS2812, GPIO21) ───────────────────────────────────────
   (gleiches Schema in allen Modulen, RC_Common 1.4.0)
   gruen langsam      RC-Signal in Ordnung
   rot schnell        Frames kommen, aber Failsafe / kein RC-Link
   rot Aufblitzen     kein Signal an Port A (kurz alle 1 s)
   blau Doppelblitz   Adresskonflikt (Geraet an Port B/C mit gleicher Adresse)
   gelb Doppelblitz   doppelte Port-Rolle
   violett            statt gruen/rot, wenn das WLAN an ist (Muster bleibt)
   blau blinkend      3 s nach dem Start: BOOT druecken = WLAN an
   Im Betrieb: BOOT 2-5 s halten und loslassen = WLAN an/aus,
               10-15 s = Werkseinstellung (LED blinkt rot, dann Dauer-Rot)

   ── Ausgaenge (v0.5.0, router_outputs.h) ──────────────────────────────
   Wahlweise (Lua/WebUI "Ausgaenge" Aus/An, Werk Aus): 8 Ausgaenge an
   GPIO 2, 3, 4, 9, 10, 11, 12, 13, je Ausgang Schalter, Blinken oder
   Dimmer (nur ueber das WM-Widget, WM-Schalter 1-8 an die Moduladresse des
   Routers, Dimmer per MWprop) oder Servo (RC-Kanal 1-16). Failsafe je Ausgang. Pins nur 3,3 V / wenige
   mA: Lasten ueber Treiber, Servos direkt vom Empfaenger/BEC versorgen.

   ── Telemetrie ────────────────────────────────────────────────────────
   Empfaengerspannung (Spannungsteiler an GPIO1) als RxBt oder Zellen-Wert,
   Temperatur des ESP32 (0x0D), dazu S.Port-FLVSS und GPS an Port B/C.

   ── WLAN ──────────────────────────────────────────────────────────────
   Access Point "CRSF-Router" (192.168.1.1) ueber BOOT-Taste, Lua "WLAN
   jetzt", Auto-WLAN nach Timeout ohne RC-Signal oder "WLAN dauerhaft an".

   ── Arduino IDE ───────────────────────────────────────────────────────
   Board "ESP32S3 Dev Module", USB CDC On Boot: Enabled, Flash 4 MB,
   Partition Scheme "Default 4MB with spiffs", Core esp32 3.0.7,
   Bibliothek TinyGPSPlus 1.0.3.
*/

#include <Arduino.h>
#include "src/RC_Common/rc_common.h"
#include "src/RC_Common/CRSF_ESP32/crsf_esp32.h"
#include "src/RC_Common/uart_ports.h"
#include "src/RC_Common/sport_bus.h"
#include "src/RC_Common/gps_speed.h"
#include "src/RC_Common/lua_menu.h"
#include "src/RC_Common/wifi_failsafe.h"
#include "src/RC_Common/status_led.h"
#include "src/RC_Common/funk_link.h"
#include "src/RC_Common/factory_reset.h"   // v0.4.4: Werkseinstellung
#include "src/RC_Common/rc_restart.h"      // v0.5.8: einheitlicher Neustart
#include "pins.h"
#include "router_config.h"
#include "router_web.h"
#include "router_outputs.h"   // v0.5.0: Ausgaenge an GPIO 2-13

// Version: bei jeder Aenderung hochzaehlen (auch PARAM-Version im DEVICE_INFO)
#define FW_MAJOR 0
#define FW_MINOR 5
#define FW_PATCH 11
static const char*   FW_VERSION       = "0.5.11";
static const uint8_t FW_PARAM_VERSION = FW_MAJOR * 100 + FW_MINOR * 10 + FW_PATCH;   // 61
// Versionsgeschichte: siehe CHANGELOG.md im Hauptordner des Repos.

static HardwareSerial* const UPLINK_SERIAL = &Serial0;
static HardwareSerial* const PORTB_SERIAL  = &Serial1;
static HardwareSerial* const PORTC_SERIAL  = &Serial2;

static UartPort uartPorts[2] = {
    {"Port B", PORTB_SERIAL, PIN_PORTB_RX, PIN_PORTB_TX, UROLE_OFF, 0, UROLE_OFF, false, false},
    {"Port C", PORTC_SERIAL, PIN_PORTC_RX, PIN_PORTC_TX, UROLE_OFF, 0, UROLE_OFF, false, false},
};

CRSF crsf;
FunkLink funk;   // v0.4.0, auch in router_web.cpp
static WifiFailsafe wifiFailsafe;

static bool          busOk          = false;
static unsigned long lastFrameMs    = 0;
static float         rxVolt         = 0.0f;   // Empfaengerspannung (V), korrigiert
static float         espTemp        = 0.0f;   // Temperatur ESP32 (Grad C)
static uint8_t       ledMode        = SLED_OFF;
static const char*   ledText        = "";

static constexpr unsigned long CRSF_TIMEOUT_MS = 2000;
#define CRSF_SLOT_MS 5
static inline uint8_t  ownAddr()       { return 0xC0 + (uint8_t)constrain(cfg.common.moduleAddr, 0, 15); }
static inline uint16_t slotDelayMs()   { return (uint16_t)constrain(cfg.common.moduleAddr, 0, 15) * 2 * CRSF_SLOT_MS; }
static bool dupAny()                   { return crsf.isDuplicateAddress() || funk.dupAddr(); }
static bool configError()              { return dupAny() || uartPorts[1].duplicate || funk.conflict(); }

// v0.5.8: einheitlicher Neustart (RC_Common rc_restart.h, gleicher Ablauf wie
// bisher: speichern, 500 ms nach der Antwort neu starten). Neu: war der
// WLAN-AP an, ist er nach dem Neustart sofort wieder an.
static const RcRestartConfig RESTART_CFG = {cfgSave, nullptr, webApActive};
void routerRequestRestart() { rcRestartRequest(); }

// ======== Failsafe fuer die Ausgaenge (v0.5.0) ===========================
// Kein Kanal-Frame seit 1 s, oder als Funk-Teilnehmer meldet die Zentrale
// "ELRS-Link weg".
static bool outFailsafe(unsigned long now) {
    unsigned long t = crsf.getLastRcFrameMs();
    if (t == 0 || now - t > 1000) return true;
    return (cfg.input == IN_FUNK || cfg.input == IN_WM) && funk.elrsLink() == 2;
}

// ======== Lua-Menue ===================================================
//  0 Root            1 Info Version
//  2 Ordner Ports    3 Port B Rolle  4 Port B Baud  5 Port C Rolle  6 Port C Baud
//  7 Moduladresse
//  8 Ordner Telemetrie  9 Spannung senden  10 Korrektur  11 Info Spannung
//                      12 Temperatur senden  13 Info Temperatur
// 14 Ordner Status  15 Frames runter  16 Frames hoch  17 Verworfen
//                   18 CRC-Fehler unten  19 Adresskonflikt
// 20 Ordner WLAN    21 WLAN jetzt  22 Auto-WLAN  23 Auto-WLAN Timeout  24 WLAN dauerhaft an
// 25 Neustart       26 Info Geraetename  27 LED Reihenfolge
// 28 Ordner Funk    29 Eingang  30 Kennung  31 Kanal  32 Leistung
//                   33 Kanaele alle (Zentrale)  34 Rueckkanal (Teilnehmer)  35 Info Verbindung
// 36 LiPo Sensor 1  37 LiPo Sensor 2  38 LiPo Quelle (v0.4.3, Ordner Ports, nur bei S.Port)
static constexpr uint8_t FACTORY_FI = 39;   // v0.4.4: Ordner "Werkseinstellung" (39-42)
// 43-48 Leckagesensor Port B (v0.4.5, Ordner Ports, nur bei Rolle Leck an Port B)
static constexpr uint8_t LEAK_FI = 43;
// 49-62 Ausgaenge (v0.5.0): 49 Ordner, 50 Ausgaenge Aus/An, 51 Ausgang Nr,
//   52 Modus, 53 WM-Schalter, 54 RC-Kanal (nur Servo, v0.5.11), 55 Umkehr,
//   56 Servo min, 57 Servo max, 58 Helligkeit, 59 Blinkzeit, 60 Failsafe,
//   61 FS-Wert, 62 Info Ausgabe
static constexpr uint8_t OUT_FI = 49;
// 63-68 Leckagesensor Port C (v0.5.4, Ordner Ports, nur bei Rolle Leck an Port C)
static constexpr uint8_t LEAK2_FI = 63;
static constexpr uint8_t LUA_COUNT = 68;
static LuaItem luaItems[LUA_COUNT + 1];
static LuaMenu luaMenu(luaItems, sizeof(luaItems) / sizeof(luaItems[0]));

static void luaShowVersion(uint8_t, LuaView& v, char* buf) { snprintf(buf, LUA_VIEW_BUF, "%s S3", FW_VERSION); v.text = buf; }
static void luaShowName(uint8_t, LuaView& v, char* buf)    { snprintf(buf, LUA_VIEW_BUF, "%s", cfg.common.devName); v.text = buf; }

static uint8_t luaGetRole(uint8_t a) { return uartRoleClamp(cfg.common.role[a]); }
static void    luaSetRole(uint8_t a, uint8_t v) {
    if (v != cfg.common.role[a]) {
        uint32_t def = uartRoleDefaultBaud(v);
        if (def != 0 && v != UROLE_RAW) cfg.common.baud[a] = def;
    }
    cfg.common.role[a] = v; cfgMarkDirty();
}
static uint8_t luaGetBaud(uint8_t a)            { return uartBaudToIndex(cfg.common.baud[a]); }
// v0.3.7: Rollen im Ordnernamen, Baudrate nur bei aktivem Port sichtbar
static void luaShowPortsFolder(uint8_t, LuaView& v, char* buf) {
    snprintf(buf, LUA_VIEW_BUF, "Ports (B %s, C %s)", uartRoleName(luaGetRole(0)), uartRoleName(luaGetRole(1)));
    v.name = buf;
}
static void luaViewBaud(uint8_t a, LuaView& v, char*) { if (luaGetRole(a) == 0) v.hidden = true; }
static void    luaSetBaud(uint8_t a, uint8_t v) { cfg.common.baud[a] = uartBaudFromIndex(v); cfgMarkDirty(); }
// v0.4.3: S.Port-Sensoren (RC_Common 1.6.0), wirken sofort, sichtbar bei Rolle S.Port
static uint8_t luaGetSportId(uint8_t a)            { uint8_t x = sportPollToIndex(cfg.sportPollId[a]); return x < SPORT_ID_COUNT ? x : 1; }
static void    luaSetSportId(uint8_t a, uint8_t v) { cfg.sportPollId[a] = sportPollFromIndex(v); cfgMarkDirty(); }
static uint8_t luaGetSportSrc(uint8_t)             { return cfg.sportSrc; }
static void    luaSetSportSrc(uint8_t, uint8_t v)  { cfg.sportSrc = sportSourceClamp(v); cfgMarkDirty(); }
// v0.4.5: Leckagesensor (RC_Common leak_sensor); v0.5.4: je Port ein Fuehler,
// Felder sichtbar bei Rolle Leck am jeweiligen Port
static bool leakRoleSelectedB() { return luaGetRole(0) == UROLE_LECK; }
static bool leakRoleSelectedC() { return luaGetRole(1) == UROLE_LECK; }
static const LeakLuaHooks LEAK_HOOKS  = {&cfg.leak[0], cfgMarkDirty, leakRoleSelectedB};
static const LeakLuaHooks LEAK2_HOOKS = {&cfg.leak[1], cfgMarkDirty, leakRoleSelectedC};
static void luaViewSport(uint8_t, LuaView& v, char*) {
    if (luaGetRole(0) != UROLE_SPORT && luaGetRole(1) != UROLE_SPORT) v.hidden = true;
}
static uint8_t luaGetAddr(uint8_t)              { return (uint8_t)constrain(cfg.common.moduleAddr, 0, 15); }
static void    luaSetAddr(uint8_t, uint8_t v)   { cfg.common.moduleAddr = v; crsf.setDeviceAddress(ownAddr()); funk.setCrsfAddr(ownAddr()); cfgMarkDirty(); }

static uint8_t luaGetVMode(uint8_t)             { return cfg.voltMode; }
static void    luaSetVMode(uint8_t, uint8_t v)  { cfg.voltMode = v; cfgMarkDirty(); }
// v0.3.7: Korrektur nur sichtbar, wenn die Spannung gesendet wird
static void    luaViewVCorr(uint8_t, LuaView& v, char*) { if (cfg.voltMode == 0) v.hidden = true; }
static uint8_t luaGetVCorr(uint8_t)             { return (uint8_t)(cfg.voltCorr + 5); }
static void    luaSetVCorr(uint8_t, uint8_t v)  { cfg.voltCorr = (int8_t)v - 5; cfgMarkDirty(); }
static uint8_t luaGetTSend(uint8_t)             { return cfg.tempSend ? 1 : 0; }
static void    luaSetTSend(uint8_t, uint8_t v)  { cfg.tempSend = v; cfgMarkDirty(); }
static void luaShowVolt(uint8_t, LuaView& v, char* buf) { snprintf(buf, LUA_VIEW_BUF, "%.2f V", rxVolt); v.text = buf; }
static void luaShowTemp(uint8_t, LuaView& v, char* buf) { snprintf(buf, LUA_VIEW_BUF, "%.1f C", espTemp); v.text = buf; }
static void luaShowCount(uint8_t a, LuaView& v, char* buf) {
    uint32_t n = a == 0 ? crsf.getFwdDown() : a == 1 ? crsf.getFwdUp() : a == 2 ? crsf.getFwdDropped() : crsf.getDownCrcErrors();
    snprintf(buf, LUA_VIEW_BUF, "%lu", (unsigned long)n); v.text = buf;
}
static const char* dupText() {
    if (!crsf.isDuplicateAddress()) return funk.dupAddr() ? "ja, im Funk" : "nein";
    uint8_t p = crsf.getDuplicatePorts();
    if (p & 4) return "ja, im Funk";   // v0.4.0: Port D
    return p == 3 ? "ja, Port B+C" : p == 2 ? "ja, Port C" : "ja, Port B";
}
static void luaShowDup(uint8_t, LuaView& v, char*) { v.text = dupText(); }

static uint8_t luaGetWifiNow(uint8_t)             { return webApActive() ? 1 : 0; }
static void    luaSetWifiNow(uint8_t, uint8_t v)  { if (v) webEnableAP(); else webDisableAP(); }
static uint8_t luaGetWifiAuto(uint8_t)            { return cfg.common.wifiAuto ? 1 : 0; }
static void    luaSetWifiAuto(uint8_t, uint8_t v) { cfg.common.wifiAuto = v; cfgMarkDirty(); }
static uint8_t luaGetWifiTmo(uint8_t)             { return (uint8_t)constrain(cfg.common.wifiTimeout, 5, 240); }
static void    luaSetWifiTmo(uint8_t, uint8_t v)  { cfg.common.wifiTimeout = v; cfgMarkDirty(); }
static uint8_t luaGetWifiAlw(uint8_t)             { return cfg.common.wifiAlways ? 1 : 0; }
static void    luaSetWifiAlw(uint8_t, uint8_t v)  { cfg.common.wifiAlways = v; cfgMarkDirty(); }
static uint8_t luaGetLedRgb(uint8_t)              { return cfg.ledRgb ? 0 : 1; }
static void    luaSetLedRgb(uint8_t, uint8_t v)   { cfg.ledRgb = (v == 0); cfgMarkDirty(); }
static uint8_t luaGetRestart(uint8_t)             { return rcRestartPending() ? 1 : 0; }
static void    luaSetRestart(uint8_t, uint8_t v)  { if (v) routerRequestRestart(); }

// Funk (v0.4.0): wirkt nach Neustart
static uint8_t luaGetInput(uint8_t)            { return cfg.input; }
static void    luaSetInput(uint8_t, uint8_t v) { cfg.input = v; cfgMarkDirty(); }
static uint8_t luaGetFunk(uint8_t i) {
    switch (i) {
        case 0: return cfg.funk.id;
        case 1: return cfg.funk.ch;
        case 2: return funkPwrIndex(cfg.funk.pwr);
        case 3: return funkRateIndex(cfg.funk.rateMs);
        default: return cfg.funk.back ? 1 : 0;
    }
}
static void luaSetFunk(uint8_t i, uint8_t v) {
    switch (i) {
        case 0: cfg.funk.id = v; break;
        case 1: cfg.funk.ch = v; break;
        case 2: cfg.funk.pwr = FUNK_PWR_VALUES[v < FUNK_PWR_COUNT ? v : FUNK_PWR_COUNT - 1]; break;
        case 3: cfg.funk.rateMs = FUNK_RATE_VALUES[v < FUNK_RATE_COUNT ? v : FUNK_RATE_COUNT - 1]; break;
        default: cfg.funk.back = (v != 0); break;
    }
    funkConfigClamp(cfg.funk);
    cfgMarkDirty();
}
static void luaShowFunkFolder(uint8_t, LuaView& v, char* buf) {
    if (!funk.active()) { v.name = "Funk (aus)"; return; }
    snprintf(buf, LUA_VIEW_BUF, "Funk (%s, %s)", funkRoleName(funk.role()),
             funk.connected() ? "verbunden" : "keine Verbindung");
    v.name = buf;
}
static void luaViewFunkSet(uint8_t, LuaView& v, char*)  { if (cfg.input == IN_CABLE) v.hidden = true; }
static void luaViewFunkRate(uint8_t, LuaView& v, char*) { if (cfg.input != IN_CABLE_FUNK) v.hidden = true; }
// v0.5.2: beim WM-Master gilt die Bindephrase statt der Kennung, der Kanal ist nur der Startkanal der Suche
static void luaViewFunkId(uint8_t, LuaView& v, char*) {
    if (cfg.input == IN_CABLE || cfg.input == IN_WM) v.hidden = true;
    else if (cfg.funk.ownUidSet) v.name = "Kennung (Phrase gilt)";   // v0.5.3: Bindephrase statt Kennung
}
static void luaViewFunkCh(uint8_t, LuaView& v, char*) {
    if (cfg.input == IN_CABLE) v.hidden = true;
    else if (cfg.input == IN_WM) v.name = "Startkanal (Neustart)";
}
static void luaViewFunkBack(uint8_t, LuaView& v, char*) { if (cfg.input != IN_FUNK && cfg.input != IN_WM) v.hidden = true; }
static void luaViewFunkInfo(uint8_t, LuaView& v, char* buf) {
    if (!funk.active() && cfg.input == IN_WM && !cfg.funk.uidSet) { v.text = "Bindephrase fehlt (WebUI)"; return; }
    if (!funk.active()) { v.text = "Funk aus"; return; }
    if (funk.role() == FUNK_WM) {   // v0.5.2
        if (!funk.wmMasterFound()) { snprintf(buf, LUA_VIEW_BUF, "suche Master, K%u", (unsigned)funk.channel()); v.text = buf; return; }
        if (funk.wmSlot() == WM_NO_SLOT) { v.text = "melde an..."; return; }
        snprintf(buf, LUA_VIEW_BUF, "Platz %u K%u %s", (unsigned)funk.wmSlot() + 1, (unsigned)funk.channel(),
                 funk.wmChannelsValid() ? "ok" : "ELRS weg");
        v.text = buf;
        return;
    }
    if (funk.conflict()) { v.text = "2. Zentrale!"; return; }
    if (!funk.connected()) { v.text = "keine Gegenstelle"; return; }
    snprintf(buf, LUA_VIEW_BUF, "%u Geg., %.1f%% Verl., %d dBm",
             (unsigned)funk.partnerCount(), funk.worstLoss(), (int)funk.worstRssi());
    v.text = buf;
}

// v0.5.0: Ausgaenge, ein Ordner mit Auswahl "Ausgang Nr" (wie Multiswitch)
static uint8_t outSel = 0;
static uint8_t luaGetOutEn(uint8_t)            { return cfg.outEnable ? 1 : 0; }
static void    luaSetOutEn(uint8_t, uint8_t v) { cfg.outEnable = (v != 0); cfgMarkDirty(); }
static uint8_t luaGetOutSel(uint8_t)           { return outSel; }
static void    luaSetOutSel(uint8_t, uint8_t v){ outSel = v < OUT_COUNT ? v : 0; }
static uint8_t luaGetOut(uint8_t k)            { return (&cfg.out[outSel].mode)[k]; }
static void    luaSetOut(uint8_t k, uint8_t v) {
    (&cfg.out[outSel].mode)[k] = v;
    outSanitize(cfg.out);
    cfgMarkDirty();
}
static void luaShowOutFolder(uint8_t, LuaView& v, char*) { v.name = cfg.outEnable ? "Ausgaenge (an)" : "Ausgaenge (aus)"; }
static void luaViewOut(uint8_t k, LuaView& v, char*) {
    const OutCfg& c = cfg.out[outSel];
    if (!cfg.outEnable) { v.hidden = true; return; }
    if (k >= 1 && c.mode == OUTM_OFF) { v.hidden = true; return; }   // Modus Aus: nur "Modus" zeigen
    // v0.5.11: WM-Schalter (1-8) und RC-Kanal (1-16, Servo) sind zwei Felder.
    // Das ELRS-Lua liest Feldnamen nur beim ersten Laden, ein Umbenennen
    // je nach Modus kam am Sender nicht an. Ein-/Ausblenden laedt es neu.
    if (k == 1 && c.mode == OUTM_SERVO) v.hidden = true;
    if ((k == 3 || k == 4) && c.mode != OUTM_SERVO) v.hidden = true;
    if (k == 5 && c.mode == OUTM_SERVO) v.hidden = true;
    if (k == 6 && c.mode != OUTM_BLINK) v.hidden = true;
    if (k == 8 && c.fs != OUTF_VALUE) v.hidden = true;
}
static void luaViewOutCh(uint8_t, LuaView& v, char*) {   // Feld "RC-Kanal", nur bei Servo
    if (!cfg.outEnable || cfg.out[outSel].mode != OUTM_SERVO) v.hidden = true;
}
static void luaViewOutSel(uint8_t, LuaView& v, char*) { if (!cfg.outEnable) v.hidden = true; }
static void luaShowOutValue(uint8_t, LuaView& v, char* buf) {
    if (!cfg.outEnable) { v.hidden = true; return; }
    v.text = outValueText(outSel, buf, LUA_VIEW_BUF);
}

static void buildLuaMenu() {
    static const char* AUS_EIN = "Aus;Ein";
    LuaMenu& m = luaMenu;
    m.clear();
    m.folder(0, 0, "");
    m.info(1, 0, "Version", "")->view = luaShowVersion;
    m.folder(2, 0, "Ports (nach Neustart)")->view = luaShowPortsFolder;
    m.select(3, 2, "Port B Rolle (Neustart)", uartRoleOptions(), luaGetRole, luaSetRole, 0);
    m.select(4, 2, "Port B Baudrate", uartBaudOptions(), luaGetBaud, luaSetBaud, 0)->view = luaViewBaud;
    m.select(5, 2, "Port C Rolle (Neustart)", uartRoleOptions(), luaGetRole, luaSetRole, 1);
    m.select(6, 2, "Port C Baudrate", uartBaudOptions(), luaGetBaud, luaSetBaud, 1)->view = luaViewBaud;
    m.u8(7, 0, "Modul Adresse", 0, 15, "", luaGetAddr, luaSetAddr);
    m.folder(8, 0, "Telemetrie");
    m.select(9, 8, "Spannung senden", "Aus;als RxBt;als Zellen", luaGetVMode, luaSetVMode);
    m.select(10, 8, "Spannung Korrektur", "-0.5V;-0.4V;-0.3V;-0.2V;-0.1V;0.0V;+0.1V;+0.2V;+0.3V;+0.4V;+0.5V", luaGetVCorr, luaSetVCorr)->view = luaViewVCorr;
    m.info(11, 8, "Empfaengerspannung", "")->view = luaShowVolt;
    m.select(12, 8, "Temperatur senden", AUS_EIN, luaGetTSend, luaSetTSend);
    m.info(13, 8, "Temperatur", "")->view = luaShowTemp;
    m.folder(14, 0, "Status");
    static const char* CNT[4] = {"Frames runter", "Frames hoch", "Verworfen", "CRC-Fehler unten"};
    for (uint8_t a = 0; a < 4; a++) { LuaItem* it = m.info(15 + a, 14, CNT[a], ""); it->arg = a; it->view = luaShowCount; }
    m.info(19, 14, "Adresskonflikt", "")->view = luaShowDup;
    m.folder(20, 0, "WLAN");
    m.select(21, 20, "WLAN jetzt", AUS_EIN, luaGetWifiNow, luaSetWifiNow);
    m.select(22, 20, "Auto-WLAN ohne Signal", AUS_EIN, luaGetWifiAuto, luaSetWifiAuto);
    m.u8(23, 20, "Auto-WLAN nach", 5, 240, "s", luaGetWifiTmo, luaSetWifiTmo);
    m.select(24, 20, "WLAN dauerhaft an", AUS_EIN, luaGetWifiAlw, luaSetWifiAlw);
    m.select(25, 0, "Neustart", "Nein;Jetzt", luaGetRestart, luaSetRestart);
    m.info(26, 0, "Geraetename", "")->view = luaShowName;
    m.select(27, 0, "LED Reihenfolge", "RGB (S3-Zero);GRB", luaGetLedRgb, luaSetLedRgb);
    // v0.4.0: Funk (ESP-NOW)
    m.folder(28, 0, "Funk")->view = luaShowFunkFolder;
    m.select(29, 28, "Eingang (Neustart)", "Kabel;Kabel + Funk (Zentrale);Funk (Teilnehmer);Funk (WM-Master)", luaGetInput, luaSetInput);
    m.u8(30, 28, "Kennung (Neustart)", 1, 255, "", luaGetFunk, luaSetFunk, 0)->view = luaViewFunkId;
    m.u8(31, 28, "Kanal (Neustart)", 1, 13, "", luaGetFunk, luaSetFunk, 1)->view = luaViewFunkCh;
    m.select(32, 28, "Leistung (Neustart)", FUNK_PWR_OPTIONS, luaGetFunk, luaSetFunk, 2)->view = luaViewFunkSet;
    m.select(33, 28, "Kanaele alle (Neustart)", FUNK_RATE_OPTIONS, luaGetFunk, luaSetFunk, 3)->view = luaViewFunkRate;
    m.select(34, 28, "Rueckkanal (Neustart)", "Aus;An", luaGetFunk, luaSetFunk, 4)->view = luaViewFunkBack;
    m.info(35, 28, "Verbindung", "")->view = luaViewFunkInfo;
    // v0.4.3: LiPo-Sensoren (S.Port) im Ordner Ports
    m.select(36, 2, "LiPo Sensor 1", sportPollOptions(), luaGetSportId, luaSetSportId, 0)->view = luaViewSport;
    m.select(37, 2, "LiPo Sensor 2", sportPollOptions(), luaGetSportId, luaSetSportId, 1)->view = luaViewSport;
    m.select(38, 2, "LiPo Quelle", sportSourceOptions(), luaGetSportSrc, luaSetSportSrc)->view = luaViewSport;
    // v0.4.4: Werkseinstellung (RC_Common factory_reset, gleich in allen Modulen)
    factoryLuaAdd(m, FACTORY_FI);
    static_assert(FACTORY_FI + 3 + 1 == LEAK_FI, "Lua-Feldnummern nicht lueckenlos");
    // v0.4.5: Leckagesensor (RC_Common leak_sensor, gleich in allen Modulen)
    leakLuaAdd(m, LEAK_FI, 2, &LEAK_HOOKS, 0, 'B');
    static_assert(LEAK_FI + LEAK_LUA_FIELDS == OUT_FI, "Lua-Feldnummern nicht lueckenlos");
    // v0.5.0: Ausgaenge (router_outputs.h), wirken sofort
    m.folder(49, 0, "Ausgaenge")->view = luaShowOutFolder;
    m.select(50, 49, "Ausgaenge", "Aus;An", luaGetOutEn, luaSetOutEn);
    m.select(51, 49, "Ausgang Nr", "1 (GPIO2);2 (GPIO3);3 (GPIO4);4 (GPIO9);5 (GPIO10);6 (GPIO11);7 (GPIO12);8 (GPIO13)", luaGetOutSel, luaSetOutSel)->view = luaViewOutSel;
    m.select(52, 49, "Modus", "Aus;Schalter;Blinken;Dimmer;Servo", luaGetOut, luaSetOut, 0)->view = luaViewOut;
    m.u8(53, 49, "WM-Schalter", 1, 8, "", luaGetOut, luaSetOut, 1)->view = luaViewOut;
    m.u8(54, 49, "RC-Kanal", 1, 16, "", luaGetOut, luaSetOut, 1)->view = luaViewOutCh;
    m.select(55, 49, "Umkehr", AUS_EIN, luaGetOut, luaSetOut, 2)->view = luaViewOut;
    m.u8(56, 49, "Servo min", 50, 250, "x10us", luaGetOut, luaSetOut, 3)->view = luaViewOut;
    m.u8(57, 49, "Servo max", 50, 250, "x10us", luaGetOut, luaSetOut, 4)->view = luaViewOut;
    m.u8(58, 49, "Helligkeit", 0, 100, "%", luaGetOut, luaSetOut, 5)->view = luaViewOut;
    m.u8(59, 49, "Blinkzeit", 5, 200, "x10ms", luaGetOut, luaSetOut, 6)->view = luaViewOut;
    m.select(60, 49, "Failsafe", "Halten;Aus;Wert", luaGetOut, luaSetOut, 7)->view = luaViewOut;
    m.u8(61, 49, "Failsafe Wert", 0, 100, "%", luaGetOut, luaSetOut, 8)->view = luaViewOut;
    m.info(62, 49, "Ausgabe", "")->view = luaShowOutValue;
    static_assert(OUT_FI + 13 + 1 == LEAK2_FI, "Lua-Feldnummern nicht lueckenlos");
    // v0.5.4: zweiter Leckagesensor an Port C
    leakLuaAdd(m, LEAK2_FI, 2, &LEAK2_HOOKS, 1, 'C');
    static_assert(LEAK2_FI + LEAK_LUA_FIELDS - 1 == LUA_COUNT, "Lua-Feldnummern nicht lueckenlos");
}

// ======== Status-LED ==================================================
// Farben und Muster aus RC_Common 1.4.0 (gleiches Schema in allen Modulen).
// Gelber Doppelblitz heisst hier: doppelte Port-Rolle.
static StatusLed statusLed;
static FactoryButton bootBtn;   // v0.4.4, siehe checkWifiButton()

static void updateLed() {
    unsigned long now = millis();
    const LinkStatistics& ls = crsf.getLinkStatistics();
    StatusLedInput in = {};
    in.configError   = configError();
    in.crsf          = true;
    in.busOk         = busOk;
    in.lastRcFrameMs = crsf.getLastRcFrameMs();
    in.linkStatsMs   = ls.lastUpdate;
    in.uplinkLQ      = ls.uplinkLQ;
    ledMode = statusLedMode(in, now);
    bool dup = dupAny();
    ledText = (ledMode == SLED_DOUBLE && !dup) ? (funk.conflict() ? "gelb Doppelblitz: zweite Funk-Zentrale"
                                                                  : "gelb Doppelblitz: doppelte Port-Rolle")
                                               : statusLedText(ledMode, dup, webApActive());
    statusLed.setRgbOrder(cfg.ledRgb);
    uint8_t r, g, b;   // v0.4.4: BOOT-Taste gehalten -> blau / rot blinkend / rot
    if (factoryButtonLook(bootBtn.phase(now), now, true, r, g, b)) { statusLed.writeRgb(r, g, b); return; }
    statusLed.update(ledMode, now, dup, webApActive());
}

// BOOT-Taste: 3 s nach dem Start druecken = WLAN an (LED blinkt blau)
static bool waitForWifiButton() {
    bool pressed = false;
    unsigned long start = millis();
    while (millis() - start < WIFI_BUTTON_WINDOW_MS) {
        if (digitalRead(PIN_BOOT_BUTTON) == LOW) {
            delay(30);
            if (digitalRead(PIN_BOOT_BUTTON) == LOW) { pressed = true; break; }
        }
        statusLed.showBootWindow(millis() - start);
        delay(10);
    }
    statusLed.writeRgb(0, 0, 0);
    return pressed;
}

// BOOT-Taste im Betrieb, ausgewertet beim Loslassen (v0.4.4, RC_Common
// FactoryButton): 2-5 s = WLAN an/aus, 10-15 s = Werkseinstellung,
// > 15 s = abgebrochen. Erst scharf nach dem ersten Loslassen.
static void checkWifiButton(unsigned long now) {
    uint8_t ev = bootBtn.update(digitalRead(PIN_BOOT_BUTTON) == LOW, now);
    if (ev == FBTN_EV_WIFI) { if (webApActive()) webDisableAP(); else webEnableAP(); }
    else if (ev == FBTN_EV_RESET) { Serial.println("BOOT-Taste: Werkseinstellung"); rcFactoryRequest(RC_FACTORY_RESET); }
}

// v0.4.4: Werkseinstellung, loescht NVS "router" komplett (Flash-Backups bleiben)
static const char* const FACTORY_NS[] = {"router"};
static const RcFactoryConfig FACTORY_CFG = {FACTORY_NS, 1, nullptr, 0, "CRSF-Router", false, nullptr};

// Fehlersuche: was kommt am Eingang (Port A) an? Alle 2 s auf USB
static void printUplinkDiag(unsigned long now) {
    static unsigned long last = 0;
    if (now - last < 2000) return;
    last = now;
    Serial.printf("Port A (RX %d / TX %d): Bytes %u, gueltige Frames %u, CRC-Fehler %u, RC %s\n",
                  PIN_UPLINK_RX, PIN_UPLINK_TX, (unsigned)crsf.getRawBytesRx(), (unsigned)crsf.getValidFrames(),
                  (unsigned)crsf.getCrcErrors(), busOk ? "ja" : "nein");
    if (crsf.isDuplicateAddress()) Serial.printf("Adresskonflikt: %s\n", dupText());
}

// ======== Telemetrie ==================================================
static void readSensors() {
    static unsigned long last = 0;
    unsigned long now = millis();
    if (now - last < 200) return;
    last = now;
    float v = analogReadMilliVolts(PIN_VSENSE) / 1000.0f * (VSENSE_R_TOP + VSENSE_R_BOTTOM) / VSENSE_R_BOTTOM;
    v += cfg.voltCorr * 0.1f;
    if (v < 0) v = 0;
    rxVolt  = rxVolt == 0.0f ? v : rxVolt * 0.8f + v * 0.2f;   // leicht glaetten
    espTemp = temperatureRead();
}

static void sendOwnTelemetry() {
    if (!busOk) return;
    static unsigned long lastV = 0, lastT = 0;
    unsigned long now = millis();
    if (cfg.voltMode != VOLT_OFF && now - lastV >= 500) {
        lastV = now;
        if (cfg.voltMode == VOLT_RXBT) crsf.send_tele_Battery_Sensor((uint16_t)(rxVolt * 10.0f + 0.5f), 0, 0, 0);
        else crsf.send_tele_Voltages(8, {(int32_t)(rxVolt * 1000.0f + 0.5f)});   // Quelle 8 (FLVSS nutzt 1/2)
    }
    if (cfg.tempSend && now - lastT >= 2000) {
        lastT = now;
        crsf.send_tele_Temp(0, {(int32_t)(espTemp * 10.0f)});   // 0,1 Grad C
    }
}

// ======== Status fuer die WebUI ========================================
// v0.5.4: beide Leckfuehler, Komma nur zwischen laufenden
String leakStatusJsonAll() {
    String a = leakStatusJson(0), b = leakStatusJson(1);
    return a.length() && b.length() ? a + "," + b : a + b;
}

String routerStatusJson() {
    const LinkStatistics& ls = crsf.getLinkStatistics();
    String j = "{\"version\":\"" + String(FW_VERSION) + "\",\"rcCommon\":\"" RC_COMMON_VERSION "\"";
    j += ",\"rc\":" + String(busOk && crsf.getLastRcFrameMs() && millis() - crsf.getLastRcFrameMs() < 1000 ? "true" : "false");
    j += ",\"lq\":" + String(ls.uplinkLQ);
    j += ",\"rxBytes\":" + String(crsf.getRawBytesRx()) + ",\"rxFrames\":" + String(crsf.getValidFrames()) +
         ",\"rxCrc\":" + String(crsf.getCrcErrors());
    j += ",\"moduleAddr\":" + String(cfg.common.moduleAddr);
    j += ",\"dupAddr\":" + String(crsf.isDuplicateAddress() ? "true" : "false");
    j += ",\"dupPorts\":" + String(crsf.getDuplicatePorts());
    j += ",\"input\":" + String(cfg.input) + ",\"funk\":" + funk.summaryJson();   // v0.4.0
    j += ",\"ledText\":\"" + String(ledText) + "\"";
    j += ",\"volt\":" + String(rxVolt, 2) + ",\"temp\":" + String(espTemp, 1);
    j += ",\"uptime\":" + String(millis() / 1000);
    j += ",\"fwdDown\":" + String(crsf.getFwdDown()) + ",\"fwdUp\":" + String(crsf.getFwdUp());
    j += ",\"dropped\":" + String(crsf.getFwdDropped()) + ",\"crcDown\":" + String(crsf.getDownCrcErrors());
    j += ",\"ports\":[";
    for (uint8_t i = 0; i < 2; i++) {
        if (i) j += ',';
        j += "{\"name\":\"" + String(uartPorts[i].name) + "\",\"role\":" + String(uartPorts[i].activeRole) +
             ",\"baud\":" + String(uartPorts[i].baud) + ",\"duplicate\":" + String(uartPorts[i].duplicate ? "true" : "false") + "}";
    }
    j += "],\"cells\":[";
    if (sportLipoIsActive()) {
        // v0.4.7: Pack 1/2 immer, Pack 3-6 nur wenn ein weiterer FLVSS erkannt wurde
        for (uint8_t i = 0; i < SPORT_NUM_SENSORS; i++) {
            if (i >= 2 && !sportPackPoll(i)) continue;
            if (i) j += ',';
            j += "{\"id\":" + String(sportPollToIndex(sportPackPoll(i)) + 1) + ",\"online\":" + String(lipoSensor[i].online ? "true" : "false") + ",\"cells\":" + String(lipoSensor[i].cellCount) +
                 ",\"total\":" + String(lipoSensor[i].totalVoltage, 2) + "}";
        }
    }
    j += "]";
    // v0.4.7: S.Port komplett (RC_Common 1.9.x): erkannte Werte und Bus-Scan
    if (sportLipoIsActive()) j += ",\"sportBus\":" + sportBusJson() + ",\"sportScan\":" + sportScanJson();
    if (leakAnyActive()) j += "," + leakStatusJsonAll();   // v0.4.5: Leckagesensor; v0.5.4: Port B und C
    j += ",\"outEnable\":" + String(cfg.outEnable ? "true" : "false") + "," + outStatusJson();   // v0.5.0
    if (gpsIsActive()) j += ",\"gps\":{\"sats\":" + String(gpsGetSatellites()) + ",\"kmh\":" + String(gpsGetSpeedKmh(), 1) + "}";
    j += "}";
    return j;
}

// ======== Setup / Loop =================================================
void setup() {
    Serial.begin(115200);
    cfgLoad();
    rcFactoryBegin(FACTORY_CFG);   // v0.4.4
    rcRestartBegin(RESTART_CFG);   // v0.5.8: liest den WLAN-Merker vom letzten Neustart
    pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
    statusLed.begin(PIN_STATUS_LED, true);
    statusLed.setRgbOrder(cfg.ledRgb);

    // v0.4.0: Eingang Kabel, Kabel + Funk (Zentrale) oder Funk (Teilnehmer)
    // v0.5.5: WM-Master ohne Bindephrase -> kein Funk (spart ~47 KB), Eingang
    // ueber das Kabel (Port A), damit Lua und WebUI erreichbar bleiben
    const bool wmOhnePhrase = (cfg.input == IN_WM && !cfg.funk.uidSet);
    if (wmOhnePhrase) Serial.println("WM-Master ohne Bindephrase: Funk aus, CRSF ueber Kabel (Bindephrase im WebUI eintragen)");
    if (cfg.input == IN_FUNK || (cfg.input == IN_WM && !wmOhnePhrase)) {
        // v0.5.2: IN_WM = Teilnehmer am ESP-NOW-Master von Wilhelm Meier (Bindephrase im WebUI)
        if (!funk.begin(cfg.input == IN_WM ? FUNK_WM : FUNK_TEILNEHMER, cfg.funk, cfg.common.devName, ownAddr()))
            Serial.println("Funk nicht gestartet (WM-Master: Bindephrase im WebUI eintragen)");
        crsf.attach_stream(&funk);   // Port A bleibt frei
    } else {
        crsf.init_crsf(UPLINK_SERIAL, PIN_UPLINK_RX, PIN_UPLINK_TX);
        if (cfg.input == IN_CABLE_FUNK && funk.begin(FUNK_ZENTRALE, cfg.funk, cfg.common.devName, ownAddr()))
            crsf.attach_funk_stream(&funk);
    }
    crsf.setDeviceAddress(ownAddr());

    webBegin();
    if (cfg.common.wifiAlways) webEnableAP();
    else if (rcRestartKeepAp()) webEnableAP();   // v0.5.8: gewollter Neustart mit WLAN an
    else if (waitForWifiButton()) webEnableAP();

    sportLipoUsePollIds(cfg.sportPollId);
    sportLipoUseSourceIndex(&cfg.sportSrc);   // v0.4.3
    leakUseConfig(&cfg.leak[0], 0);           // v0.4.5: Leckagesensor Port B
    leakUseConfig(&cfg.leak[1], 1);           // v0.5.4: Leckagesensor Port C
    uartPorts[0].role = cfg.common.role[0]; uartPorts[0].baud = cfg.common.baud[0];
    uartPorts[1].role = cfg.common.role[1]; uartPorts[1].baud = cfg.common.baud[1];
    uartPortsBegin(uartPorts, 2, crsf, true);

    outBegin();   // v0.5.0: Ausgaenge (nur wenn eingeschaltet)
    buildLuaMenu();
    cfgSave();   // fehlende Schluessel beim ersten Start anlegen
    Serial.printf("CRSF-Router %s, RC_Common %s, Adresse 0x%02X, Lua %u Felder\n",
                  FW_VERSION, RC_COMMON_VERSION, ownAddr(), (unsigned)luaMenu.size());
}

void loop() {
    unsigned long now = millis();
    rcFactoryLoop();   // v0.4.4: Werkseinstellung/Rueckholen, startet danach neu
    webLoop();
    uartPortsUpdate();

    funk.loop();   // v0.4.0: vor read_packets()
    crsf.read_packets(0);
    crsf.route_packets();
    static uint32_t lastValid = 0;
    uint32_t vf = crsf.getValidFrames();
    if (vf != lastValid) { lastValid = vf; busOk = true; lastFrameMs = now; }
    if (now - lastFrameMs > CRSF_TIMEOUT_MS) busOk = false;

    readSensors();
    if (busOk) uartPortsTelemetry(crsf);
    sendOwnTelemetry();
    updateLed();
    checkWifiButton(now);
    printUplinkDiag(now);

    if (crsf.getDeviceInfoReplyPending() && now - crsf.getPingTime() >= slotDelayMs()) {
        crsf.setDeviceInfoReplyPending(false);
        char dn[32];
        snprintf(dn, sizeof(dn), "%s@%d", cfg.common.devName, cfg.common.moduleAddr);
        crsf.send_device_info(dn, luaMenu.maxId(), FW_PARAM_VERSION);
    }
    if (crsf.getDeviceReadReplyPending()) {
        uint8_t id = crsf.getParamReadIndex();
        crsf.setDeviceReadReplyPending(false);
        luaMenu.send(crsf, id);
    }
    if (crsf.getDeviceWriteReplyPending()) {
        uint8_t id = crsf.getParamWriteIndex(), v = crsf.getParamWriteValue();
        crsf.setDeviceWriteReplyPending(false);
        luaMenu.write(id, v);
        luaMenu.send(crsf, id);
    }
    // Schaltbefehle (WM-Protokoll) gehen weiter an die Module hinten; seit
    // v0.5.0 wertet der Router sie auch fuer die eigenen Ausgaenge aus.
    if (crsf.getDeviceCommandReplyPending()) { crsf.setDeviceCommandReplyPending(false); outCommand(); }
    outUpdate(now, outFailsafe(now));   // v0.5.0

    if (cfgDirty && now - cfgDirtyMs >= 500) cfgSave();

    if (wifiFailsafe.check(now, cfg.common.wifiAlways, cfg.common.wifiAuto, cfg.common.wifiTimeout,
                           busOk, webApActive())) {
        Serial.println("Auto-WLAN: kein RC-Signal, WLAN an");
        webEnableAP();
    }

    rcRestartLoop();   // v0.5.8: Neustart aus Web/Lua, 500 ms nach der Antwort
}
