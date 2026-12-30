// router_config.cpp - CRSF-Router, siehe router_config.h
#include "router_config.h"
#include <Preferences.h>

static const char* NVS_NS = "router";

RouterConfig  cfg;
bool          cfgDirty   = false;
unsigned long cfgDirtyMs = 0;

void cfgDefaults() {
    memset(&cfg, 0, sizeof(cfg));
    RcCommonSettings& s = cfg.common;
    strncpy(s.ssid,    "CRSF-Router", sizeof(s.ssid) - 1);
    strncpy(s.pass,    "123456789",   sizeof(s.pass) - 1);
    strncpy(s.ip,      "192.168.1.1", sizeof(s.ip) - 1);
    strncpy(s.devName, "CRSF-Router", sizeof(s.devName) - 1);
    s.moduleAddr  = 15;            // 0xCF, kollidiert nicht mit Multiswitch-Vorgaben 0/1
    s.wifiAuto    = false;         // v0.5.8: Auto-WLAN ohne RC-Signal ab Werk aus (alle Module gleich)
    s.wifiTimeout = 60;
    s.wifiAlways  = true;          // v0.5.8: WLAN ab Werk dauerhaft an (alle Module gleich)
    s.role[0]     = UROLE_CRSF;
    s.role[1]     = UROLE_CRSF;
    s.baud[0]     = uartRoleDefaultBaud(UROLE_CRSF);
    s.baud[1]     = uartRoleDefaultBaud(UROLE_CRSF);
    cfg.voltMode       = VOLT_OFF; // erst einschalten, wenn der Spannungsteiler bestueckt ist
    cfg.voltCorr       = 0;
    cfg.tempSend       = false;
    cfg.sportPollId[0] = SPORT_POLL_DEFAULT[0];   // Physical ID 2 = A1 (Werkseinstellung FLVSS)
    cfg.sportPollId[1] = SPORT_POLL_DEFAULT[1];   // Physical ID 3 = 22
    cfg.sportSrc       = 0;                       // Quelle 1+2
    cfg.ledRgb         = true;     // S3-Zero: Rot und Gruen sind gegenueber WS2812 vertauscht
    cfg.input          = IN_CABLE;
    cfg.funk           = FunkConfig();
    cfg.leak[0]        = LEAK_DEFAULT;   // v0.4.5; v0.5.4: Port B Telemetrie-ID 5
    cfg.leak[1]        = LEAK_DEFAULT2;  // v0.5.4: Port C Telemetrie-ID 6
    cfg.outEnable      = false;          // v0.5.0: Router wie bisher, bis man die Ausgaenge einschaltet
    outDefaults(cfg.out);
}

void cfgSanitize() {
    rcSettingsSanitize(cfg.common);
    if (cfg.common.moduleAddr < 0 || cfg.common.moduleAddr > 15) cfg.common.moduleAddr = 15;
    if (cfg.voltMode > VOLT_CELLS) cfg.voltMode = VOLT_OFF;
    if (cfg.voltCorr < -5) cfg.voltCorr = -5;
    if (cfg.voltCorr > 5)  cfg.voltCorr = 5;
    if (cfg.input > IN_WM) cfg.input = IN_CABLE;
    for (uint8_t i = 0; i < 2; i++)   // v0.4.3: nur gueltige Poll-Bytes
        if (sportPollToIndex(cfg.sportPollId[i]) >= SPORT_ID_COUNT) cfg.sportPollId[i] = SPORT_POLL_DEFAULT[i];
    cfg.sportSrc = sportSourceClamp(cfg.sportSrc);
    funkConfigClamp(cfg.funk);
    outSanitize(cfg.out);
}

void cfgLoad() {
    cfgDefaults();
    Preferences p;
    p.begin(NVS_NS, true);
    rcSettingsLoad(p, cfg.common, nullptr);
    cfg.voltMode       = (uint8_t)p.getInt("vmode", cfg.voltMode);
    cfg.voltCorr       = (int8_t)p.getInt("vcorr", cfg.voltCorr);
    cfg.tempSend       = p.getInt("tsend", cfg.tempSend ? 1 : 0) != 0;
    cfg.sportPollId[0] = (uint8_t)p.getInt("spid0", cfg.sportPollId[0]);
    cfg.sportPollId[1] = (uint8_t)p.getInt("spid1", cfg.sportPollId[1]);
    cfg.sportSrc       = (uint8_t)p.getInt("spsrc", cfg.sportSrc);
    cfg.ledRgb         = p.getInt("ledrgb", cfg.ledRgb ? 1 : 0) != 0;
    cfg.input          = (uint8_t)p.getInt("input", cfg.input);
    funkConfigLoad(p, cfg.funk);
    // v0.4.5: Leckagesensor; v0.5.4: je Port einer (RC_Common 1.13.0)
    bool leakOld = leakNvsHasSlot(p, 0) && !leakNvsHasSlot(p, 1);
    leakNvsLoad(p, cfg.leak[0], 0);
    leakNvsLoad(p, cfg.leak[1], 1);
    if (leakOld) {
        // Update von einer Version mit einem Fuehler: die alten Einstellungen
        // gehoeren zu dem Port, der Leck hatte (bisher meist Port C). Der
        // andere Port bekommt eine Kopie mit der naechsten Telemetrie-ID.
        LeakConfig old = cfg.leak[0], other = old;
        other.teleId = old.teleId < 31 ? old.teleId + 1 : 30;
        bool onC = cfg.common.role[1] == UROLE_LECK && cfg.common.role[0] != UROLE_LECK;
        cfg.leak[onC ? 1 : 0] = old;
        cfg.leak[onC ? 0 : 1] = other;
    }
    cfg.outEnable      = p.getInt("outen", 0) != 0;   // v0.5.0
    if (p.getBytesLength("outs") == sizeof(cfg.out)) p.getBytes("outs", cfg.out, sizeof(cfg.out));
    p.end();
    cfgSanitize();
}

void cfgSave() {
    cfgSanitize();
    Preferences p;
    p.begin(NVS_NS, false);
    rcSettingsSave(p, cfg.common);
    p.putInt("vmode", cfg.voltMode);
    p.putInt("vcorr", cfg.voltCorr);
    p.putInt("tsend", cfg.tempSend ? 1 : 0);
    p.putInt("spid0", cfg.sportPollId[0]);
    p.putInt("spid1", cfg.sportPollId[1]);
    p.putInt("spsrc", cfg.sportSrc);
    p.putInt("ledrgb", cfg.ledRgb ? 1 : 0);
    p.putInt("input", cfg.input);
    funkConfigSave(p, cfg.funk);
    leakNvsSave(p, cfg.leak[0], 0);   // v0.4.5: Leckagesensor Port B
    leakNvsSave(p, cfg.leak[1], 1);   // v0.5.4: Leckagesensor Port C
    p.putInt("outen", cfg.outEnable ? 1 : 0);   // v0.5.0
    p.putBytes("outs", cfg.out, sizeof(cfg.out));
    p.end();
    cfgDirty = false;
}

void cfgMarkDirty() {
    cfgDirty   = true;
    cfgDirtyMs = millis();
}
