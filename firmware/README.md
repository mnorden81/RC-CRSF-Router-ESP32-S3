# Firmware

| Ordner | Stand |
|---|---|
| `RC_CRSF_Router/` | Arduino-Sketch auf RC_Common 1.8.1, aktuelle Version siehe [CHANGELOG.md](../CHANGELOG.md). Gebaut per GitHub Actions. |

Das erste Gerüst v0.2.0 (PlatformIO, eigener CRSF-Code, nie getestet) wurde am 18.12.2026 entfernt, es liegt in der Git-Historie (Stand 54a9594).

`RC_CRSF_Router/src/RC_Common/` ist eine unveränderte Kopie von RC_Common (gleich wie in RC-Multiswitch und Soundmodulen). Änderungen daran immer in allen Kopien nachziehen, die CI prüft das mit `MANIFEST.sha256`.
