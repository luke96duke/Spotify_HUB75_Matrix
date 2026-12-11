# Entwicklungsstand

- [ ] Phase 0 · Projektgrundlage und Hardware. Native-Projekt und Konfiguration sind angelegt. Das 30-polige ESP32-Board wurde mit dem DevKit-V1-Profil erfolgreich programmiert. Der 1/32-Anschlussplan funktioniert laut Nutzer am P3-Panel. Genaue Platinenrevision und elektrische Messwerte sind offen.
- [x] Phase 1 · HUB75-DMA und Diagnose. ESP32-GPIOs und 1/32-Anschlussplan sind dokumentiert. Der Nutzer meldet den erfolgreichen Matrixtest.
- [ ] Phase 2 · Offline-CD. Der ESP32 verwendet denselben RGB565-Renderer wie der PC. Die serielle Steuerung unterstützt Start, Pause und Fortsetzen. Die Prüfung von Optik und Bildrate am Panel steht aus.
- [ ] Phase 3 · WLAN und Mock-Wiedergabe. Die Spotify-Diagnose verbindet sich per WLAN in einem separaten Task. Verbindungs- und Wiederanlauftest auf der Hardware stehen aus.
- [ ] Phase 4 · Spotify OAuth und Textdiagnose. Anmeldung und Titelabfrage am PC sind mit echtem Konto geprüft. Das ESP32-Ziel ergänzt USB-Einrichtung, Flash-Speicherung, Token-Refresh und serielles Now Playing. Der Test mit dem ESP32 im WLAN des Nutzers steht aus.
- [ ] Phase 5 · Bildpipeline und Spotify-Darstellung. Der Nutzer hat das erste Spotify-Cover auf dem Panel bestätigt. Die überarbeitete Firmware zeigt das Cover formatfüllend und bietet Originalcover, Spotify-Icon und Rücklink auf der Statusseite im WLAN an. Die überarbeitete Darstellung muss am Panel geprüft werden.
- [ ] Phase 6 · Integration und Langzeittest.
- [ ] Phase 7 · Optionales Gehäuse und Bedienung.

## Prüfung

- [x] Leeren Projektordner und verfügbare Entwicklungswerkzeuge geprüft.
- [x] `pio run -e native` mit PlatformIO Core 6.1.19, Native 1.2.1 und MSYS2 GCC 13.2.0 erfolgreich, ohne Buildwarnungen.
- [x] `pio test -e native` mit Unity 2.6.1 erfolgreich. Sechs Testfälle decken RGB565, Kreis und Mittelloch, rotierende Reflexionen, zeitbasierte Rotation, Pause/Fortsetzen und Zählerüberlauf ab.
- [x] BMP-Ausgabe mit 64×64 Pixeln geprüft. Die Vierteldrehung ändert das Bild, nach einer vollen Umdrehung entspricht es dem Startbild. Ein negativer Zeitwert wird abgewiesen.
- [x] `pio run -e esp32_probe` mit Espressif 32 6.13.0 und Arduino-ESP32 2.0.17 erfolgreich. Das Build-Profil meldet 21.464 Byte statischen RAM und 268.805 Byte Programmgröße. Die 4 MB Flash stammen aus dem Boardprofil. Beim ersten Paketbezug meldete Windows einen gesperrten temporären Ordner. Der anschließende Build lief ohne Compilerwarnungen durch.
- [x] Nach Ergänzung des ESP32-Profils den PC-Build und alle sechs Renderer-Tests erneut erfolgreich ausgeführt.
- [x] Übliche HUB75-Belegung und Panel-Aufdruck abgeglichen. Die Zusatzaufnahme markiert Pin 12 am Eingang trotz `GND`-Aufdruck als D. Das stimmt mit dem Erfahrungsbericht zum optisch ähnlichen `P3(2121)64x64-32S-M1` überein. D17 ist für D und D32 für E in der gemeinsamen Konfiguration eingetragen.
- [x] Spotify-PC-Test lokal geprüft. Der Loopback-Server akzeptiert den passenden OAuth-`state` und weist falsche oder doppelte Werte ab. Simulierte Antworten decken Titel, Album, Idle, HTTP-Fehler, Redirects und ungültiges oder zu großes JSON ab.
- [x] Spotify-PC-Test mit echtem Konto ausgeführt. Die PKCE-Anmeldung war erfolgreich. Zwei Abfragen lieferten HTTP 204. Nach dem Start eines Songs lieferte Spotify Titel, Album und Cover-Metadaten.
- [x] Albumlinks ergänzt. `--open-album` öffnet die offizielle Spotify-Albumseite. Mit simulierten Antworten sind der Aufruf des Browsers, die Linkausgabe im Terminal und die Fälle ohne gültigen Albumlink geprüft.
- [x] Laut Terminalprotokoll des Nutzers wurde `esp32_probe` auf `COM11` erfolgreich geschrieben und anschließend gebootet. Der Monitor lieferte wiederholt ESP32-D0WD-V3, 4.194.304 Byte Flash und 0 Byte verfügbaren PSRAM. Esptool identifizierte die Chiprevision als v3.1.
- [x] Netzteilangabe erfasst. Laut Nutzer stehen 5 V und bis zu 10 A zur Verfügung.
- [x] `pio run -e esp32_matrix_test` mit HUB75-DMA 3.0.15 ohne Compilerwarnungen gebaut. Das 1/32-Profil nutzt D17 als D-Ausgang und bietet Farb- und Rastermuster.
- [x] Der Nutzer bestätigt den Matrixtest am angeschlossenen Panel mit dem 5-V-Netzteil.
- [x] ESP32- und PC-Build mit integrierter CD-Animation erfolgreich. Alle sechs nativen Renderer-Tests bestanden. Der ESP32-Build belegt 29.860 Byte statischen RAM und 288.553 Byte Flash für das Programm. Die Laufzeitmessung der DMA-Puffer und der Bildrate steht aus.
- [x] Der Nutzer bestätigt die sichtbare CD auf dem Panel mit einem Foto. Außenrand und Mittelloch wurden daraufhin im Renderer geglättet.
- [x] Spotify- und Matrix-Test-Firmware kompiliert. Die JPEG-Pipeline mit generierten Quer- und Hochformatbildern auf RGB565-Farben und proportionale Skalierung geprüft. Weitere Prüfungen deckten unvollständige und übergroße Bilder sowie mehrere Covergrößen in der Spotify-Antwort ab.
- [x] Vollbild-Update kompiliert. Testbilder bestätigen die Belegung aller 4.096 Pixel bei quadratischen Covern, die proportionalen Ränder bei anderen Formaten und die gewichtete Mittelung beim Skalieren. Der HUB75-Treiber baut Helligkeitstabelle und DMA-Puffer für dieselbe Farbtiefe von sechs Bit. [HUB75-Treiberfehler](https://github.com/mrcodetastic/ESP32-HUB75-MatrixPanel-DMA/issues/977)
- [x] Direkten JPEG-Abruf im Vergleich zum gepufferten Abruf geprüft. Beide Covergrößen des Albums „Oxygen“ ergeben dieselben 4.096 RGB565-Pixel. Die größte einzelne Bildspeicheranforderung sinkt bei der 300er-Datei von 39.460 auf 11.250 Byte. Das 64×64-Cover lässt sich direkt in den vorhandenen Bildpuffer dekodieren. Ein Test dieser Abrufvariante am Panel steht aus.
- [x] Die CD-Ansicht mit Albumcover und kürzerem Spotify-Intervall ergänzt. Der neue Renderer-Test prüft, dass alle Pixel des Covers beim Drehen des CD-Rings an ihrer Position bleiben.
- [x] Ausweichserver für den Coverabruf ergänzt. Beide Spotify-CDNs lieferten im HTTPS-Test dasselbe JPEG für „Oxygen“. Ein simulierter Verbindungsfehler prüft den Wechsel und die weitere Nutzung des erreichbaren Servers. Der erneute Test am ESP32 steht aus.
- [x] Nach Rückmeldung vom Panel füllt das Cover im CD-Modus die runde Scheibe und dreht sich mit. Der Renderer-Test prüft die Rotation, das Mittelloch, die Kanten und den Ausschnitt bei rechteckigen Covern.
- [x] ESP32- und PC-Build mit geglätteter Kontur erfolgreich. Sieben Renderer-Tests bestanden. Der Bildvergleich bei gleicher Drehposition zeigt Änderungen ausschließlich in den beiden Randzonen.
- [x] `esp32_spotify` mit ESP32-Arduino 2.0.17, HUB75-DMA 3.0.15 und ArduinoJson 6.21.5 erfolgreich gebaut. Das Build-Profil meldet 62.568 Byte statischen RAM und 994.049 Byte Programmgröße. Die USB-Einrichtung wurde auf dem PC mit simulierten Antworten für Gerätekennung, Speichern und Löschen geprüft. Alle sieben Renderer-Tests bestanden.
- [ ] Geglättete Kontur, Pause und Fortsetzen am Panel prüfen und die seriellen Messwerte erfassen.
- [ ] Spotify-Zugang per USB am ESP32 einrichten und Titelabfrage, Wiederverbindung und Token-Refresh mit laufender Wiedergabe prüfen.
