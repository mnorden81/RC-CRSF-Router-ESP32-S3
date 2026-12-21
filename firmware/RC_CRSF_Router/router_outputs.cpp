// router_outputs.cpp - CRSF-Router, siehe router_outputs.h
#include "router_outputs.h"
#include "router_config.h"
#include "src/RC_Common/CRSF_ESP32/crsf_esp32.h"

extern CRSF crsf;   // RC_CRSF_Router.ino

// WM-Protokoll (wie Multiswitch einkanalFunctionCRSF)
static constexpr uint8_t WM_CODE   = 0xA1;
static constexpr uint8_t WM_SET    = 0x01;
static constexpr uint8_t WM_PROP   = 0x02;
static constexpr uint8_t WM_SET4   = 0x03;
static constexpr uint8_t WM_SET4M  = 0x09;

// LEDC: Servo 50 Hz / 14 Bit (1 Schritt ~1,2 us), sonst 1 kHz / 10 Bit
static constexpr uint32_t SERVO_HZ   = 50;
static constexpr uint8_t  SERVO_BITS = 14;
static constexpr uint32_t PWM_HZ     = 1000;
static constexpr uint8_t  PWM_BITS   = 10;

static uint8_t  attached[OUT_COUNT];    // 0 = nichts, 1 = PWM, 2 = Servo
static int16_t  lastUs[OUT_COUNT];      // Servo: letzte Ausgabe in us (0 = kein Puls)
static uint8_t  lastPct[OUT_COUNT];     // sonst: letzte Ausgabe in %
static bool     swOn[OUT_COUNT];        // Schalter/Blinken: Zustand mit Hysterese
static bool     inFs = false;
static bool     hadSignal = false;
static uint8_t  wmBits = 0;             // WM-Schalter 1-8 der eigenen Adresse
static uint8_t  wmProp[OUT_COUNT];      // MWprop 0-100 %

void outDefaults(OutCfg* o) {
    for (uint8_t i = 0; i < OUT_COUNT; i++) {
        o[i].mode  = OUTM_OFF;
        o[i].src   = OUTS_RC;
        o[i].num   = 5 + i;   // Kanal 5-12
        o[i].rev   = 0;
        o[i].sMin  = 100;     // 1000 us
        o[i].sMax  = 200;     // 2000 us
        o[i].pwm   = 100;
        o[i].blink = 50;      // 500 ms
        o[i].fs    = OUTF_HOLD;
        o[i].fsVal = 50;
    }
}

void outSanitize(OutCfg* o) {
    for (uint8_t i = 0; i < OUT_COUNT; i++) {
        OutCfg& c = o[i];
        if (c.mode > OUTM_SERVO) c.mode = OUTM_OFF;
        if (c.src > OUTS_WM) c.src = OUTS_RC;
        uint8_t maxNum = c.src == OUTS_WM ? 8 : 16;
        if (c.num < 1) c.num = 1;
        if (c.num > maxNum) c.num = maxNum;
        if (c.rev > 1) c.rev = 1;
        c.sMin = constrain(c.sMin, 50, 250);
        c.sMax = constrain(c.sMax, 50, 250);
        if (c.pwm > 100) c.pwm = 100;
        c.blink = constrain(c.blink, 5, 200);
        if (c.fs > OUTF_VALUE) c.fs = OUTF_HOLD;
        if (c.fsVal > 100) c.fsVal = 100;
    }
}

String outCfgString(const OutCfg* o) {
    String s;
    for (uint8_t i = 0; i < OUT_COUNT; i++) {
        const OutCfg& c = o[i];
        if (i) s += ';';
        s += String(c.mode) + ',' + c.src + ',' + c.num + ',' + c.rev + ',' + c.sMin + ',' + c.sMax + ',' +
             c.pwm + ',' + c.blink + ',' + c.fs + ',' + c.fsVal;
    }
    return s;
}

bool outCfgFromString(const String& s, OutCfg* o) {
    OutCfg t[OUT_COUNT];
    memcpy(t, o, sizeof(t));
    int pos = 0;
    for (uint8_t i = 0; i < OUT_COUNT; i++) {
        uint8_t* f = &t[i].mode;
        for (uint8_t k = 0; k < OUT_CFG_FIELDS; k++) {
            if (pos > (int)s.length()) return false;
            int e = pos;
            while (e < (int)s.length() && s[e] != ',' && s[e] != ';') e++;
            if (e == pos) return false;
            f[k] = (uint8_t)constrain(s.substring(pos, e).toInt(), 0, 255);
            pos = e + 1;
        }
    }
    outSanitize(t);
    memcpy(o, t, sizeof(t));
    return true;
}

static void detachPin(uint8_t i) {
    if (attached[i]) ledcDetach(OUT_PINS[i]);
    attached[i] = 0;
}

// LEDC passend zum Modus anhaengen (bei Modus-Wechsel neu)
static void attachPin(uint8_t i, uint8_t want) {
    if (attached[i] == want) return;
    detachPin(i);
    if (want == 0) { pinMode(OUT_PINS[i], INPUT); return; }
    bool ok = want == 2 ? ledcAttach(OUT_PINS[i], SERVO_HZ, SERVO_BITS)
                        : ledcAttach(OUT_PINS[i], PWM_HZ, PWM_BITS);
    if (ok) { attached[i] = want; ledcWrite(OUT_PINS[i], 0); }
}

void outBegin() {
    for (uint8_t i = 0; i < OUT_COUNT; i++) {
        attached[i] = 0; lastUs[i] = 0; lastPct[i] = 0; swOn[i] = false; wmProp[i] = 0;
        if (cfg.outEnable) pinMode(OUT_PINS[i], INPUT);
    }
}

static void writeUs(uint8_t i, int16_t us) {
    lastUs[i] = us;
    uint32_t d = us <= 0 ? 0 : (uint32_t)us * ((1UL << SERVO_BITS) - 1) / 20000UL;
    ledcWrite(OUT_PINS[i], d);
}

static void writePct(uint8_t i, uint8_t pct) {
    lastPct[i] = pct;
    ledcWrite(OUT_PINS[i], (uint32_t)pct * ((1UL << PWM_BITS) - 1) / 100UL);
}

// Eingang als -1000..+1000 (Mitte 0), aus RC-Kanal oder WM-Schalter/MWprop
static int16_t outInput(const OutCfg& c, uint8_t i) {
    int16_t t;
    if (c.src == OUTS_WM) {
        if (c.mode == OUTM_DIM) t = (int16_t)wmProp[c.num - 1] * 20 - 1000;
        else t = bitRead(wmBits, c.num - 1) ? 1000 : -1000;
    } else {
        // CRSF 172..1811 = 988..2012 us
        int32_t us = 1500 + ((int32_t)crsf.get_crfs_channels(c.num - 1) - 992) * 5 / 8;
        t = (int16_t)constrain((us - 1500) * 2, -1000, 1000);
    }
    return c.rev ? -t : t;
}

static int16_t servoUs(const OutCfg& c, int32_t t) {   // t -1000..1000
    int32_t a = (int32_t)c.sMin * 10, b = (int32_t)c.sMax * 10;
    return (int16_t)(a + (b - a) * (t + 1000) / 2000);
}

void outUpdate(unsigned long now, bool failsafe) {
    if (!cfg.outEnable) {
        for (uint8_t i = 0; i < OUT_COUNT; i++) if (attached[i]) { detachPin(i); pinMode(OUT_PINS[i], INPUT); }
        return;
    }
    if (!failsafe) hadSignal = true;
    inFs = failsafe;
    for (uint8_t i = 0; i < OUT_COUNT; i++) {
        const OutCfg& c = cfg.out[i];
        attachPin(i, c.mode == OUTM_OFF ? 0 : c.mode == OUTM_SERVO ? 2 : 1);
        if (!attached[i]) continue;
        if (failsafe) {
            // vor dem ersten Signal: aus bzw. kein Servopuls
            if (!hadSignal || c.fs == OUTF_OFF) { if (c.mode == OUTM_SERVO) writeUs(i, 0); else writePct(i, 0); }
            else if (c.fs == OUTF_VALUE) {
                if (c.mode == OUTM_SERVO) writeUs(i, servoUs(c, (int32_t)c.fsVal * 20 - 1000));
                else writePct(i, c.fsVal);
            }
            if (!hadSignal || c.fs != OUTF_HOLD) continue;
            // Halten: mit den letzten gueltigen Kanalwerten normal weiter (wie Multiswitch)
        }
        int16_t t = outInput(c, i);
        if (t > 250) swOn[i] = true;
        else if (t < 150) swOn[i] = false;
        switch (c.mode) {
            case OUTM_SWITCH: writePct(i, swOn[i] ? c.pwm : 0); break;
            case OUTM_BLINK: {
                bool ph = (now / ((unsigned long)c.blink * 10UL)) % 2 == 0;
                writePct(i, swOn[i] && ph ? c.pwm : 0);
                break;
            }
            case OUTM_DIM:   writePct(i, (uint8_t)((int32_t)c.pwm * (t + 1000) / 2000)); break;
            case OUTM_SERVO: writeUs(i, servoUs(c, t)); break;
        }
    }
}

static uint8_t compressSwitches(uint16_t state) {
    uint8_t r = 0;
    for (uint8_t i = 0; i < 8; i++) r |= ((state >> (i * 2)) & 0x1) << i;
    return r;
}

// WM-Befehle des Widgets an die eigene Moduladresse (wie Multiswitch)
void outCommand() {
    if (!cfg.outEnable || crsf.get_cmd_buffer(5) != WM_CODE) return;
    uint8_t me = (uint8_t)cfg.common.moduleAddr;
    uint8_t cmd = crsf.get_cmd_buffer(6);
    if (cmd == WM_SET4) {
        if (crsf.get_cmd_buffer(7) == me)
            wmBits = compressSwitches(((uint16_t)crsf.get_cmd_buffer(8) << 8) | crsf.get_cmd_buffer(9));
    } else if (cmd == WM_SET4M) {
        uint8_t count = min((uint8_t)crsf.get_cmd_buffer(7), (uint8_t)7);
        for (uint8_t i = 0; i < count; i++)
            if (crsf.get_cmd_buffer(8 + 3 * i) == me)
                wmBits = compressSwitches(((uint16_t)crsf.get_cmd_buffer(9 + 3 * i) << 8) | crsf.get_cmd_buffer(10 + 3 * i));
    } else if (cmd == WM_SET) {
        if (crsf.get_cmd_buffer(7) == me) wmBits = crsf.get_cmd_buffer(8);
    } else if (cmd == WM_PROP) {
        uint8_t ch = crsf.get_cmd_buffer(8);
        if (crsf.get_cmd_buffer(7) == me && ch < OUT_COUNT) wmProp[ch] = min((uint8_t)crsf.get_cmd_buffer(9), (uint8_t)100);
    }
}

const char* outValueText(uint8_t i, char* buf, size_t n) {
    const OutCfg& c = cfg.out[i];
    if (!cfg.outEnable || c.mode == OUTM_OFF || !attached[i]) snprintf(buf, n, "aus");
    else if (c.mode == OUTM_SERVO) {
        if (lastUs[i] <= 0) snprintf(buf, n, "kein Puls%s", inFs ? " (FS)" : "");
        else snprintf(buf, n, "%d us%s", lastUs[i], inFs ? " (FS)" : "");
    } else snprintf(buf, n, "%u %%%s", lastPct[i], inFs ? " (FS)" : "");
    return buf;
}

String outStatusJson() {
    String j = "\"outs\":[";
    char b[24];
    for (uint8_t i = 0; i < OUT_COUNT; i++) {
        if (i) j += ',';
        j += "\"" + String(outValueText(i, b, sizeof(b))) + "\"";
    }
    j += "],\"outFs\":" + String(inFs ? "true" : "false");
    return j;
}
