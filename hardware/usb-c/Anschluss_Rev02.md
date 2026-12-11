# Spotify Matrix Carrier – Rev. 0.2 PD

Die zweilagige Trägerplatine misst 76,2 × 63,5 mm. Sie übernimmt die 14 HUB75-Signale des vorhandenen ESP32 und verteilt 5 V an Panel und DevKit. Die beiden SN74AHCT245N bleiben bestückt. Der USB-C-Eingang sitzt auf einem separat im Gehäuse montierten PD-Sink-Modul. Für dessen Ausgang und beide Abgänge hat die Platine Lötanschlüsse.

| Anschluss | Pin 1, eckig | Pin 2, rund |
| --- | --- | --- |
| J1 / PD IN | 5 V vom PD-Modul | GND vom PD-Modul |
| J3 / PANEL | 5 V zur Panel-Strombuchse | GND zur Panel-Strombuchse |
| J6 / ESP USB | 5 V zum USB-C-Stecker des DevKits | GND zum USB-C-Stecker des DevKits |

J2 bleibt der 16-polige HUB75-Ausgang. D liegt auf Pin 12 und E auf Pin 8. Das Panel erhält seinen Betriebsstrom über J3. PD-Eingang und Panel-Abgang teilen sich zwei 4,5 mm breite Leiterbahnen für 5 V und GND. Die vergrößerten Lötbohrungen an J1 und J3 haben 1,60 mm Durchmesser. Leitungen an den Lötanschlüssen in der Montage mechanisch entlasten.

## Bestückung mit Reichelt-Teilen

Die [Reichelt-Importliste](Reichelt_Rev02.csv) enthält alle Teile zum Bestücken des Carriers. U4 und U5 können als 74HCT245 in DIL-20 und Q1 als BC847B in SOT-23 bestückt werden. Beide Alternativen passen zur vorhandenen Pinbelegung. Der 74HCT245 ist langsamer als der SN74AHCT245N. Bildstabilität am ersten Aufbau mit der vorgesehenen HUB75-Taktung prüfen. Die trennbaren 20-poligen Buchsenleisten vor dem Einlöten auf je 15 Kontakte kürzen.

Zum Programmieren bei abgeschalteter 5-V-Versorgung den ESP32 aus dem Carrier ziehen, damit seine Signale keine unversorgten Pegelwandler treiben.

## USB-C-Versorgung

Für maximal 4 A Gesamtlast ist der Eingang für ein separates USB-C-PD-Sink-Modul vorgesehen, das am vorhandenen Netzteil einen festen Vertrag für 5 V / 5 A aushandelt. Modul und Kabel müssen für diesen Betrieb geeignet sein. Das Modul muss beim vorgesehenen Betrieb die Last erst bei passendem Vertrag freigeben. Ein fest konfigurierter 5-V-Sink mit Abschaltung bei zu schwacher Quelle ist die Referenz. Ein Controller, der dies unterstützt, ist der TPS25730A mit entsprechender Konfiguration. [TI-Datenblatt, Tabellen 8-5 bis 8-7](https://www.ti.com/lit/ds/symlink/tps25730a.pdf)

Das interne Kabel an J6 endet in einem USB-C-Stecker für den ESP32. Ein vorhandenes USB-A-auf-USB-C-Kabel kann auf der USB-A-Seite angepasst werden. VBUS und GND durchmessen und die unbenutzten Adern einzeln isolieren. Zum Programmieren das Versorgungskabel am DevKit abziehen und dort das PC-Datenkabel einstecken.

C1 (470 µF) ist für den ersten Aufbau unbestückt. Das Pad bleibt für einen späteren Bedarf nach Messung von Einschaltstrom und Spannungsabfall.

## Prototyp prüfen

1. PD-Modul zuerst ohne Carrier anschließen. Mit USB-PD-Tester den 5-V-/5-A-Vertrag und mit dem Multimeter Spannung und Polarität am Modulausgang prüfen. Die Lastfreigabe auch an einer Quelle mit kleinerem 5-V-Profil prüfen.
2. Carrier ohne Panel prüfen, dann Panel zuschalten und den Betrieb bei der vorgesehenen höchsten Helligkeit prüfen. Spannung am Panel und Erwärmung der Leitungen und Anschlüsse bei bis zu 4 A Gesamtlast messen.
3. Das Gerber-ZIP in diesem Ordner gehört zur Rev. 0.2. In der Fertigungsvorschau die Abmessungen, den Antennenausschnitt und die vier M3-Bohrungen überprüfen.

KiCad 10 meldet 0 DRC-Verstöße, 0 offene Verbindungen, 0 Abweichungen zwischen PCB und Schaltplan und 0 ERC-Verstöße. Netzteil, PD-Modul und der Betrieb unter Last sind am realen Aufbau zu prüfen.
