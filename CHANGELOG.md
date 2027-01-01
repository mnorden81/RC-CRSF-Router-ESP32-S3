# Versionsgeschichte RC-CRSF-Router-ESP32-S3

Die Version wird bei jeder Änderung erhöht, auch die CRSF „Parameter Version Number“ im DEVICE_INFO. Neueste Version oben.

## v0.5.11
- **Fix: Im Lua stand bei einem Ausgang im Modus „Servo“ weiter „WM-Schalter“ statt „RC-Kanal“.** Die Funktion war richtig (Servo folgt dem RC-Kanal 1–16), nur die Beschriftung nicht: Die Firmware hat das Feld je nach Modus umbenannt, das ELRS-Lua am Sender liest Feldnamen aber nur beim ersten Laden. Jetzt sind es zwei Felder, „WM-Schalter“ (1–8, bei Schalter, Blinken, Dimmer) und „RC-Kanal“ (1–16, nur bei Servo). Es ist immer nur das passende zu sehen, auch direkt nach dem Umstellen des Modus.
- Die Lua-Feldnummern ab „Umkehr“ rücken dadurch um eins nach hinten (Ausgänge 49–62, Leckagesensor Port C 63–68). Einstellungen bleiben erhalten.
- Noch nicht auf Hardware getestet.

## v0.5.10 (RC_Common 1.15.2)
- **Fix: Lua-Menü über Funk lief mit der vorigen Version langsam (RC_Common 1.15.2).** Die neue Sendebremse ließ bei Stau auch Pakete mit Lua-Anfragen aus, der Sender musste dann nachfragen. Pakete mit Lua, Kommandos oder Telemetrie haben jetzt Vorrang (bis 16 statt 6 offene Pakete), nur reine Kanal-Frames werden bei Stau ausgelassen.
- **Funk sendet jetzt mit 6 Mbit/s statt 1 Mbit/s** (wie schon der WM-Modus). Eine Zentrale schickt jedes Paket einzeln an jeden Teilnehmer, bei 4 Teilnehmern 400 Pakete pro Sekunde. Mit 1 Mbit/s war die Luft so voll, dass am D1 Mini rund 40 % davon ausfielen (Verlust-Anzeige beim Teilnehmer). Alle Teile empfangen jede Rate, ältere Firmware bleibt kompatibel. Die Reichweite ist etwas geringer, im Modell spielt das keine Rolle.
- Noch nicht auf Hardware getestet.

## v0.5.9 (RC_Common 1.15.1)
- **Fix: Funk (ESP-NOW) brach nach 1–2 Minuten dauerhaft ab, alle Sensoren gingen verloren (RC_Common 1.15.1).** Aufgefallen am RC-Modellbauer-Soundmodul (D1 Mini) als Zentrale: Nach einem kurzen Stau im Funkteil startete die Selbstheilung ESP-NOW neu, danach war die Warteschlange sofort wieder voll, und das Modul startete den Funk bis zu 8-mal pro Sekunde neu. Es kam nichts mehr durch, die Teilnehmer gingen in den Failsafe und die WebUI war kaum noch erreichbar.
- Jetzt sind höchstens 6 Pakete gleichzeitig unterwegs. Ist das Funkteil voll, wird ein Paket ausgelassen (das nächste Kanal-Frame kommt wenige ms später), das gilt nicht mehr als Fehler. Neu gestartet wird nur noch, wenn 2 s lang gar keine Quittung kommt oder 50 echte Sendefehler hintereinander auftreten, und höchstens einmal je 10 s.
- Das serielle Protokoll nennt beim ersten Sendefehler und bei jedem Neustart den genauen Fehler, offene Pakete und freien Speicher; `/api/funk` hat dazu `lasterr` und `txbusy`.
- Gleicher Funk-Code in allen Modulen mit Funk, deshalb überall mit dieser Version.
- Noch nicht auf Hardware getestet.

## v0.5.8 (RC_Common 1.15.0)
- **Neustart einheitlich mit allen Modulen (RC_Common 1.15.0).** Ablauf wie bisher (speichern, 0,5 s nach der Antwort neu starten), jetzt aber über denselben Baustein wie in allen anderen Modulen. Firmware-Update und Werkseinstellung starten ebenfalls darüber neu. Neue Taste „Neustart“ auch in der Karte System.
- **WLAN bleibt nach einem Neustart an.** War das WLAN vor dem Neustart an (auch nur per BOOT-Taste, Lua oder Auto-WLAN), ist es danach sofort wieder an. Vorher war es nach „Neustart“ oder einem Update aus, solange ein RC-Signal anlag. Nach Strom aus gilt wie bisher „Dauerhaft an“ bzw. die BOOT-Taste.
- Die Seite wartet nach einem Neustart oder Update, bis der Router wieder antwortet, und lädt dann neu.
- **WLAN-Werkseinstellung wie bei allen Modulen:** „Dauerhaft an“ ein (bisher aus), Auto-WLAN ohne RC-Signal aus (bisher ein). Gilt für neue Router und nach einer Werkseinstellung, gespeicherte Einstellungen bleiben.
- Noch nicht auf Hardware getestet.

## v0.5.7 (RC_Common 1.14.1)
- **Schwelle bei „Modul S8050“ ausgeblendet (RC_Common 1.14.1).** Beim roten Modul wirkt die Schwelle nicht (nass ab 0,1 V fest). Die Zeile „Schwelle“ ist dann in der Weboberfläche und im Lua-Menü ausgeblendet, bei den anderen Versorgungen bleibt sie wie bisher.
- Noch nicht auf Hardware getestet.

## v0.5.6 (RC_Common 1.14.0)
- **Rotes Wasserstands-Modul (S8050) als Lecksensor (RC_Common 1.14.0):** Neue Leck-Versorgung „Modul S8050“ für das rote „Water Level Sensor“-Modul mit den Pins S, +, −. Anschluss: S an RX, + an TX, − an GND (+ nie an +5V). TX liefert die 3,3 V nur während der Messung. Das Modul arbeitet umgekehrt wie der Grove: Wasser lässt S steigen, nass ab 100 mV (trocken misst das Modul 0 mV). Die Einstellung „Schwelle“ gilt dafür nicht. Je Port einstellbar.
- Schwelle nach Messung am roten Modul gesetzt (trocken 0 mV, Testversion am Router).

## v0.5.5 (RC_Common 1.13.1)
- **Funk ließ sich nach dem WM-Master nicht mehr sauber zurückstellen.** Die Bindephrase für den WM-Master galt nach dem Zurückstellen auch im eigenen Funk (Zentrale/Teilnehmer). Dann zählte statt der Kennung die UID aus der Phrase, und der Router fand Zentrale oder CRSF-Link ohne Phrase nicht mehr. Jetzt sind beide Phrasen getrennt: Die Phrase im Modus WM-Master gilt nur dort, die optionale Phrase für Zentrale/Teilnehmer wird extra gespeichert. Das Feld „ELRS-Bindephrase“ und „Bindungs-UID“ im WebUI zeigen jeweils die Phrase der gewählten Betriebsart. Eine bisher gespeicherte Phrase bleibt die WM-Phrase; wer im eigenen Funk eine Phrase nutzte, trägt sie dort neu ein.
- **WM-Master: WLAN sprang mit der Kanalsuche mit.** Solange der Router den WM-Master suchte, wechselte es alle 0,25 s den Funkkanal, und der WLAN-Zugang sprang mit (Handy/Laptop verloren die Verbindung, Einstellungen kamen nicht an). Jetzt sucht es nur bei ausgeschaltetem WLAN. Ist das WLAN an, bleibt es auf dem Startkanal, der dann zum Master passen muss (Vorgabe Kanal 1).
- **WM-Master ohne Bindephrase startet keinen Funk mehr.** Vorher liefen WLAN-Client und ESP-NOW trotzdem an (rund 47 KB Speicher) und CRSF über das Kabel war gesperrt. Jetzt nimmt der Router den Eingang über das Kabel (Port A), Lua und WebUI bleiben erreichbar (wie Sound-Basis v7.52).
- Noch nicht auf Hardware getestet.

## v0.5.4 (RC_Common 1.13.0)
- **Zwei Leckagesensoren getrennt (RC_Common 1.13.0):** Die Rolle „Leck“ geht jetzt an Port B und Port C gleichzeitig, je Port ein Fühler. Jeder Fühler hat eigene Einstellungen (Versorgung, Alarm nach, Schwelle) und eine eigene Telemetrie-ID, ab Werk Port B = 5 und Port C = 6. Am Sender erscheinen zwei Temp-Sensoren, die man z. B. „Leck vorn“ und „Leck hinten“ nennen kann. Vorher wurde ein zweiter Port mit „Leck“ abgeschaltet.
  - Lua (Ordner Ports): „Leck B …“ (Felder 43–48, wie bisher) und neu „Leck C …“ (Felder 62–67), jeweils nur sichtbar, wenn der Port die Rolle Leck hat.
  - WebUI Reiter Ports: je Port ein eigener Block „Leck Port B“ / „Leck Port C“ mit Status und „Alarm testen“; Übersicht zeigt beide Fühler.
  - Update von v0.5.3: Die bisherigen Leck-Einstellungen bleiben bei dem Port, der schon „Leck“ hat (bisher meist Port C, Telemetrie-ID bleibt). Der andere Port bekommt eine Kopie mit der nächsten Telemetrie-ID (z. B. 6).
  - Die beiden Fühler messen um 0,5 s versetzt. Host-Test `test_leak_lua_two_slots`.
- Noch nicht auf Hardware getestet.

## v0.5.3 (RC_Common 1.12.0)
- **Eigener Funk optional mit Bindephrase (RC_Common 1.12.0):** Bei Zentrale und Teilnehmer kann jetzt statt der Fahrzeug-Kennung eine Bindephrase gelten (WebUI Funk, Feld „ELRS-Bindephrase“, „Löschen“ = wieder Kennung). Das Modul rechnet daraus die 6-Byte-UID (MD5 wie ELRS, dieselbe wie für den WM-Master) und sendet Paketkopf Version 2; es spricht dann nur mit Teilen mit derselben Phrase. Ohne Phrase bleibt alles wie bisher. Alle Teile eines Fahrzeugs gleich einstellen, auch den CRSF-Link (ab v0.6.0). Im Lua heißt die Kennung dann „Kennung (Phrase gilt)“. Host-Test `test_hdr_v2`.
- **WM-Master: auch Protokoll v6 (RC_Common 1.11.1):** Wilhelm Meier hat seinen ESP-NOW-Master am 25.12.2026 auf Protokoll v6 umgestellt (nicht kompatibel mit v5). Das Modul versteht jetzt v5 und v6 und antwortet in der Version des Masters, alte HR8E-Builds (v5) laufen weiter. Bei v6 hat der Master 3 Plätze für Module (0xD0 bis 0xD2), Platz 4 ist für seine PC-Bridge reserviert; Suchen „nur Steuer-Slaves“ und Abfragen an diesen Platz ignoriert das Modul. Host-Test `test_v6`, noch nicht mit einem v6-Master auf Hardware getestet.

## v0.5.2 (RC_Common 1.11.0)
- **Neu: Teilnehmer am ESP-NOW-Master von Wilhelm Meier (RC_Common 1.11.0, gleicher Stand wie RC-Multiswitch v5.19):** Eingang 3 „Funk (WM-Master)“ (WebUI Reiter Funk; Lua: Funk, Eingang). Port A bleibt frei, die Ausgänge gehen bei „ELRS-Link weg“ in den Failsafe. Ein ELRS-Empfänger mit Wilhelms ELRS-Fork (`-DWMESPNOW`, Protokoll v5) ist selbst der Master und schickt Kanäle, Lua und Schaltbefehle per ESP-NOW direkt an das Modul, ohne Kabel und ohne CRSF-Link. Bis zu 4 Module je Master.
  - Im WebUI die **ELRS-Bindephrase** wie beim Empfänger eintragen. Das Modul rechnet daraus die Bindungs-UID (MD5 wie ELRS) und speichert nur die UID.
  - Den WLAN-Kanal des Masters sucht das Modul selbst (Kanal 1 bis 13, Vorgabe beim Master Kanal 1). Solange jemand am WLAN des Moduls hängt, wird nicht gesucht.
  - Meldet der Master „ELRS-Link weg“ oder kommt 100 ms nichts, gibt das Modul keine Kanäle mehr aus (Failsafe). Funk sendet mit 6 Mbit/s wie Wilhelms Master.
  - Reiter Funk zeigt Master, Platz (Alias 0xD0 bis 0xD3), RSSI, ELRS-Link und UID. Lua „Verbindung“: „suche Master, K…“ bzw. „Platz 1 K1 ok“.
- Verlust beim WM-Master aus den Folgenummern der Abfragen gezählt (vorher 100 minus Abfragen pro Sekunde; Wilhelms Master fragt aber etwas seltener als 100-mal ab, die Anzeige war zu hoch). Hardware-Test: bei 20 cm Abstand stabil und ohne Verzögerung, bei 1,5 m nur −81 dBm (WLAN-Antenne des Empfängers).
- Unser eigener Funk (Zentrale/Teilnehmer) bleibt unverändert. **Pilot, noch nicht auf Hardware getestet.**

## v0.5.1 (RC_Common 1.10.2)
- **WLAN bleibt am Windows-Laptop verbunden (RC_Common 1.10.2):** Das Modul meldet sich beim Verbinden nicht mehr als Router (DHCP ohne Gateway und DNS). Vorher trug Windows 10/11 das Modul als Weg ins Internet ein und trennte nach einigen Minuten, erst Neuverbinden half.
- **Kein langer Hänger mehr, wenn ein Gerät aus dem WLAN fällt:** Die Hauptseite wird mit 3 s Zeitlimit gesendet (vorher bis zu 17 s Stillstand, `errno 11` im Log).
- Gleicher Fix wie Sound-Basis v7.46, dort auf Hardware getestet. In diesem Modul noch nicht auf Hardware getestet.

## v0.5.0 (RC_Common 1.10.1)
- **Neu: 8 Ausgänge, wahlweise.** Einstellung „Ausgänge“ Aus/An in Lua (Ordner „Ausgaenge“) und WebUI (Reiter „Ausgänge“), ab Werk **aus**: dann arbeitet der Router genau wie vorher.
  - Ausgang 1–8 = GPIO 2, 3, 4, 9, 10, 11, 12, 13 (freie Pins der S3-Zero-Leisten).
  - Je Ausgang: Modus Aus / Schalter / Blinken / Dimmer / Servo (50 Hz), Schalter/Blinken/Dimmer nur über das WM-Widget (WM-Schalter 1–8 an die Moduladresse des Routers, Dimmer über MWprop), Servo über RC-Kanal 1–16, Umkehr, Servo min/max, Helligkeit, Blinkzeit, Failsafe Halten / Aus / Wert.
  - Failsafe nach 1 s ohne Kanal-Frame (als Funk-Teilnehmer auch bei „ELRS-Link weg“). Vor dem ersten Signal bleiben alle Ausgänge aus bzw. ohne Servopuls.
  - Lua: 13 neue Felder (49–61) mit Auswahl „Ausgang Nr“ wie beim Multiswitch, die Felder erscheinen erst bei „Ausgänge: An“. Die Routing-Leistung ändert sich nicht, die Pulse macht die LEDC-Hardware.
  - Pins liefern nur 3,3 V: Lasten über Treiber, Servos direkt vom Empfänger/BEC versorgen (README „Ausgänge“).
- Noch nicht auf Hardware getestet.

## v0.4.9 (RC_Common 1.10.1)
- **Aufgeräumt (RC_Common 1.10.1), keine neue Funktion:** In der CRSF-Bibliothek rund 300 Zeilen ungenutzter Code und auskommentierte Debug-Ausgaben entfernt. Die S.Port-Datei heißt jetzt `sport_bus` statt `sport_lipo`, weil sie seit 1.9.0 den ganzen Bus abfragt.
- Hilfetext zu „LiPo Sensor 1/2“ und „LiPo Quelle“: die zwei Felder legen nur Pack 1 und Pack 2 fest, weitere FLVSS findet der Router selbst (Pack 3 bis 6).
- Noch nicht auf Hardware getestet.

## v0.4.8 (RC_Common 1.10.0)
- **Funk schneller und robuster (RC_Common 1.10.0, Ideen aus Wilhelm Meiers ESP-NOW-Protokoll v5):**
  - **Bündel:** Mehrere CRSF-Frames (Kanäle, Telemetrie, Lua) fahren in einem Funkpaket. Ein Kanal-Frame schickt sofort, sonst nach spätestens 3 ms. Ältere Gegenstellen (vor RC_Common 1.10.0 bzw. CRSF-Link vor v0.5.0) bekommen weiter ein Paket je Frame, alles bleibt kompatibel.
  - **ELRS-Link-Status:** Als Zentrale wertet das Modul die Link-Statistik des Empfängers aus und schickt mit, ob der ELRS-Link steht. Als Teilnehmer gibt es bei „ELRS-Link weg“ keine Kanäle mehr aus und geht sofort in seinen Failsafe. Ohne Link-Statistik (kein ELRS) bleibt alles wie bisher.
  - **Selbstheilung:** 200 ms ohne Sende-Quittung oder 50 Sendefehler hintereinander = ESP-NOW-Neustart.
  - `/api/funk` zeigt `elrs` (0 unbekannt, 1 steht, 2 weg), `restarts`, Bündel raus/rein und je Gegenstelle `bundle`.
- Ohne Funk-Rolle ändert sich nichts. Noch nicht auf Hardware getestet.

## v0.4.7 (RC_Common 1.9.3)
- **S.Port wie bei FrSky (aus der Sound-Basis v7.40–v7.43):** Der Router pollt jede ID, die am S.Port-Bus antwortet, nicht mehr nur die zwei LiPo-IDs. Mehrere Sensoren an einer Leitung funktionieren wie an einem FrSky-Empfänger.
- **Bis zu 6 LiPo-Sensoren:** „LiPo Sensor 1/2“ bleiben Pack 1/2, jeder weitere FLVSS mit eigener ID bekommt einen eigenen Pack mit eigener Zellen-Quelle (Basis + Pack-Nummer).
- **Weitere Sensoren:** S.Port-GPS (Position, Höhe, Geschwindigkeit, Kurs, Satelliten; Vorrang vor einem NMEA-GPS), Vario, FAS (Spannung, Strom, Tank), Drehzahl, Temperatur T1/T2 (Quelle 10), Fahrtmesser. Telemetrie reihum, höchstens 2 Frames je 100 ms.
- **Fix Lua-Menü (CRSF_ESP32 1.2.3):** Ordner werden in Chunks gesendet. Ein großer Ordner passte nicht ins 64-Byte-Paket und führte in der Sound-Basis zur Neustart-Schleife beim Laden des Lua.
- Weboberfläche: Sensoren mit ID je LiPo-Pack, weitere S.Port-Werte und Bus-Scan.
- In der Sound-Basis auf Hardware getestet (2 FLVSS + GPS-Koordinator an einer Leitung). Im Router noch nicht auf Hardware getestet.

## v0.4.6 (RC_Common 1.8.1)
- **Fix Lua-Menü (RC_Common 1.8.1):** Die Auswahlfelder „LiPo Sensor 1/2“ (28 Physical IDs) ergeben eine 320 Byte lange Antwort, der Puffer in CRSF_ESP32 hatte nur 256 Byte. Bei jedem Laden des Lua-Menüs schrieb die Firmware über das Pufferende und zerstörte Speicher, auch wenn die Felder ausgeblendet waren (seit RC_Common 1.6.0). Folgen z. B. beim CRSF-Router: „WLAN jetzt“ zeigte „ID 2 (A1)“ statt Ein/Aus, WLAN ging nicht an. Puffer jetzt 512 Byte mit Längenprüfung, INFO-Felder auf 64 Byte begrenzt, Host-Test mit den echten LiPo-Optionen.
- Auf Hardware getestet (13.12.2026).

## v0.4.5 (RC_Common 1.8.0)
- **Neu: Port-Rolle „Leck“ (Leckagesensor)** an Port B (RX 5 / TX 6) oder Port C (RX 7 / TX 8), gleich in allen Modulen (RC_Common `leak_sensor`). Fühler (z. B. Seeed Grove Water Sensor) mit dem Signal an RX und GND an GND, wahlweise Fühler-VCC an TX („TX als VCC“, empfindlicher) oder frei („Ohne VCC“, interner Pull-up). „Alarm nach“ 1–30 s, Schwelle 1,0–3,0 V oder Digital (RX 5 und RX 7 sind ADC-Pins), Telemetrie-ID (Werkseinstellung 5, der Router selbst nutzt 0 für seine Temperatur) und ein 10-s-Test-Alarm. Telemetrie als CRSF-Temperatur: 100 = Alarm, 0 = trocken.
- Lua: Ordner „Ports“, Felder 43–48, nur sichtbar, wenn ein Port die Rolle Leck hat. WebUI Reiter „Ports“: Zeilen mit Live-Status, wirken sofort; Status auch im Reiter „Telemetrie“. NVS `lkmode`, `lksec`, `lktid`, `lkthr`, auch im Export/Import. Rollenwechsel wirkt nach Neustart.
- **OTA-Update wie beim Multiswitch-Sound:** Während des Hochladens sperrt ein Fenster die Seite, danach „Update erfolgreich“ und Neuladen nach 15 s. Merged-.bin oder zu große Dateien werden vorher abgelehnt.
- Auf Hardware getestet (13.12.2026).

## v0.4.4 (RC_Common 1.7.0)
- **Neu: Werkseinstellung mit Rückhol-Kopie** (gleich in allen Modulen, RC_Common `factory_reset`). Bisher gab es beim Router keinen Reset. Löscht den NVS-Bereich `router` komplett und startet neu; Flash-Backups bleiben. Vorher legt der Router eine Rückhol-Kopie an, „Letzten Reset rückgängig“ / Lua „Reset rueckgaengig“ spielt sie zurück.
- Auslöser: WebUI Reiter „WLAN & System“, Karte „Werkseinstellung“; Lua-Ordner „Werkseinstellung“ (Felder 39–42, „Sicher?“ und innerhalb von 10 s „JA, jetzt“); BOOT-Taste im Betrieb 10–15 s halten und loslassen (LED blinkt rot, ab 10 s Dauer-Rot, über 15 s = Abbruch).
- BOOT-Taste im Betrieb: WLAN jetzt mit 2–5 s halten und **loslassen** (vorher nach 2 s ohne Loslassen).
- Noch nicht auf Hardware getestet.

## v0.4.3 (RC_Common 1.6.0)
- LiPo-Sensoren (FrSky FLVSS/MLVSS an Port B/C mit Rolle S.Port) einstellbar: „LiPo Sensor 1“ und „LiPo Sensor 2“ wählen die Physical ID (ID 1–28, Werkseinstellung ID 2 = A1 und ID 3 = 22), „LiPo Quelle“ die Nummer der Zellspannungen im Sender (1+2 bis 15+16, Werkseinstellung 1+2). Haben mehrere Module LiPo-Sensoren, bekommt jedes eine eigene Quelle, sonst überschreiben sich die Werte im Sender. Vorher waren die IDs fest A1/22 (nur per API änderbar) und die Quelle fest 1+2.
- Lua: Ordner „Ports“, Felder 36–38, nur sichtbar, wenn ein Port S.Port ist. WebUI: Reiter „Ports“. Wirkt sofort. NVS `spsrc` neu (`spid0 spid1` wie bisher), auch im Export/Import. Hinweis: Quelle 8 nutzt der Router selbst für „Empfängerspannung als Zellen-Wert“.
- Noch nicht auf Hardware getestet.

## v0.4.2 (RC_Common 1.5.2)
- RC_Common 1.5.2 (CRSF_ESP32 1.2.1): CRSF-Kommandos unabhängig von der Zieladresse. Für den Router ohne Wirkung (er wertet keine WM-Befehle aus), nur damit alle Kopien gleich bleiben.

## v0.4.1 (RC_Common 1.5.1)
- RC_Common 1.5.1: `/api/funk` liefert zusätzlich Gesamtzähler (`total`) für die Fehlersuche am Funk-Rückweg. Sonst keine Änderung.

## v0.4.0 (RC_Common 1.5.0)
- Der Prüfstand Funk-Brücke ist jetzt ein eigenes Projekt: Repo ESP32_ESP-NOW_CRSF-Link (`pruefstand/` und dessen CI hier entfernt).
- Neu: **Funk** (ESP-NOW, aus der Funk-Brücke v0.1.9). Einstellung „Eingang“: Kabel (wie bisher), „Kabel + Funk (Zentrale)“ = CRSF vom Empfänger geht zusätzlich per Funk an Teilnehmer (Router-Port D), „Funk (Teilnehmer)“ = CRSF kommt nur aus dem Funk, Port A bleibt frei, Port B/C verteilen weiter. Passt zum Multiswitch ab v5.01 und zur Funk-Brücke.
- Einstellungen Fahrzeug-Kennung, Funkkanal, Sendeleistung, Kanal-Rate (Zentrale), Rückkanal (Teilnehmer): WebUI-Reiter „Funk“ oder Lua-Ordner „Funk“ (Felder 28–35). Gelten nach Neustart. NVS `input fkid fkch fkpwr fkrate fkback`.
- WebUI-Reiter „Funk“: Ampel, Zähler, Gegenstellen mit Rolle, Adresse, Verlust, RSSI. Übersicht zeigt den Eingang.
- Gelber Doppelblitz auch bei einer zweiten Funk-Zentrale, Adresskonflikt „im Funk“. Mit Funk läuft das WLAN auf dem Funkkanal. Noch nicht auf Hardware getestet.

## v0.3.8 (RC_Common 1.4.0)
- Status-LED einheitlich mit allen Modulen: kein Signal = rot Aufblitzen (vorher rot schnell), rot schnell = Frames, aber Failsafe / kein RC-Link, WLAN an = violett auch beim Aufblitzen. Farben und Muster aus RC_Common.

## v0.3.7 (RC_Common 1.3.0)
- Lua übersichtlicher: Ordner „Ports“ zeigt die Rollen, Baudrate bei Port „Aus“ und „Spannung Korrektur“ bei „Spannung senden: Aus“ ausgeblendet (Feld-IDs bleiben).

## v0.3.6
- Adresskonflikt deutlicher: LED blau Doppelblitz (gelb nur noch bei doppelter Port-Rolle), Lua, WebUI und USB zeigen Port B oder C. CRSF_ESP32 1.1.1.

## v0.3.5
- Port A auf RX44/TX43 (Serial0), Port C auf Serial2 (7/8). GPIO14/15 liegen beim S3-Zero nicht auf der Stiftleiste. Auf Hardware geprüft (04.11.2026).

## v0.3.4
- Pins: Port A RX14/TX15, Port B RX5/TX6, Port C RX7/TX8 (der Fehler bei v0.3.1 war ein Wackler in der Verkabelung).
- RC_Common 1.2.1: lange Lua-Felder (Port-Baudraten) kommen Chunk für Chunk, vorher fehlte der Ordner „Ports“.

## v0.3.3
- Pins wieder wie v0.3.0 (A 5/6, B 7/8, C 44/43).
- Fehlersuche Eingang: Bytes, Frames und CRC-Fehler von Port A auf USB (alle 2 s) und in der WebUI.
- BOOT jederzeit 2 s halten = WLAN an/aus. Ohne Signal und mit WLAN blinkt die LED violett.

## v0.3.2
- LED-Farben korrigiert (S3-Zero: Rot/Grün vertauscht), Lua „LED Reihenfolge“.

## v0.3.1
- Neue Pins: Port A RX14/TX15, Port B RX5/TX6, Port C RX7/TX8.

## v0.3.0
- Erste Firmware auf RC_Common 1.2.0: Router, Port-Rollen, Lua, WebUI, farbige Status-LED, Spannung und Temperatur als Telemetrie.

## v0.2.0
- Gerüst mit eigenem CRSF-Code (PlatformIO), ungetestet. Lag bis 18.12.2026 in `firmware/v0.2.0-geruest/`, seitdem nur noch in der Git-Historie.
