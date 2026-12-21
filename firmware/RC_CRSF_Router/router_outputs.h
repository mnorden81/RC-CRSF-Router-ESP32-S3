#ifndef ROUTER_OUTPUTS_H
#define ROUTER_OUTPUTS_H

/*
 * router_outputs.h  -  CRSF-Router: 8 Ausgaenge an den freien GPIOs (v0.5.0)
 *
 * Wahlweise: Einstellung "Ausgaenge" Aus/An (Werkseinstellung Aus). Bei Aus
 * bleiben die Pins Eingaenge und der Router arbeitet wie vorher.
 *
 * Ausgang 1-8 = GPIO 2, 3, 4, 9, 10, 11, 12, 13 (S3-Zero-Leisten).
 * Je Ausgang:
 *   Modus    Aus / Schalter / Blinken / Dimmer / Servo
 *   Quelle   RC-Kanal 1-16 oder WM-Schalter 1-8 (Multiswitch-Befehle des
 *            Widgets an die Moduladresse des Routers, MWprop fuer Dimmer)
 *   Umkehr, Servo Min/Max (x10 us), Helligkeit %, Blinkzeit (x10 ms),
 *   Failsafe Halten / Aus / Wert, Failsafe-Wert %
 * Failsafe: kein Kanal-Frame seit 1 s (oder Funk-Teilnehmer meldet ELRS-Link weg).
 *
 * Pins liefern nur 3,3 V und wenige mA: Lasten brauchen einen Treiber
 * (MOSFET, ULN/UDN), Servos ihre Versorgung direkt vom Empfaenger/BEC.
 */

#include <Arduino.h>

static constexpr uint8_t OUT_COUNT = 8;
static constexpr uint8_t OUT_PINS[OUT_COUNT] = {2, 3, 4, 9, 10, 11, 12, 13};

// Modus
static constexpr uint8_t OUTM_OFF    = 0;
static constexpr uint8_t OUTM_SWITCH = 1;
static constexpr uint8_t OUTM_BLINK  = 2;
static constexpr uint8_t OUTM_DIM    = 3;
static constexpr uint8_t OUTM_SERVO  = 4;
// Quelle
static constexpr uint8_t OUTS_RC = 0;
static constexpr uint8_t OUTS_WM = 1;
// Failsafe
static constexpr uint8_t OUTF_HOLD  = 0;
static constexpr uint8_t OUTF_OFF   = 1;
static constexpr uint8_t OUTF_VALUE = 2;

struct OutCfg {
    uint8_t mode;    // OUTM_*
    uint8_t src;     // OUTS_*
    uint8_t num;     // RC-Kanal 1-16 bzw. WM-Schalter 1-8
    uint8_t rev;     // 0/1 Umkehr
    uint8_t sMin;    // Servo min, x10 us (50-250)
    uint8_t sMax;    // Servo max, x10 us (50-250)
    uint8_t pwm;     // Helligkeit 0-100 % (Schalter/Blinken, Dimmer = Maximum)
    uint8_t blink;   // Blinkzeit an = aus, x10 ms (5-200)
    uint8_t fs;      // OUTF_*
    uint8_t fsVal;   // Failsafe-Wert 0-100 % (Servo: Weg von Min nach Max)
};
static constexpr uint8_t OUT_CFG_FIELDS = 10;

void outDefaults(OutCfg* o);
void outSanitize(OutCfg* o);
String outCfgString(const OutCfg* o);              // "m,s,n,r,a,b,p,k,f,v;..." fuer /api/config
bool   outCfgFromString(const String& s, OutCfg* o);

void outBegin();                                   // Pins nach cfg.outEnable einrichten
void outUpdate(unsigned long now, bool failsafe);  // jede loop()
void outCommand();                                 // WM-Befehl aus crsf.get_cmd_buffer()
String outStatusJson();                            // "outs":[...] fuer /api/status
const char* outValueText(uint8_t i, char* buf, size_t n);

#endif
