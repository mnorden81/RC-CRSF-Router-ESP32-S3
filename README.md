# RC-CRSF-Router-ESP32-S3

CRSF-Verteiler für ELRS-Empfänger auf einem **ESP32-S3-Zero**. Der Router hängt an einem freien CRSF-Port des Empfängers und verteilt CRSF auf zwei weitere Ports (Port B und Port C). So lassen sich mehrere Module an einem Empfänger betreiben und verketten: RC-Multiswitch C3/S3, Multiswitch Basis (Ziege-One), Soundmodule, G030-Multiswitch und weitere Router.

> **Stand:** Firmware v0.4.9 als fertiger Arduino-Sketch auf Basis von **RC_Common 1.10.1** (`firmware/RC_CRSF_Router/`). Gebaut über GitHub Actions; Port A und Telemetrie am 04.11.2026 auf Hardware getestet. Funk-Eingang (ab v0.4.0), LiPo-Einstellungen (v0.4.3) und Werkseinstellung (v0.4.4) sind noch nicht auf Hardware getestet. Fertige Firmware: [PiperPilot Web-Flasher](https://mnorden81.github.io/PiperPilot-Web-Flasher/), Modul „CRSF-Router S3“; jede neue Version oben in der CHANGELOG.md wird beim Merge automatisch als Release freigegeben. Alle Versionen: [CHANGELOG.md](CHANGELOG.md).

![Testaufbau: TX16S zeigt CRSF-Router@15 und zwei Sound-Minis hinter dem Router](docs/bilder/testaufbau.jpg)

*Testaufbau 05.11.2026: ELRS-Empfänger, S3-Router und zwei Sound-Minis. Der Sender (TX16S) zeigt unter „Other Devices“ den Router „CRSF-Router@15“ und die Module „Sound-Mini@0“ und „Sound-Mini@1“ hinter ihm.*

## Projektvideo

[![Projektvideo: CRSF-Ökosystem für RC-Modelle (zum Abspielen anklicken)](docs/video/projektvideo-vorschau.jpg)](docs/video/CRSF-Oekosystem_Projektvorstellung.mp4)

Rund zwei Minuten Überblick über das ganze CRSF-Ökosystem: CRSF-Router, Multiswitch, Soundmodule, der ESP-NOW-CRSF-Link mit Funk in den Modulen und die Prüfstände für WebUI und Lua-Menü. Bild anklicken, dann startet das Video auf GitHub. Das Video liegt hier im Repo unter [`docs/video/`](docs/video/).

## Firmware-Videos

[![Firmware-Video Teil 4: CRSF-Router (zum Abspielen anklicken)](docs/video/firmware/vorschau-teil4.jpg)](docs/video/firmware/PiperPilot_Firmware_Teil4_CRSF-Router.mp4)

Teil 4 der Reihe „PiperPilot Firmware im Überblick“: Weboberfläche und Lua-Menü dieses Routers und des CRSF-Router8, mit Sprecher (ca. 2 Minuten). Alle sechs Teile (Multiswitch, Soundmodule, Multiswitch-Sound, Router, CRSF-Link, Leckagesensor und Werkzeuge) liegen in [`docs/video/firmware/`](docs/video/firmware/).

## Testaufbau

[![Testaufbau: ELRS-Empfänger mit CRSF-Link, dazu vier Module drahtlos per ESP-NOW, alle im ELRS-Lua des Senders sichtbar](https://github.com/mnorden81/ESP32_ESP-NOW_CRSF-Link/raw/main/docs/testaufbau-funk.jpg)](https://github.com/mnorden81/ESP32_ESP-NOW_CRSF-Link#testaufbau)

Das ganze System auf dem Tisch: Am ELRS-Empfänger hängt ein [ESP32_ESP-NOW_CRSF-Link](https://github.com/mnorden81/ESP32_ESP-NOW_CRSF-Link) per Kabel. Zwei Multiswitch, ein Sound Mini und ein Multiswitch-Sound S3 empfangen per ESP-NOW-Funk, und alle fünf Geräte erscheinen im ELRS-Lua des Senders. Getestet am 01.12.2026.

## Funk mit Wilhelm Meiers ESP-NOW-Master (ab v0.5.2, Pilot)

Statt eines eigenen CRSF-Links kann das Modul direkt am **ESP-NOW-Master im ELRS-Empfänger** von Wilhelm Meier (wimalopaan) hängen. Der Empfänger läuft dann mit Wilhelms ELRS-Fork ([github.com/wimalopaan/ExpressLRS](https://github.com/wimalopaan/ExpressLRS), Zweig `wmextensions`, Build-Schalter `-DWMESPNOW`, Protokoll v5 oder v6) und schickt Kanäle, Lua-Menü und Schaltbefehle per ESP-NOW an bis zu 4 Module (v6: 3). Ab v0.5.3 versteht das Modul auch Protokoll v6 (Wilhelms Stand ab 25.12.2026) und antwortet in der Version des Masters; ein v6-Master hat 3 Plätze für Empfänger-Slaves (0xD0 bis 0xD2), der vierte ist für Wilhelms PC-Bridge reserviert. Kein Kabel zum Empfänger, kein zusätzlicher Link.

```
Sender (ELRS 4) ~~ ELRS ~~> Empfänger mit WM-Master ~~ ESP-NOW ~~> dieses Modul (Platz 1-4)
```

So einstellen:
1. Eingang „Funk (WM-Master, ESP-NOW v5/v6)“ wählen (WebUI Reiter Funk, oder Lua: Funk → Eingang). Port A bleibt frei, die Ausgänge gehen bei „ELRS-Link weg“ in den Failsafe.
2. Im WebUI die **ELRS-Bindephrase** eintragen, dieselbe wie bei Sender und Empfänger, und „Übernehmen“ drücken. Das Modul rechnet daraus die Bindungs-UID (wie ELRS) und speichert nur die UID.
3. Neu starten. Den WLAN-Kanal des Masters sucht das Modul selbst (Vorgabe beim Master: Kanal 1). Solange ein Handy oder PC am WLAN des Moduls hängt, wird nicht gesucht.

Der Reiter „Funk“ zeigt Platz (Alias 0xD0 bis 0xD3), Abfragen pro Sekunde, Verlust, RSSI und ob der Master einen ELRS-Link hat. Im Lua steht unter Funk → Verbindung zum Beispiel „Platz 1 K1 ok“. Meldet der Master „ELRS-Link weg“ oder kommt 100 ms nichts, geht das Modul in seinen Failsafe.

Hinweise aus dem Test am 24.12.2026 (HelloRadio HR8E als Master, Multiswitch S3): bei 20 cm Abstand stabil und ohne Verzögerung (RSSI −49 dBm, längste Lücke 24 ms). Bei 1,5 m nur −81 dBm, weil die WLAN-Antenne kleiner Empfänger schwach ist: Modul nah an den Empfänger legen oder die ESP-NOW-Leistung im ELRS-Lua erhöhen. Für das Menü „ESP-NOW“ im ELRS-Lua das `elrs.lua` aus Wilhelms Fork verwenden.

Auch der eigene Funk (Zentrale/Teilnehmer mit CRSF-Link) kann ab v0.5.3 statt der Fahrzeug-Kennung eine **Bindephrase** nutzen, zum Beispiel dieselbe wie bei ELRS. Dann bei allen Teilen dieselbe Phrase eintragen; „Löschen“ schaltet zurück auf die Kennung.

## Funktionen (v0.5.0)

- Weiterleitung Empfänger → Port B/C und zurück, Ketten über mehrere Stufen (RC_Common-Router). Nach unten geht alles außer Anfragen an die eigene Adresse, nach oben alles, zwischen B und C nie.
- Jeder Port wählbar: Aus / CRSF / S.Port / GPS / Raw / Leck (Leckagesensor ab v0.4.5, siehe [RC-Leckagesensor](https://github.com/mnorden81/RC-Leckagesensor); ab v0.5.4 an Port B und C je ein Fühler mit eigener Telemetrie-ID) (Lua und WebUI), gilt nach Neustart
- Eigene WM-Moduladresse 0–15 (Vorgabe 15 = 0xCF), mehrere Router im Modell möglich, Warnung bei doppelter Adresse
- Funk (ab v0.4.0, ESP-NOW): Eingang „Kabel + Funk (Zentrale)“ funkt CRSF vom Empfänger an Teilnehmer weiter, Eingang „Funk (Teilnehmer)“ holt CRSF aus dem Funk statt von Port A. Gleiche Technik wie Multiswitch v5.01 und Funk-Brücke, Kennung und Funkkanal überall gleich einstellen
- Status-LED in Farben (siehe unten)
- Telemetrie: Empfängerspannung (als RxBt oder Zellen-Wert), Temperatur des ESP32, FLVSS über S.Port, GPS
- Lua-Menü am Sender: Ports, Adresse, Telemetrie, Zähler, WLAN, Neustart, Funk
- WebUI: Status, Ports, Telemetrie, Funk, WLAN, Backups im Modul, Export/Import, Firmware-Update (OTA)
- LiPo-Sensoren (S.Port): Physical ID und Zellen-Quelle in Lua und WebUI einstellbar (ab v0.4.3)
- Werkseinstellung über WebUI, Lua oder BOOT-Taste 10–15 s, mit Rückhol-Kopie (ab v0.4.4, siehe [Werkseinstellung](#werkseinstellung-ab-v044))
- Wahlweise 8 Ausgänge an den freien Pins (ab v0.5.0, siehe [Ausgänge](#ausgänge-ab-v050)): Schalter, Blinken, Dimmer oder Servo, Werkseinstellung aus

Geplant für später: Geräteliste und Telemetrie-Übersicht über den ganzen Baum (beim RP2350-Router schon vorhanden), Telemetrie-Bremse, Parameter-Browser in der WebUI.

## Status-LED

Gleiches Schema in allen Modulen (seit v0.3.8 / RC_Common 1.4.0):

| LED | Bedeutung |
|---|---|
| grün langsam | RC-Signal in Ordnung |
| rot schnell | Frames kommen, aber Failsafe / kein RC-Link |
| rot Aufblitzen (kurz alle 1 s) | kein Signal an Port A |
| blau Doppelblitz | Adresskonflikt: ein Gerät an Port B oder C hat dieselbe Adresse (Lua „Status“ → „Adresskonflikt“ zeigt den Port). Adresse ändern, dann Neustart. |
| gelb Doppelblitz | doppelte Port-Rolle |
| violett statt grün/rot | WLAN ist an (Muster bleibt: langsam = OK, schnell = Failsafe, Aufblitzen = kein Signal) |
| blau blinkend (3 s nach dem Start) | jetzt BOOT drücken = WLAN an |
| BOOT gehalten: blau / rot blinkend / rot | 2–5 s = WLAN beim Loslassen / weiter halten / 10–15 s = beim Loslassen Werkseinstellung |

Beim ESP32-S3-Zero sind Rot und Grün in der LED vertauscht. Die Vorgabe „LED Reihenfolge: RGB (S3-Zero)“ im Lua-Menü gleicht das aus; bei einem Board mit Standard-WS2812 dort „GRB“ wählen.

## WLAN

Access Point **CRSF-Router**, Passwort `123456789`, Seite http://192.168.1.1. Einschalten über BOOT-Taste (3 s nach dem Start drücken oder im Betrieb jederzeit 2–5 s halten und loslassen, das schaltet auch wieder aus), Lua „WLAN jetzt“, automatisch nach 60 s ohne RC-Signal (Vorgabe aus) oder „WLAN dauerhaft an“ (Vorgabe an, seit v0.5.8).

### Werkseinstellung (ab v0.4.4)

Setzt alle Einstellungen zurück (Eingang, Adresse, Ports und Rollen, Spannung, Temperatur, LiPo-Sensoren, WLAN, Gerätename, Funk-Kopplung, LED-Reihenfolge) und startet neu. Die Flash-Backups bleiben. Danach WLAN wieder **CRSF-Router**, Passwort `123456789`, http://192.168.1.1.

- **Weboberfläche:** Reiter „WLAN & System“ → „Werkseinstellung“ → „Zurücksetzen …“, dann „Ja, zurücksetzen“.
- **Lua-Menü:** Ordner „Werkseinstellung“ → „Zuruecksetzen“ erst auf „Sicher?“, dann innerhalb von 10 s auf „JA, jetzt“.
- **BOOT-Taste im Betrieb:** 10–15 s halten (LED blinkt rot, ab 10 s Dauer-Rot) und loslassen. Länger als 15 s = abgebrochen.

Vorher legt der Router eine **Rückhol-Kopie** an. „Letzten Reset rückgängig“ (Web) bzw. „Reset rueckgaengig“ (Lua) holt die alten Einstellungen zurück.

## Firmware flashen

Es gibt vier Wege. Ein neues Modul wird einmal per USB geflasht (am einfachsten mit Weg 1), danach geht jedes Update bequem per WLAN (Weg 3).

| Weg | Braucht | Einstellungen im Modul |
|---|---|---|
| 1. PiperPilot Web-Flasher | nur Chrome oder Edge | bleiben erhalten (beim Installieren „nicht löschen“ wählen) |
| 2. Arduino IDE | Arduino IDE 2.x | bleiben erhalten |
| 3. Update per WLAN | Handy oder PC mit WLAN | bleiben erhalten |
| 4. Datei aus GitHub Actions + esptool-js | Chrome oder Edge, GitHub-Konto | werden **gelöscht** |

### Weg 1: PiperPilot Web-Flasher (am einfachsten)

1. Modul mit einem USB-**Datenkabel** an den PC stecken (kein reines Ladekabel).
2. In **Chrome** oder **Edge** den [PiperPilot Web-Flasher](https://mnorden81.github.io/PiperPilot-Web-Flasher/) öffnen (Firefox geht nicht).
3. Bei **CRSF-Router S3** das Board **ESP32-S3-Zero** wählen, **Installieren** klicken und den COM-Port des Moduls wählen.
4. Fragt der Flasher, ob das Modul gelöscht werden soll („Erase device“), **nicht löschen** wählen: Einstellungen bleiben erhalten. Löschen setzt alles auf Werkseinstellung (bei einem neuen Modul egal).
5. Warten, bis die Installation fertig gemeldet wird. Fertig.

Der Web-Flasher bietet immer das [neueste freigegebene Release](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/releases/latest) an. Der Knopf **Vorschau** daneben zeigt Weboberfläche und Lua-Menü dieser Version im Browser. Findet der Flasher das Modul nicht: Modul mit der BOOT-Taste in den Flash-Modus bringen (siehe Weg 2, „Wenn das Hochladen nicht klappt“).

### Weg 2: Arduino IDE

**Einmalig einrichten**

1. Arduino IDE 2.x installieren (https://www.arduino.cc/en/software).
2. **Datei → Einstellungen → Zusätzliche Boardverwalter-URLs**: `https://espressif.github.io/arduino-esp32/package_esp32_index.json` eintragen.
3. **Werkzeuge → Board → Boardverwalter**: „esp32“ suchen, **esp32 von Espressif Systems** in Version **3.0.7** installieren.
4. **Werkzeuge → Bibliotheken verwalten**: **TinyGPSPlus 1.0.3** suchen und in genau dieser Version installieren.
   Alles andere (z. B. `src/RC_Common/`) liegt schon im Sketch-Ordner.

**Flashen**

1. Repo herunterladen: oben auf GitHub **Code → Download ZIP**, entpacken (oder den vorhandenen Ordner nehmen).
2. In der Arduino IDE **Datei → Öffnen** und `firmware/RC_CRSF_Router/RC_CRSF_Router.ino` wählen.
3. Unter **Werkzeuge** einstellen:

   | Einstellung | Wert |
   |---|---|
   | Board | **ESP32S3 Dev Module** |
   | USB CDC On Boot | **Enabled** |
   | USB Mode | Hardware CDC and JTAG |
   | Flash Size | **4MB (32Mb)** |
   | Partition Scheme | **Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)** |
   | PSRAM | Disabled |
   | Erase All Flash Before Sketch Upload | **Disabled** (sonst sind die Einstellungen weg) |

4. ESP32-S3-Zero mit einem USB-C-**Datenkabel** an den PC stecken (kein reines Ladekabel). Ein Treiber ist unter Windows 10/11 nicht nötig. Dann unter **Werkzeuge → Port** den neuen COM-Port wählen.
5. Auf den Pfeil **Hochladen** klicken. Am Ende steht „Hard resetting via RTS pin…“.
6. Das Modul startet von selbst neu. Wenn nicht: USB-Kabel kurz abziehen und wieder einstecken.

**Wenn das Hochladen nicht klappt** („Failed to connect“ oder „No serial data received“): USB abziehen, die Taste **BOOT** gedrückt halten, USB wieder einstecken, BOOT loslassen. Das Modul ist jetzt im Flash-Modus. Unter **Werkzeuge → Port** ggf. den neuen COM-Port wählen und noch einmal **Hochladen**. Danach das USB-Kabel einmal abziehen und wieder einstecken.

### Weg 3: Update per WLAN (OTA)

1. Die Datei `RC_CRSF_Router.ino.bin` besorgen: aus dem [neuesten Release](https://github.com/mnorden81/RC-CRSF-Router-ESP32-S3/releases/latest) (Datei `esp32s3-app.bin`), aus Weg 4 (Schritte 1–4) oder in der Arduino IDE mit **Sketch → Kompilierte Binärdatei exportieren** (liegt dann im Sketch-Ordner unter `build/`). Nicht die `.merged.bin` nehmen.
2. WLAN des Routers einschalten: BOOT-Taste im Betrieb 2–5 s halten und loslassen (oder Lua „WLAN jetzt“, siehe [WLAN](#wlan)). Name **CRSF-Router**, Passwort `123456789`.
3. Mit Handy oder PC in dieses WLAN gehen und im Browser http://192.168.1.1 öffnen.
4. Karte **Firmware-Update**: die `.bin`-Datei auswählen und hochladen. Das Modul startet danach neu, die Einstellungen bleiben erhalten.

Schlägt das Update fehl, läuft die alte Firmware einfach weiter. Das Modul beim Update am besten über den Empfänger/BEC versorgen, nicht nur über einen schwachen USB-Anschluss.

### Weg 4: Datei aus GitHub Actions (nur falls der Web-Flasher nicht geht)

GitHub baut die Firmware bei jeder Änderung automatisch (Workflow „Firmware bauen“).

1. Auf GitHub angemeldet sein (sonst gibt es keinen Download-Knopf).
2. In diesem Repo oben auf **Actions** klicken, links den Workflow **Firmware bauen** wählen.
3. Den obersten Lauf mit grünem Haken öffnen (Branch `main`).
4. Ganz unten unter **Artifacts** **crsf-router-s3-firmware** herunterladen und die ZIP-Datei entpacken. Darin liegen u. a. `RC_CRSF_Router.ino.merged.bin` (Komplett-Image für USB) und `RC_CRSF_Router.ino.bin` (nur für Weg 3).
   Steht dort nichts (Artefakte werden nach 90 Tagen gelöscht): rechts oben **Run workflow** → **Run workflow** klicken, nach ca. 3 Minuten ist ein neuer Lauf fertig.
5. ESP32-S3-Zero mit einem USB-C-**Datenkabel** an den PC stecken (kein reines Ladekabel). Ein Treiber ist unter Windows 10/11 nicht nötig.
6. In **Chrome** oder **Edge** die Seite https://espressif.github.io/esptool-js/ öffnen (Espressif-Web-Flasher, Firefox geht nicht).
7. **Connect** klicken und den COM-Port des Moduls wählen. Klappt das nicht: Baudrate oben auf `115200` stellen und das Modul mit der BOOT-Taste in den Flash-Modus bringen (siehe Weg 2, „Wenn das Hochladen nicht klappt“).
8. Unter **Flash Address** `0x0` eintragen, mit **Datei auswählen** die `.merged.bin` wählen, dann **Program** klicken.
9. Wenn unten „Leaving…“ steht, das USB-Kabel kurz abziehen und wieder einstecken. Fertig.

> **Achtung:** Das Komplett-Image überschreibt den ganzen Flash (4 MB). Alle Einstellungen und Backups im Modul sind danach weg. Vorher in der Weboberfläche die Einstellungen als Datei sichern (Karte **Einstellungen sichern** → „Export als Datei“) und hinterher dort wieder importieren. Wer die Einstellungen behalten will, nimmt Weg 1, 2 oder 3.

## Pins (S3-Zero)

| Funktion | Pins |
|---|---|
| Port A: Eingang vom Empfänger (CRSF) | RX 44, TX 43 (Pins „RX“/„TX“ rechts oben) |
| Port B | RX 5, TX 6 |
| Port C | RX 7, TX 8 |
| Status-LED | GPIO21 |
| Empfängerspannung | GPIO1 über Teiler 33 kΩ / 10 kΩ |
| Ausgang 1–8 (ab v0.5.0, wahlweise) | GPIO 2, 3, 4, 9, 10, 11, 12, 13 |

**Fehlersuche Eingang:** Im seriellen Monitor (USB, 115200) steht alle 2 s, wie viele Bytes, gültige Frames und CRC-Fehler an Port A ankommen; dasselbe zeigt die WebUI unter Status. Bytes = 0 heißt: am RX-Pin kommt nichts an (Kabel/Pin). Bytes steigen, aber keine Frames: falsche Baudrate oder Störung.

Alle Ports vollduplex. Rolle (Aus/CRSF/S.Port/GPS/Raw/Leck) und Baudrate von Port B und C werden im Lua-Menü (Ordner „Ports“) oder in der WebUI eingestellt und gelten nach einem Neustart. S.Port wird extern mit einer Diode (1N4148, Ring zum Sensor) auf eine Leitung gebracht, dazu notwendig ein Widerstand 10 kΩ von der Signalleitung nach GND. Leckagesensor (Grove-Kabel): gelb (Signal) an RX, schwarz an GND, rot nur bei „TX als VCC“ an TX, sonst frei; +5V des Ports nie an den Fühler. Ab v0.5.4 geht an Port B und an Port C je ein Fühler; jeder hat eigene Einstellungen und eine eigene Telemetrie-ID (ab Werk Port B = 5, Port C = 6), am Sender erscheinen sie als zwei Temp-Sensoren. Mehrere Module mit Leckfühler brauchen ebenfalls verschiedene IDs; 0 (ESP-Temperatur) und 10 (S.Port-Temperatur) sind belegt.

**Leckagesensor rotes Modul S8050 (ab v0.5.6):** Versorgung „Modul S8050“ wählen, dann S an RX, + an TX, − an GND. Trocken misst das Modul 0 V, ab 0,1 V meldet es Leck; die Schwelle gilt dabei nicht (ab v0.5.7 ausgeblendet). Testaufbau mit zwei Modulen an Port B und Port C, auf Hardware getestet (27.12.2026):

![Testaufbau: zwei rote Wassersensor-Module (S8050) an Port B und Port C des Routers](docs/bilder/leck-s8050-testaufbau.jpg)

![Weboberfläche: Port B und C mit Rolle Leck und Versorgung Modul S8050, Port C meldet nass Leck-Alarm (635 mV), Port B trocken (0 mV). Aufnahme mit v0.5.6, dort noch mit Zeile „Schwelle“](docs/bilder/leck-s8050-webui.png)

**Anleitung S.Port-Kabel (LiPo-Sensor FLVSS):** Pinbild des S3-Zero, Kabel mit Diode und Widerstand, Einstellung im Lua-Menü: [Anleitung öffnen](https://raw.githack.com/mnorden81/RC-CRSF-Router-ESP32-S3/main/docs/sport-kabel.html) (Datei [`docs/sport-kabel.html`](docs/sport-kabel.html)). Empfohlen ist Port B: TX = GPIO6 an die Anode der 1N4148, RX = GPIO5 direkt an die Signalleitung, 10 kΩ von GPIO5 nach GND.

## Ausgänge (ab v0.5.0)

Wahlweise: Lua-Ordner „Ausgaenge“ bzw. WebUI-Reiter „Ausgänge“ → „Ausgänge“ auf **An**. Ab Werk aus, dann bleiben die Pins Eingänge und der Router arbeitet wie vorher.

| Ausgang | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| GPIO | 2 | 3 | 4 | 9 | 10 | 11 | 12 | 13 |

Je Ausgang einstellbar (im Lua-Menü über „Ausgang Nr“, wie beim Multiswitch):

- **Modus:** Aus, Schalter, Blinken, Dimmer oder Servo (50 Hz)
- **Schalter, Blinken, Dimmer** folgen nur dem WM-Widget: WM-Schalter 1–8, also die Multiswitch-Befehle des Widgets an die Moduladresse des Routers. Darüber wird ein- und ausgeschaltet, das Blinken an- und abgestellt und der Dimmer per MWprop gedimmt.
- **Servo** folgt einem RC-Kanal 1–16.
- **Umkehr**, **Servo min/max** (500–2500 µs, Vorgabe 1000/2000), **Helligkeit** (Schalter, Blinken, Maximum beim Dimmer), **Blinkzeit**
- **Failsafe** (nach 1 s ohne Kanal-Frame): Halten (läuft mit den letzten Werten weiter), Aus (Servo ohne Puls) oder fester Wert in %. Vor dem ersten Signal sind alle Ausgänge aus.

**Anschluss:** Die Pins liefern nur 3,3 V und wenige mA. Lampen, Relais und Motoren nur über einen Treiber (MOSFET, ULN2803/UDN2981). Servos (z. B. SG90, bis etwa 700 mA beim Anlaufen) bekommen Plus und Minus direkt vom Empfänger bzw. BEC, nicht vom S3-Zero; nur die Signalleitung geht an den Pin. Ein Elko 470 µF an der Servo-Versorgung fängt Spannungseinbrüche ab. GPIO 3 ist ein Strapping-Pin: beim Einschalten nichts anschließen, das ihn fest auf High oder Low zieht.

## Aufbau des Repos

| Ordner | Inhalt |
|---|---|
| `firmware/` | Firmware: Arduino-Sketch `RC_CRSF_Router/` (das erste Gerüst v0.2.0 liegt in der Git-Historie) |
| `hardware/` | Schaltplan und Platine (folgt) |
| `CHANGELOG.md` | alle Versionen mit Änderungen |
| `docs/` | Anleitung S.Port-Kabel (`sport-kabel.html`), erster Projektentwurf (`PROJEKT.md`, Archiv), Bilder |

## Verwandte Projekte

- **[ESP32_ESP-NOW_CRSF-Link](https://github.com/mnorden81/ESP32_ESP-NOW_CRSF-Link)** (eigenes Repo, bis v0.1.9 „Funk-Brücke“ unter `pruefstand/` hier): CRSF per ESP-NOW statt Kabel, passt zum Funk-Eingang ab v0.4.0.

- [RC-Multiswitch-ESP32-S3](https://github.com/mnorden81/RC-Multiswitch-ESP32-S3) / [-C3](https://github.com/mnorden81/RC-Multiswitch-ESP32-C3)
- [ESP32-Sound-Mini-S3](https://github.com/mnorden81/ESP32-Sound-Mini-S3)
- [ESP32-Multiswitch-Basis_Ziege-One](https://github.com/mnorden81/ESP32-Multiswitch-Basis_Ziege-One)
- [rcmultiswitchG030_eigen](https://github.com/mnorden81/rcmultiswitchG030_eigen)
- [RC-CRSF-Router-RP2350](https://github.com/mnorden81/RC-CRSF-Router-RP2350) („CRSF-Router 8“, bis zu 7 Ports, ohne WLAN)
- [RC-Multiswitch-Sound-ESP32-S3](https://github.com/mnorden81/RC-Multiswitch-Sound-ESP32-S3), [RC-Sound-SD-ESP32-S3](https://github.com/mnorden81/RC-Sound-SD-ESP32-S3), [ESP32-Sound-Basis_Ziege-One](https://github.com/mnorden81/ESP32-Sound-Basis_Ziege-One)
- [PiperPilot Web-Flasher](https://mnorden81.github.io/PiperPilot-Web-Flasher/): fertige Firmware für alle Module

## Prüfstand (WebUI und Lua im Browser)

In [`pruefstand/`](pruefstand/) liegt eine Seite, die die echte Weboberfläche und das Lua-Menü dieser Firmware im Browser zeigt (alle Varianten, Modul simuliert): [Prüfstand öffnen](https://raw.githack.com/mnorden81/RC-CRSF-Router-ESP32-S3/main/pruefstand/pruefstand.html). Sie wird bei jeder Firmware-Änderung neu gebaut, die GitHub-Prüfung „Prüfstand" achtet darauf.
