# Spotify Matrix – Hardware PCB Development Plan

**Revision:** 0.1 – Entwicklungsauftrag für GitHub Copilot / VS Code / KiCad  
**Status:** Konzept, noch nicht zur Fertigung freigegeben

## 1. Projektziel

Entwickle eine günstige, kompakte Carrier-PCB für das bereits funktionierende Spotify-Display mit vorhandenem ESP32-DevKit und einer 64 × 64 HUB75-RGB-Matrix. Die Platine ersetzt lose Dupont-Leitungen, verteilt die Versorgung und ermöglicht eine sichere, wartbare Wandmontage. Die bestehende Firmware und GPIO-Zuordnung sollen möglichst unverändert bleiben.

### Anforderungen

- HW-01: Vorhandener ESP32 bleibt über zwei Buchsenleisten austauschbar.
- HW-02: Ein einziges externes USB-C-Netzteil versorgt Matrix und ESP32.
- HW-03: Matrixversorgung erfolgt direkt über einen separaten 5-V-Leistungszweig, niemals durch das ESP32-Board.
- HW-04: HUB75-Ausgang als verpolungssicherer IDC-Wannenstecker 2 × 8, 2,54 mm; Pinout mit dem realen Panel abgleichen.
- HW-05: Zielgröße ca. 70 × 60 mm, erst nach mechanischer Prüfung festlegen.
- HW-06: Vier Befestigungslöcher, zugänglicher USB-Anschluss, kurze Leitungen und Antennenfreiraum.
- HW-07: Basisversion 5 V / bis 3 A bei bestätigter USB-C-Stromfreigabe; optionale 5-A-Version separat qualifizieren.
- HW-08: Bestehende Spotify-Funktion, CD-Animation und WLAN bleiben erhalten.
- HW-09: Zielkosten für einfache Carrier-PCB ca. 5–10 EUR pro Stück bei Kleinserie, ohne vorhandene Hardware, Netzteil und Versand; kein garantierter Preis.

## 2. Offene Eingaben – vor Schaltplanfreigabe klären

| Eingabe | Status / Aktion |
|---|---|
| ESP32-Modell, Pinanzahl, Reihenabstand | OFFEN – Board fotografieren, messen und Datenblatt prüfen |
| GPIO-Zuordnung | OFFEN – bestehende Firmware / hardware_config.h auslesen |
| HUB75-Pinout, Scanrate, Treiberchip | OFFEN – Panelbeschriftung und Datenblatt prüfen; insbesondere E-Leitung |
| Zulässige Panelspannung | OFFEN – 5 V als Arbeitshypothese |
| Stromaufnahme bei Vollweiß, Start und WLAN | OFFEN – am bestehenden Aufbau messen |
| USB-C-Netzteil und Kabel | OFFEN – angebotene Stromprofile dokumentieren |
| Panel-Befestigungspunkte und Gehäusetiefe | OFFEN – messen |
| ESP32-Stromzuführung und Rückspeiseschutz | OFFEN – Schaltplan des DevKits prüfen |

Keine GPIOs, Footprints oder Stromratings erfinden. Unbekannte Werte mit TBD markieren. Keine Fertigungsfreigabe bei offenen sicherheitsrelevanten Punkten.

## 3. Systemarchitektur

```text
Externes USB-C-Netzteil
        |
USB-C Sink / CC-Erkennung oder PD-Controller
        |
Eingangsschutz + strombegrenzter Lastschalter / Softstart
        |
5-V-Stromverteilung + gemeinsame Masse
        |----------------------------|
Matrix Power OUT                ESP32 Power
        |                        (USB oder geprüfter 5V/VIN)
64x64 HUB75 Panel <--- IDC 2x8 --- ESP32 GPIO
```

### 3.1 Power-Architektur (Entscheidungsgate)

**Variante A – bevorzugter günstiger Prototyp:** 5 V / bis 3 A über USB-C. CC1 und CC2 erhalten bei einer passiven Sink-Schaltung jeweils einen eigenen 5,1-kΩ-Rd gegen GND. Rd allein garantiert keine 3-A-Freigabe. Verwende eine geeignete CC-Stromerkennung bzw. Sink-Lösung, die die Last entsprechend der tatsächlich angebotenen Stromstufe freigibt/begrenzt. Ohne bestätigte Freigabe nicht mit 3 A belasten. Ziel für gemessenen Dauerstrom bei bestätigten 3 A: höchstens ca. 2,5 A inklusive ESP32.

**Variante B – optional:** direkte 5 V / 5 A nur mit nachweislich kompatiblem PD-Netzteil, Sink-Controller, 5-A-fähigem Kabel und ausreichend dimensioniertem Strompfad. Ein 100-W-/5-A-Aufdruck eines Trigger-Moduls beweist keine 5-V-/5-A-Aushandlung. Ein Raspberry-Pi-27-W-Netzteil ist ein möglicher Kandidat; dessen 5,1-V-Profil und die Panelverträglichkeit prüfen. Alternative: höheres ausgehandeltes PD-Profil plus ausreichend dimensionierter 5-V-Buck-Wandler. Niemals höhere PD-Spannung direkt an Matrix oder ESP32 legen.

**Entscheidung:** Zuerst Strom messen; Variante A umsetzen, wenn Helligkeit ausreichend ist. Variante B erst bei nachgewiesenem Bedarf. Optionalen Modulanschluss so gestalten, dass keine zwei Quellen gleichzeitig einspeisen können.

### 3.2 Schutz und Verteilung

- Sicherung bzw. eFuse passend zu Quelle, Steckern, Leitungen und Leiterbahnen; Sicherung ist kein präziser Strombegrenzer.
- Hardware-Strombegrenzung und kontrollierter Einschaltstrom, insbesondere für große Pufferkondensatoren.
- USB-C-ESD/Transientenschutz und VBUS-Rating entsprechend der gewählten Architektur prüfen.
- Pufferkondensator ca. 470–1000 µF / 10 V als Startwert hinter geeignetem Lastschalter; Dimensionierung nach Messung.
- ESP32-Zweig getrennt führen. Vorzugsweise optionaler interner USB-Stromanschluss; alternativ 5V/VIN nur nach Datenblattprüfung.
- Rückspeisung bei gleichzeitigem PC-USB und externer Versorgung verhindern (z. B. geeignete Power-Path-Schaltung oder eindeutig dokumentierte mechanische Trennung).
- Testpunkte: Eingang VBUS, geschützte 5 V, GND, ESP32-Versorgung, CLK und OE; optional Strommessbrücke.
- Software-Helligkeitslimit ist keine Hardware-Strombegrenzung. Auch Boot, Absturz und Vollweiß berücksichtigen.

### 3.3 HUB75 und Signalintegrität

- Bestehende funktionierende GPIO-Belegung übernehmen.
- R1/G1/B1, R2/G2/B2, A–E, CLK, LAT, OE und GND anhand des konkreten Panels verifizieren.
- Pegelwandler nur weglassen, wenn Eingangsschwellen und Signalqualität ausreichend sind. Optional zwei 74AHCT245 mit je 100 nF Abblockung vorsehen; DIR/OE definiert beschalten. Bei Bestückungsoptionen eindeutige Bypass-Jumper vorsehen, keine parallel treibenden Ausgänge.
- Optionale Serienwiderstände für CLK/LAT/OE nahe am Treiber; Werte anhand Messung festlegen.
- Panel beim Einschalten möglichst dunkel halten; OE-Default entsprechend der realen Polarität festlegen.
- Kurze IDC-Verbindung, Pin 1 und Steckrichtung auf Silkscreen markieren.

## 4. Vorläufige BOM

| Referenz | Bauteil | Anzahl | Bemerkung |
|---|---|---:|---|
| U1 | ESP32 DevKit | 1 | vorhanden; Footprint TBD |
| J1 | USB-C Power-Buchse oder Sink-Modul | 1 | Stromrating und Footprint prüfen |
| R_CC1/2 | 5,1 kΩ | 2 | nur wenn nicht bereits im Sink-Modul integriert |
| U2 | CC/PD-Sink bzw. Stromfreigabe | 1 | nach Power-Architektur auswählen |
| U3/F1 | Lastschalter/eFuse/Sicherung | TBD | nach Strom- und Einschaltmessung |
| J2 | IDC 2×8 Wannenstecker, 2,54 mm | 1 | HUB75 |
| J3 | 2-poliger Power-Stecker | 1 | z. B. Schraubklemme, Stromrating prüfen |
| J4/J5 | Buchsenleisten, 2,54 mm | 2 | Länge und Reihenabstand TBD |
| C1 | 470–1000 µF / 10 V | 1 | hinter Softstart, Wert TBD |
| C2+ | 100 nF | TBD | pro IC nach Datenblatt |
| U4/U5 | 74AHCT245 | 2 | optional, mit Bypass-Konzept |
| J6 | ESP32-USB-Stromanschluss | 1 | optional, rückspeisesicher |
| D1/R_LED | Status-LED + Widerstand | 1 | optional |
| H1–H4 | M3-Befestigung | 4 | mechanisch prüfen |

Konkrete Herstellerteilenummern, Footprints, Preise, Datenblätter und Alternativen erst nach Auswahl in BOM.csv eintragen. Bauteilverfügbarkeit vor Layoutabschluss prüfen.

## 5. KiCad-Layoutregeln

- Zweilagig, FR4, 1,6 mm, zunächst 35 µm Kupfer; 70 µm bei Bedarf.
- Signale als Startwert 0,25–0,30 mm; Fertigerregeln und Signalführung beachten.
- Leistungswege über breite Kupferflächen und kurze Stromschleifen führen. Breite, Engstellen, Via-Anzahl und Temperaturanstieg für 3 A bzw. 5 A berechnen (z. B. IPC-2152-orientiert). Keine pauschale Leiterbahnbreite als Freigabe verwenden.
- Unterseite möglichst durchgehende GND-Fläche; Rückstrompfade der schnellen Signale nicht unterbrechen.
- USB-C am Rand, Matrix-Power nahe Eingang, HUB75 nahe ESP32, Puffer nahe Last.
- ESP32-Antenne gemäß Modul-/DevKit-Vorgaben freihalten, möglichst über Platinenrand; auch metallische Panelrückseite und Wandhalter berücksichtigen.
- Befestigungslöcher ca. 3,2 mm für M3 mit mechanischem und elektrischem Freiraum.
- Silkscreen: Pin 1, Polarität, 5 V, GND, Revision, Testpunkte und Warnhinweise.
- Footprints anhand realer Bauteile / Datenblätter verifizieren; 1:1-Ausdruck und 3D-Ansicht prüfen.

## 6. Entwicklungsphasen und Abnahmekriterien

### Phase 0 – Requirements und Bestandsaufnahme
- [ ] ESP32- und Panelmodell erfassen; GPIO-Liste aus Firmware exportieren.
- [ ] Strom bei Schwarz, RGB, Vollweiß, typischem Albumcover, Boot und WLAN messen; Helligkeitsstufen dokumentieren.
- [ ] Mechanik, Stecker und Netzteilprofile erfassen.
- [ ] Power-Variante auswählen und Anforderungen festschreiben.
**Exit:** Pinout, Leistungsbudget und mechanische Maße bestätigt.

### Phase 1 – Schaltplan
- [ ] KiCad-Projekt anlegen; Power, ESP32, HUB75 und optionale Erweiterungen strukturieren.
- [ ] CC/PD-Stromfreigabe, Schutz, Softstart, Rückspeiseschutz und Verteilung auslegen.
- [ ] Pinmapping mit bestehender Firmware abgleichen; BOM und Datenblattlinks pflegen.
- [ ] ERC durchführen und jede Warnung begründen oder beheben.
**Exit:** Geprüfter Schaltplan, keine ungeklärten ERC-Fehler.

### Phase 2 – PCB Layout
- [ ] Footprints verifizieren, Boardkontur und Befestigung festlegen.
- [ ] Komponenten platzieren, Leistung zuerst routen, danach HUB75 und restliche Signale.
- [ ] Kupferflächen, Antennen-Keepout und Testpunkte ergänzen.
- [ ] DRC, mechanische 3D-Kontrolle und 1:1-Ausdruck durchführen.
**Exit:** Keine ungeklärten DRC-Verstöße; elektrische und mechanische Passform geprüft.

### Phase 3 – Design Review und Fertigung
- [ ] Schaltplan gegen Netzliste, Pinout und Datenblätter prüfen.
- [ ] Strompfad, Spannungsabfall, Erwärmung und Sicherung auslegen.
- [ ] Gerber, Excellon-Bohrdaten, BOM und Bestückungszeichnung exportieren.
- [ ] Gerber in unabhängiger Ansicht prüfen; Fertigerangebot vergleichen.
**Exit:** Explizite Freigabe durch Nutzer vor Bestellung; keine offenen kritischen Risiken.

### Phase 4 – Bestückung und Bring-up
- [ ] Unbestückte Platine visuell prüfen; zuerst Power-Stufe bestücken.
- [ ] Kurzschluss/Durchgang ohne Spannung prüfen.
- [ ] Mit strombegrenztem Labornetzteil bzw. geeigneter Prüfversorgung ohne ESP32/Matrix starten.
- [ ] Spannung, Stromfreigabe, Softstart und Schutz prüfen; anschließend ESP32 einzeln und Matrix schrittweise zuschalten.
- [ ] RGB-Testbild und Vollweiß bei niedriger Helligkeit; Strom und Spannung am Panel messen.
**Exit:** Stabile Versorgung, korrekte Farben, keine Resets, keine unzulässige Erwärmung.

### Phase 5 – Systemintegration
- [ ] Bestehende Spotify-Firmware testen; nur notwendige Änderungen vornehmen.
- [ ] Helligkeitsgrenze anhand Messungen definieren; Boot/Pause/WLAN-Reconnect testen.
- [ ] Langzeittest mit Albumwechsel, CD-Animation, WLAN und Worst-Case-Testbild.
**Exit:** Mindestens 2 h stabiler Testbetrieb, Temperatur innerhalb der Bauteilratings, dokumentierte Stromreserve.

### Phase 6 – Wandmontage und Revision
- [ ] Abnehmbare isolierende Rückwand mit Abstandshaltern, Lüftung, Zugentlastung und USB-C-Zugang entwerfen.
- [ ] Keine offenen Netzspannungsanschlüsse hinter dem Display; externes USB-C-Netzteil verwenden.
- [ ] Wärme und WLAN im montierten Zustand erneut testen.
- [ ] Ergebnisse, Fotos, Änderungen und ggf. Rev. 1.1 dokumentieren.
**Exit:** Wartbare, mechanisch sichere Montage und bestandener Test im Gehäuse.

## 7. Verifikationsmatrix

| Test | Prüfung | Akzeptanz |
|---|---|---|
| T01 | Kurzschluss / Polarität | keine unbeabsichtigte Verbindung, korrekte Polarität |
| T02 | USB-C beide Steckorientierungen | korrektes Profil, sichere Lastfreigabe |
| T03 | Schwächere USB-C-Quelle | kein Überlastbetrieb; sichere Begrenzung/Abschaltung |
| T04 | Versorgung unter Last | Spannung innerhalb Panel- und ESP32-Spezifikation |
| T05 | Stromaufnahme Vollweiß + WLAN | innerhalb bestätigter Quelle und Strompfadratings; Reserve dokumentiert |
| T06 | Start / Wiederanstecken | keine unzulässige Stromspitze, keine Boot-Schleife |
| T07 | PC-USB / externe Versorgung | keine Rückspeisung; sichere Trennung |
| T08 | HUB75 RGB, Adressierung | alle Farben und Zeilen korrekt, kein auffälliges Flackern |
| T09 | Spotify / CD-Animation | Albumwechsel und Pause wie bisher |
| T10 | Temperatur / Langzeit | 2 h Betrieb ohne Reset, Grenzwerte eingehalten |
| T11 | Montage / WLAN | sicherer Sitz, zugängliche Ports, stabile Verbindung |

Messwerte, verwendete Messmittel, Firmware-Revision und Pass/Fail in TEST_REPORT.md erfassen. Kurze Stromspitzen können mit einem einfachen USB-Meter übersehen werden; bei Bedarf Oszilloskop/Strommessung einsetzen.

## 8. Repository-Struktur

```text
Spotify_HUB75_Matrix/
├── .github/copilot-instructions.md
├── src/                         # bestehende Firmware
├── include/
├── platformio.ini
├── hardware/
│   ├── HARDWARE_PCB_PLAN.md
│   ├── kicad/                   # .kicad_pro, .kicad_sch, .kicad_pcb
│   ├── libraries/               # projektspezifische Symbole/Footprints
│   ├── BOM.csv
│   ├── PIN_MAPPING.md
│   ├── POWER_BUDGET.md
│   ├── DECISIONS.md
│   ├── PROGRESS.md
│   ├── TEST_REPORT.md
│   ├── datasheets/              # Links oder zulässig gespeicherte Dokumente
│   ├── gerber/                  # freigegebene Revisionen
│   └── enclosure/
└── docs/
```

## 9. Arbeitsanweisungen für GitHub Copilot

- Zuerst vorhandene Projektdateien lesen; Firmware nicht unnötig ändern.
- Mit Phase 0 beginnen und fehlende Hardwaredaten explizit dokumentieren.
- PIN_MAPPING.md, POWER_BUDGET.md, BOM.csv, DECISIONS.md und PROGRESS.md anlegen und aktuell halten.
- Bei Bauteilwahl Herstellerdatenblätter und reale Footprints prüfen; keine unbestätigten Ratings als Fakten ausgeben.
- Pro Phase kleine nachvollziehbare Änderungen, offene Fragen und Prüfergebnisse dokumentieren.
- KiCad-Dateien nur mit geeigneten Werkzeugen erstellen oder ändern; ERC/DRC tatsächlich ausführen, sofern verfügbar. Andernfalls manuelle Schritte nennen und Ergebnis als nicht verifiziert markieren.
- Keine Bestellung oder Fertigungsfreigabe ohne Nutzerentscheidung. Keine behaupteten Messungen oder Tests, die nicht durchgeführt wurden.
- Optionale Features (Touch, Lichtsensor, Schalter) erst nach stabiler Basisversion ergänzen.

## 10. Erster Prompt für Copilot Agent Mode

> Lies hardware/HARDWARE_PCB_PLAN.md vollständig sowie die vorhandene Firmware und die Copilot-Projektanweisungen. Starte Phase 0 des Hardwareprojekts. Extrahiere die bestehende GPIO-Zuordnung, erstelle PIN_MAPPING.md, POWER_BUDGET.md, BOM.csv, DECISIONS.md und PROGRESS.md. Liste alle noch fehlenden physischen Hardwaredaten und Messungen. Bereite die KiCad-Projektstruktur vor, ohne unbestätigte Footprints oder Pinouts festzulegen. Priorisiere die günstige USB-C-5-V-Version und dokumentiere die Bedingungen für 3 A beziehungsweise eine optionale 5-A-Version. Ändere die funktionierende Firmware nicht und erzeuge noch keine freigegebenen Gerber-Dateien.

## 11. Referenzen für die spätere Bauteilauswahl

- KiCad: https://www.kicad.org/
- USB-IF: https://www.usb.org/documents (USB Type-C / USB Power Delivery)
- ESP32 HUB75 DMA: https://github.com/mrcodetastic/ESP32-HUB75-MatrixPanel-DMA
- Herstellerdatenblätter des tatsächlichen ESP32-Boards, Panels, Sink-Controllers und der Schutzbauteile ergänzen.

Dieser Plan ist ein Entwicklungsauftrag, kein validierter Schaltplan oder Fertigungsdatensatz. Die konkrete Bauteilauswahl, Messwerte und Layoutfreigabe stehen noch aus.
