#ifndef ROUTER_CONFIG_H
#define ROUTER_CONFIG_H

/*
 * router_config.h  -  CRSF-Router: Einstellungen im NVS (Namensraum "router")
 *
 * Gemeinsame Werte (WLAN, Geraetename, Moduladresse, Rollen und Baudraten
 * von Port B/C) liegen unter den RC_Common-Schluesseln (settings_common.h),
 * die Router-eigenen Werte unter eigenen Schluesseln.
 */

#include <Arduino.h>
#include "src/RC_Common/settings_common.h"
#include "src/RC_Common/uart_roles.h"
#include "src/RC_Common/funk_link.h"
#include "src/RC_Common/leak_sensor.h"   // v0.4.5: Leckagesensor
#include "router_outputs.h"              // v0.5.0: Ausgaenge

// Spannung senden: 0 = Aus, 1 = als RxBt (Batterie-Frame 0x08),
// 2 = als Zellen-Wert (Frame 0x0E, Quelle 8)
static constexpr uint8_t VOLT_OFF   = 0;
static constexpr uint8_t VOLT_RXBT  = 1;
static constexpr uint8_t VOLT_CELLS = 2;

// Eingang (v0.4.0): 0 = Kabel (Port A), 1 = Kabel + Funk senden (Zentrale),
// 2 = Funk (Teilnehmer, Port A bleibt frei)
static constexpr uint8_t IN_CABLE      = 0;
static constexpr uint8_t IN_CABLE_FUNK = 1;
static constexpr uint8_t IN_FUNK       = 2;
static constexpr uint8_t IN_WM         = 3;   // v0.5.2: Teilnehmer am ESP-NOW-Master von Wilhelm Meier

struct RouterConfig {
    RcCommonSettings common;   // ssid, pass, ip, devName, moduleAddr, WLAN, role[2], baud[2]
    uint8_t voltMode;          // VOLT_*
    int8_t  voltCorr;          // Korrektur in 0,1 V, -5..+5
    bool    tempSend;          // Temperatur als CRSF-Telemetrie (0x0D)
    uint8_t sportPollId[2];    // S.Port Poll-Bytes Sensor 1/2
    uint8_t sportSrc;          // v0.4.3: Index Zellen-Quelle (0 = Quelle 1+2), NVS "spsrc"
    bool    ledRgb;            // LED-Farbreihenfolge: true = RGB (S3-Zero), false = GRB (WS2812-Standard)
    uint8_t input;             // IN_* (v0.4.0, NVS "input")
    FunkConfig funk;           // Funk (v0.4.0, NVS fkid/fkch/fkpwr/fkrate/fkback)
    LeakConfig leak[2];        // v0.4.5: Leckagesensor (Rolle Leck); v0.5.4: [0] Port B (NVS lk*), [1] Port C (NVS lk2*)
    bool    outEnable;         // v0.5.0: Ausgaenge an GPIO 2-13 benutzen (NVS "outen", Werk Aus)
    OutCfg  out[OUT_COUNT];    // v0.5.0: je Ausgang (NVS "outs", Bytes)
};

extern RouterConfig  cfg;
extern bool          cfgDirty;
extern unsigned long cfgDirtyMs;

void cfgDefaults();
void cfgLoad();
void cfgSave();
void cfgMarkDirty();
void cfgSanitize();

#endif
