// Simulierter CRSF-Router (Firmware RC_CRSF_Router, ESP32-S3 Zero).
// Startwerte aus dem Code: build.py fuehrt configJson() und
// routerStatusJson() trocken aus (nach cfgDefaults()), Pins aus pins.h.
PST.register('mock_router', function (variant, ctx) {
  var K = ctx.variant.consts || {};
  var M = PST.autoMock(ctx, {});
  var C = M.get('/api/config');
  var boot = { input: C.input, b: C.portb_role, c: C.portc_role, addr: C.moduleAddr };
  var apActive = true, ledGrb = 0, restart = 0;
  var IN = ['Kabel', 'Kabel + Funk (Zentrale)', 'Funk (Teilnehmer)', 'Funk (WM-Master)'];
  var ROLES = ['Aus', 'CRSF', 'S.Port', 'GPS', 'Raw', 'Leck'];
  // v0.4.5: Rolle Leck (5) an Port B/C (RX 5 / RX 7, beide ADC), aktiv erst nach Neustart
  // v0.5.4: je Port ein Fuehler, Port B = leak_*, Port C = leak2_*
  var adc = function () { return true; };
  var leak = PST.leak({ slots: [
    { cfg: C, selected: function () { return C.portb_role === 5; }, active: function () { return boot.b === 5; }, adc: adc },
    { cfg: C, selected: function () { return C.portc_role === 5; }, active: function () { return boot.c === 5; }, adc: adc }] });
  var common = PST.common({
    name: function () { return C.devName; }, addr: function () { return C.moduleAddr; },
    funkRole: function () { return boot.input === 1 ? 'Zentrale' : (boot.input === 2 ? 'Teilnehmer' : (boot.input === 3 ? 'WM-Teilnehmer' : null)); },
    funkUid: function () { return C.funk_uid || ''; },   // v0.5.2 WM-Master
    funkCfg: function () { return { id: C.funk_id, ch: C.funk_ch, pwr: C.funk_pwr, rate: C.funk_rate, back: C.funk_back }; },
    backupData: function () { return C; }
  });
  // v0.4.4: Werkseinstellung mit Rueckhol-Kopie (NVS "router")
  var C0 = PST.copy(C);
  var factory = PST.factory({ ap: 'CRSF-Router', sounds: false,
    save: function () { return { c: PST.copy(C), led: ledGrb }; },
    load: function (x) { PST.assign(C, x.c); ledGrb = x.led; },
    reset: function () { var v = C.version; PST.assign(C, C0); if (v != null) C.version = v; ledGrb = 0; } });
  var t0 = Date.now();
  function status() {
    var s = JSON.parse(JSON.stringify(M.get('/api/status'))), t = (Date.now() - t0) / 1000;
    s.rc = true; s.lq = 100;
    s.rxBytes = Math.round(t * 2900); s.rxFrames = Math.round(t * 150); s.rxCrc = 0;
    s.moduleAddr = boot.addr; s.input = boot.input; s.funk = common.funkSummary() || 0;
    s.volt = C.voltMode ? 7.84 + C.voltCorr / 10 : 0; s.temp = 41.5; s.uptime = Math.round(t) + 37;
    s.fwdDown = Math.round(t * 150); s.fwdUp = Math.round(t * 12); s.dropped = 0; s.crcDown = 0;
    s.ledText = boot.input ? 'Funk' : 'CRSF ok';
    s.ports = [{ name: 'B', role: boot.b, baud: C.portb_baud, duplicate: false }, { name: 'C', role: boot.c, baud: C.portc_baud, duplicate: false }];
    s.cells = (boot.b === 2 || boot.c === 2) ? [{ id: 2, online: true, cells: 3, total: 11.82 }, { id: 3, online: true, cells: 3, total: 11.79 }] : [];
    if (s.cells.length) {   // v0.4.7: S.Port komplett (Beispiel: 2 FLVSS + GPS-Koordinator an einer Leitung)
      s.sportBus = { gps: { lat: 51.2277, lon: 6.7735, alt: 38, kmh: 4.2, crs: 87.5 }, sats: 9 };
      s.sportScan = { polls: 900, ids: [{ id: 2, poll: 'A1', age: 40, frames: 310, d: [['0300', 310, '0C4D3122']] },
        { id: 3, poll: '22', age: 70, frames: 305, d: [['0300', 305, '0C4A3122']] },
        { id: 4, poll: '83', age: 90, frames: 120, d: [['0800', 60, '1E9F4B40'], ['0410', 15, '0000005B']] }] };
    }
    var lk = leak.status(0); if (lk) s.leak = lk; else delete s.leak;   // v0.4.5
    var lk2 = leak.status(1); if (lk2) s.leak2 = lk2; else delete s.leak2;   // v0.5.4
    s.outEnable = !!C.outEnable; s.outs = outVals(t); s.outFs = false;   // v0.5.0: Ausgaenge
    if (boot.b === 3 || boot.c === 3) s.gps = { sats: 9, kmh: 12.4 }; else delete s.gps;
    return s;
  }
  // v0.5.0: Ausgaenge, C.out = 8 x "Modus,Nr,Umkehr,Min,Max,Hell,Blink,FS,FS-Wert"
  var outSel = 0;
  function outArr() { return String(C.out || '').split(';').map(function (r) { return r.split(',').map(Number); }); }
  function outVal(i, t) {
    var o = outArr()[i]; if (!C.outEnable || !o || !o[0]) return 'aus';
    var x = Math.sin(t / 2 + i) * 1000; if (o[2]) x = -x;   // Beispiel: Knueppel bzw. Widget bewegt sich langsam
    if (o[0] === 4) return Math.round(o[3] * 10 + (o[4] - o[3]) * 10 * (x + 1000) / 2000) + ' us';
    var on = x > 250;
    if (o[0] === 3) return Math.round(o[5] * (x + 1000) / 2000) + ' %';
    if (o[0] === 2) return (on && Math.floor(t * 100 / o[6]) % 2 === 0 ? o[5] : 0) + ' %';
    return (on ? o[5] : 0) + ' %';
  }
  function outVals(t) { var r = []; for (var i = 0; i < 8; i++) r.push(outVal(i, t)); return r; }
  function handle(m, path, q, b) {
    var r = factory.handle(m, path, q) || common.handle(m, path, q, b); if (r) return r;
    if (path === '/api/status') return PST.json(status());
    if (path === '/api/restart') { setTimeout(PST.reboot, 300); return PST.json({ ok: true }); }
    if (path === '/api/config' && m === 'POST') {
      var d = PST.parseBody(b);
      if (d.pass != null && String(d.pass).length < 8) delete d.pass;   // wie handleConfigPost()
      if (d.leak_test != null) { leak.test(+d.leak_test, 0); delete d.leak_test; }   // v0.4.5
      if (d.leak2_test != null) { leak.test(+d.leak2_test, 1); delete d.leak2_test; }   // v0.5.4
      if (d.funk_phrase) {   // v0.5.2: im Router MD5 wie ELRS; hier nur fuer das Beispiel
        var h = 0; for (var i = 0; i < d.funk_phrase.length; i++) h = (h * 31 + d.funk_phrase.charCodeAt(i)) >>> 0;
        C.funk_uid = d.funk_phrase === 'Meine Bindphrase' ? '8f:34:b8:30:45:7a'
          : [h >>> 24, (h >>> 16) & 255, (h >>> 8) & 255, h & 255, 0x45, 0x7a].map(function (x) { return ('0' + x.toString(16)).slice(-2); }).join(':');
        delete d.funk_phrase;
      }
      M.apply(JSON.stringify(d));
      return PST.json({ ok: true });
    }
    return M.handle(m, path, q, b);
  }
  // ── Lua, Funktionsnamen wie in RC_CRSF_Router.ino ──
  // v0.4.3: Poll-Bytes der Physical IDs 1..28 (RC_Common uart_roles.cpp)
  var SP_POLL = [0x00, 0xA1, 0x22, 0x83, 0xE4, 0x45, 0xC6, 0x67, 0x48, 0xE9, 0x6A, 0xCB, 0xAC, 0x0D,
    0x8E, 0x2F, 0xD0, 0x71, 0xF2, 0x53, 0x34, 0x95, 0x16, 0xB7, 0x98, 0x39, 0xBA, 0x1B];
  var BAUDS = [1, 9600, 19200, 38400, 57600, 115200, 230400, 420000], ROLE_BAUD = [0, 420000, 57600, 1, 115200];
  function role(a) { return a ? C.portc_role : C.portb_role; }
  var funkCfg = { get id() { return C.funk_id; }, set id(v) { C.funk_id = v; }, get ch() { return C.funk_ch; }, set ch(v) { C.funk_ch = v; },
    get pwr() { return C.funk_pwr; }, set pwr(v) { C.funk_pwr = v; }, get rate() { return C.funk_rate; }, set rate(v) { C.funk_rate = v; },
    get back() { return C.funk_back; }, set back(v) { C.funk_back = !!v; } };
  var lua = PST.mergeLua({ get: {}, set: {}, views: {} }, factory.lua, leak.lua, {
    get: {
      luaGetRole: function (a) { return role(a); }, luaGetBaud: function (a) { return Math.max(0, BAUDS.indexOf(a ? C.portc_baud : C.portb_baud)); },
      luaGetAddr: function () { return C.moduleAddr; }, luaGetVMode: function () { return C.voltMode; },
      luaGetVCorr: function () { return C.voltCorr + 5; }, luaGetTSend: function () { return C.tempSend ? 1 : 0; },
      luaGetWifiNow: function () { return apActive ? 1 : 0; }, luaGetWifiAuto: function () { return C.wifiAuto ? 1 : 0; },
      luaGetWifiTmo: function () { return C.wifiTimeout; }, luaGetWifiAlw: function () { return C.wifiAlways ? 1 : 0; },
      luaGetLedRgb: function () { return ledGrb; }, luaGetRestart: function () { return restart; },
      luaGetInput: function () { return C.input; },
      luaGetSportId: function (a) { var x = SP_POLL.indexOf(a ? C.sportId1 : C.sportId0); return x < 0 ? 1 : x; },
      luaGetSportSrc: function () { return C.sportSrc; },
      luaGetOutEn: function () { return C.outEnable ? 1 : 0; }, luaGetOutSel: function () { return outSel; },
      luaGetOut: function (k) { return outArr()[outSel][k]; }
    },
    set: {
      luaSetRole: function (a, v) { var k = a ? 'portc' : 'portb'; if (v !== C[k + '_role'] && ROLE_BAUD[v] && v !== 4) C[k + '_baud'] = ROLE_BAUD[v]; C[k + '_role'] = v; },
      luaSetBaud: function (a, v) { C[(a ? 'portc' : 'portb') + '_baud'] = BAUDS[v]; },
      luaSetAddr: function (a, v) { C.moduleAddr = v; boot.addr = v; }, luaSetVMode: function (a, v) { C.voltMode = v; },
      luaSetVCorr: function (a, v) { C.voltCorr = v - 5; }, luaSetTSend: function (a, v) { C.tempSend = !!v; },
      luaSetWifiNow: function (a, v) { apActive = !!v; }, luaSetWifiAuto: function (a, v) { C.wifiAuto = !!v; },
      luaSetWifiTmo: function (a, v) { C.wifiTimeout = v; }, luaSetWifiAlw: function (a, v) { C.wifiAlways = !!v; },
      luaSetLedRgb: function (a, v) { ledGrb = v ? 1 : 0; },
      luaSetRestart: function (a, v) { if (v) { restart = 1; setTimeout(function () { restart = 0; PST.reboot(); }, 300); } },
      luaSetInput: function (a, v) { C.input = v; },
      luaSetSportId: function (a, v) { C[a ? 'sportId1' : 'sportId0'] = SP_POLL[v]; },
      luaSetSportSrc: function (a, v) { C.sportSrc = v; },
      luaSetOutEn: function (a, v) { C.outEnable = !!v; }, luaSetOutSel: function (a, v) { outSel = v; },
      luaSetOut: function (k, v) { var o = outArr(); o[outSel][k] = v; if (o[outSel][0] !== 4 && o[outSel][1] > 8) o[outSel][1] = 8; C.out = o.map(function (r) { return r.join(','); }).join(';'); }
    },
    views: {
      luaShowVersion: function (it, v) { v.text = ctx.variant.version + ' S3'; },
      luaShowName: function (it, v) { v.text = C.devName; },
      luaShowPortsFolder: function (it, v) { v.name = 'Ports (B ' + ROLES[role(0)] + ', C ' + ROLES[role(1)] + ')'; },
      luaViewBaud: function (it, v) { if (!role(it.arg)) v.hidden = true; },
      luaViewSport: function (it, v) { if (role(0) !== 2 && role(1) !== 2) v.hidden = true; },
      luaViewVCorr: function (it, v) { if (!C.voltMode) v.hidden = true; },
      luaShowVolt: function (it, v) { v.text = status().volt.toFixed(2) + ' V'; },
      luaShowTemp: function (it, v) { v.text = '41.5 C'; },
      luaShowCount: function (it, v) { var s = status(); v.text = String([s.fwdDown, s.fwdUp, s.dropped, s.crcDown][it.arg]); },
      luaShowDup: function (it, v) { v.text = 'nein'; },
      luaShowOutFolder: function (it, v) { v.name = C.outEnable ? 'Ausgaenge (an)' : 'Ausgaenge (aus)'; },
      luaViewOutCh: function (it, v) { if (!C.outEnable || outArr()[outSel][0] !== 4) v.hidden = true; },
      luaViewOutSel: function (it, v) { if (!C.outEnable) v.hidden = true; },
      luaViewOut: function (it, v) {
        var o = outArr()[outSel], k = it.arg;
        if (!C.outEnable || (k >= 1 && !o[0])) { v.hidden = true; return; }
        if (k === 1 && o[0] === 4) v.hidden = true;
        if ((k === 3 || k === 4) && o[0] !== 4) v.hidden = true;
        if (k === 5 && o[0] === 4) v.hidden = true;
        if (k === 6 && o[0] !== 2) v.hidden = true;
        if (k === 8 && o[7] !== 2) v.hidden = true;
      },
      luaShowOutValue: function (it, v) { if (!C.outEnable) { v.hidden = true; return; } v.text = outVal(outSel, (Date.now() - t0) / 1000); },
      luaViewFunkInfo: function (it, v) { v.text = boot.input === 3 ? 'Platz 1 K1 ok' : (boot.input ? '1 Geg., 0.2% Verl., -48 dBm' : 'Funk aus'); }
    }
  }, PST.funkLua(funkCfg, function () { return C.input; }, function (v) { C.input = v; }));
  delete lua.set.luaSetFunkMode; delete lua.get.luaGetFunkMode;
  lua.views.luaShowFunkFolder = function (it, v) { v.name = boot.input ? 'Funk (' + ['', 'Zentrale', 'Teilnehmer', 'WM-Teilnehmer'][boot.input] + ', verbunden)' : 'Funk (aus)'; };
  return {
    handle: handle, get: lua.get, set: lua.set, views: lua.views,
    deviceName: function () { return C.devName; },
    reboot: function () { boot = { input: C.input, b: C.portb_role, c: C.portc_role, addr: C.moduleAddr }; },
    hw: function () {
      return [['Board', 'ESP32-S3 Zero'], ['Port A (Eingang)', 'RX ' + K.PIN_UPLINK_RX + ' / TX ' + K.PIN_UPLINK_TX],
        ['Port B', 'RX ' + K.PIN_PORTB_RX + ' / TX ' + K.PIN_PORTB_TX], ['Port C', 'RX ' + K.PIN_PORTC_RX + ' / TX ' + K.PIN_PORTC_TX],
        ['Status-LED', 'GPIO ' + K.PIN_STATUS_LED], ['Spannungsmessung', 'GPIO ' + K.PIN_VSENSE], ['Ausgänge 1-8', 'GPIO 2, 3, 4, 9, 10, 11, 12, 13' + (C.outEnable ? '' : ' (aus)')], ['Eingang (Start)', IN[boot.input]]];
    }
  };
});
