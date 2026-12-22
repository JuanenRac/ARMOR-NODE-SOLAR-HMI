<!-- =============================================================================
ARMOR-NODE-SOLAR-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/ARMOR_BANNER.svg" alt="ARMOR-NODE-SOLAR-HMI-Banner" width="100%">
</p>

# 🔋 ARMOR-NODE-SOLAR-HMI

<p align="center">
  <a href="README.md">🇺🇸 English</a> |
  <a href="README_spa.md">🇪🇸 Español</a> |
  <a href="README_fra.md">🇫🇷 Français</a> |
  <a href="README_ita.md">🇮🇹 Italiano</a> |
  🇩🇪 <b>Deutsch</b> |
  <a href="README_zho.md">🇨🇳 简体中文</a> |
  <a href="README_jpn.md">🇯🇵 日本語</a> |
  <a href="README_por.md">🇵🇹 Português</a>
</p>

### Der Energiebildschirm des Hauses: ein 7-Zoll-Touchscreen, der die Batteriestapel, ihre Zellen und die Wechselrichter so zeigt, wie ARMOR-SERVER sie kennt

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 oder neuer">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Sprache">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-54%20host%20programs-2ea44f.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.3.5-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Reifegrad">
</p>

---

**Ehrlichkeitsprüfung - was heute läuft:** Der Bildschirm läuft auf der echten Platine (Guition JC1060P470C, ESP32-P4 mit ESP32-C6): Er meldet sich über Kabel oder WLAN bei ARMOR-SERVER an und zeigt die Summen, die Batterien mit ihren Zellen und die Wechselrichter, mit Einstellungen, Uhr, PIN und Update-Suche, die auf dem Glas eingerichtet werden. Die Logik und die Bildschirme werden zusätzlich auf einem Computer getestet (54 Host-Programme). **Bekannte Grenzen: Das WLAN-Funkmodul ist unregelmäßig, ein Update wurde noch nicht auf der Platine installiert und der einzige Befehl an eine Batterie (Zähler löschen, standardmäßig aus) lief nur gegen Testattrappen, nie mit Platine, Server oder Batterie.**

---

## 📋 Auf einen Blick

| | |
|---|---|
| Version | `0.3.5` |
| Reifegrad | Funktionsfähig |
| Rolle | Solar-Touchscreen von A.R.M.O.R. (Familie: Clients, übergeordnet: ARMOR-SERVER) |
| Technik | Kern und Simulator in C++17, CMake; Prüfungen in Python |
| Tests | 54 Host-Programme |
| Platine | Guition JC1060P470C (ESP32-P4 mit ESP32-C6, 7 Zoll, 1024 x 600); läuft darauf, WLAN mit bekannten Grenzen |
| Läuft auf | Ein Computer mit CMake, C++17-Compiler und Python 3.11+ |
| Auf echter Hardware | Läuft: Bildschirme, Serveranbindung, Einstellungen und Update-Suche |
| Lizenz | GPL-3.0-or-later |

**Springe zu:** [Überblick](#-überblick) · [Architektur](#-architektur) · [Funktionen](#-funktionen) · [Sicherheit](#-sicherheit-und-schutz) · [Schnellstart](#-schnellstart) · [Tests](#-tests) · [Struktur](#-struktur-des-repositorys) · [Verwandte](#-verwandte-projekte)

## 🚦 Projektstatus

Jede Zeile ist ein Teil dieses Repositorys, und die Ampel sagt, wie weit er heute ist. Sie beruht auf dem, was das Repository zeigen kann (Tests, Builds, Läufe), nicht auf dem, was geplant ist.

🟢 Fertig und überprüft · 🟡 Funktioniert, mit bekannten Grenzen · 🟠 Teilweise fertig oder noch nicht überprüft · 🔴 Nicht gemacht oder funktioniert nicht

| Bereich | Stand | Was das hier bedeutet |
|---|---|---|
| Software | 🟡 | Bildschirme, Serveranbindung, Einstellungen, Uhr, PIN und Update-Suche laufen auf der Platine; das WLAN hat bekannte Grenzen. |
| Tests | 🟡 | Host-Programme und zwei Prüfungen gegen ARMOR-COMMON; die Platine wird von Hand erprobt. |
| Oberfläche | 🟡 | Die Bildschirme werden auf dem Panel und von einem Simulator am Computer gezeichnet; das Aussehen folgt der Handy-App. Alarmdetail, Energieseite und Zelldiagramme werden vom Simulator gezeichnet und am Computer getestet, nicht auf einer Platine erprobt. |
| Hardware | 🟡 | Läuft auf der Guition JC1060P470C (Chip-Revision 3.2, neues Panel); das WLAN-Funkmodul ist unregelmäßig. |
| Sicherheit | 🟠 | PIN und versiegelte Einstellungen werden auf der Platine benutzt; signierte Updates sind nur am Computer getestet; keine unabhängige Prüfung. |
| Aktualisierungen | 🟠 | Die tägliche Suche nach einer neuen Version und die Installation per Fingertipp sind geschrieben; signierte Abbilder sind veröffentlicht, aber ein Update wurde noch nicht auf der Platine installiert. Ein fehlgeschlagener Download sagt, warum (keine Verbindung, keine Antwort, Weiterleitung abgelehnt oder ein HTTP-Status); das erste Update über das Netz auf der Platine schlug fehl, die Ursache ist nicht bestätigt. |
| Integration | 🟡 | Meldet sich von der Platine bei ARMOR-SERVER an und liest die Solargeräte, über Kabel oder WLAN. |
| Dokumentation | 🟡 | README in acht Sprachen und die Entwurfsnotiz. |

## 🎯 Überblick

* Zeigt die Energieseite einer Anlage: Summen, Batteriestapel, Zellen und Wechselrichter.
* Liest alles über das Netz vom Server; kein serielles Kabel und keines zur Batterie.
* Wird bei alten Daten nur lesend und sagt das auch.

## 🧩 Rolle in A.R.M.O.R.

[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) liest die Geräte, [ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) hält fest, was sie melden, und entscheidet jeden Befehl; dieser Bildschirm zeigt es. [ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) ist das Panel des ganzen Systems; dieses hier betrifft nur die Energie.

## 🏛️ Architektur

<p align="center">
  <img src="images/architecture.svg" alt="Architektur von ARMOR-NODE-SOLAR-HMI: Simulator, getesteter Kern und Server" width="100%">
</p>

## 🖼️ Screenshots

Aufgenommen auf einem Prüfstand mit erfundenen Beispieldaten und ohne eine echte Anlage dahinter.

<p align="center">
  <img src="images/screenshots/summary.png" alt="Übersicht" width="100%">
</p>

<p align="center"><em>Übersicht: Module, Batterien und Verbrauch, verbunden durch Linien, die der echten Leistung folgen.</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="Energiefluss" width="100%">
</p>

<p align="center"><em>Energiefluss: Module, Netz, Wechselrichter, Haus und Batterien.</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="Batterien" width="100%">
</p>

<p align="center"><em>Batterien: der Stapel und jede seiner Batterien.</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="Batteriedetail" width="100%">
</p>

<p align="center"><em>Detail einer Batterie: jede Zelle, Temperaturen und ihre Warnungen.</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="Wechselrichter" width="100%">
</p>

<p align="center"><em>Wechselrichter: Netz, Ausgang, Module, Batterie und Last.</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="Alarme" width="100%">
</p>

<p align="center"><em>Alarme: was anzusehen ist, mit Symbol und Wort.</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="Einstellungen" width="100%">
</p>

<p align="center"><em>Einstellungen: der Zustand des Bildschirms und sechs Bereiche, jeder eine Berührung entfernt.</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="Aktualisierungen" width="100%">
</p>

<p align="center"><em>Aktualisierungen: dieser Bildschirm, die zwei Firmware-Slots und der Funkchip ESP32-C6.</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="System" width="100%">
</p>

<p align="center"><em>System: PIN, Platinentest, Absturzbericht, Neustart, Werksreset, Protokoll und Über.</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="Info" width="100%">
</p>

<p align="center"><em>Info: das neue Emblem der Familie.</em></p>

## ✨ Funktionen

* Ein fehlender oder unmöglicher Wert wird nicht angezeigt, nie als Null.
* Zellen, Module und Stapel haben eine Stufe mit Symbol und Wort; nur ein Alarm blinkt, höchstens zweimal pro Sekunde.
* PIN als gesalzener Hash, mit wachsenden Sperren und kurzer Sitzung.
* Eine Batterieaktion wird nur angeboten, wenn der Server es erlaubt, die Daten frisch sind, die PIN offen ist und die Person bestätigt hat.
* Ein Befehl lässt sich senden: die Zähler einer Batterie löschen. Standardmäßig aus und nur am Bildschirm mit PIN einschaltbar; der Server behält alle Schutzmaßnahmen; Anschluss, Seriennummer und Konto-PIN werden in zwei Schritten eingegeben; der Bildschirm meldet gesendet, angenommen, abgelehnt, nicht gesendet oder unbekannt und wiederholt nie einen Befehl.
* Wer das Gerät baute und was die Batterie in drei Stufen meldet: Hinweis, Schutz und Fehler der Elektronik, der rot und ruhig steht.
* Simulator mit sechs Szenarien, gegen die Nachrichtenschemas geprüft.
* Bildschirme in 1024 x 600 in acht Sprachen, am Computer mit demselben Code wie die Firmware gezeichnet.
* Platinentest für den ersten Tag: Chip, Speicher, Panel, Touch, I2C, Kabelnetz, Farbbalken und Ecken.
* Eine Webseite des Bildschirms (standardmäßig aus): zeigt dieselben Werte und konfiguriert mit einem zweiten Schalter den Bildschirm im Browser; der Bildschirm zeigt die Adresse oder warum sie nicht antwortet.
* Die zwei Firmware-Slots von Hand (Bildschirm, Webzugang und Konsole): Der andere startet nur mit geprüftem Abbild, ein misslungener Start wird zurückgenommen. Am Computer getestet, nicht auf einer Platine.
* Eine Wartungsseite hinter der PIN: Werte der Platine, Absturzbericht, Protokoll mit verdeckten Passwörtern und Werksreset. Vom Simulator gezeichnet, nicht auf einer Platine erprobt.
* Die Leistung ist auf der Übersicht und einer Energieflussseite in Bewegung zu sehen; die Einstellung `screen.animations` stoppt jede Bewegung.
* Ein Emblem, aus Formen gezeichnet, für Startbild, Info-Seite und Webzugang.
* Jeder Wechselrichter zeigt Netz- und Ausgangsspannung und -frequenz, jeden Moduleingang (einen oder zwei) mit Summe und Tagesenergie, ob das Haus vom Netz, von der Sonne oder von der Batterie versorgt wird, und den eingestellten Ausgangsvorrang. Nur Anzeige. Vom Simulator gezeichnet.
* Ein Vorführmodus mit erfundenen Messwerten, auf jeder Seite mit DEMO gekennzeichnet.
* Eine Dateiverwaltung der microSD-Karte auf den Webseiten, ab Werk ausgeschaltet. Nicht auf einer Platine erprobt.
* Gerätefirmware lässt sich aus einer Datei der microSD-Karte vorbereiten (Größe, SHA-256, Beschreibung und Prüfungen je Batterie oder Wechselrichter), ohne etwas an ein Gerät zu senden. Ein Wechselrichter mit zwei Moduleingängen hat ein Diagramm für jeden. Nur Simulator und Tests am Computer.
* Einstellungen in sechs Bereichen (Netz, Bildschirm, Geräte, microSD, Updates, System), keiner mehr als zwei Berührungen tief, mit einer Karte zum Zustand des Bildschirms oben. Vom Simulator gezeichnet, nicht auf einer Platine erprobt.
* Der Funkchip (ESP32-C6) wird unter Info, auf dem Bildschirm und im Webzugang gezeigt (Chip, Firmware, `esp_hosted`-Version, Verbindung, WLAN) und lässt sich vom Bildschirm oder Webzugang aus aktualisieren: Ein neueres Abbild kommt mit einer mit dem Firmware-Schlüssel signierten Karte auf die microSD-Karte, nichts wird angeboten, wenn die Signatur nicht stimmt oder die Version nicht neuer ist als die des Chips, und nichts wird gesendet, bevor Größe, Hash, Chip und Version geprüft sind. Der Funkchip der Platine läuft mit `esp_hosted` 3.1.0, wie Info bestätigt; das Update vom Bildschirm aus ist nur auf einem Computer getestet.
* Auf die microSD-Karte exportierte Einstellungen lassen sich vom Bildschirm oder vom Webzugang wieder einlesen: Jede Einstellung wird vorher und nachher gezeigt, und alles wird erst nach einer zweiten Berührung angewendet. Auf einem Computer getestet, nicht auf einer Platine.
* Batterie-Etiketten vom Webzugang: Eine Seite Etiketten listet die Batterien, die der Bildschirm kennt, und druckt Bögen von 150 x 100 mm mit sechs Etiketten von 50 x 50 mm für einen Thermo-Etikettendrucker mit 203 dpi, jedes mit einem QR `ARMOR-BAT:<Marke>:<Seriennummer>`, den die Seite selbst zeichnet, ohne Bibliothek. Auf einem Computer getestet; noch nicht auf einem Etikettendrucker gedruckt.
* Eine Batterie über den QR ihres Etiketts finden: Die Frontkamera (OV02C10) ist aus, solange ein Build sie nicht anfordert (`SOLAR_CAMERA`, standardmäßig aus); wo sie angefordert wird und antwortet, öffnet die Schaltfläche Scannen die Seite der Batterie, deren Etikett gezeigt wird, oder sagt, dass das Etikett zu einer Batterie gehört, die dieser Bildschirm nicht zeigt, oder dass es kein ARMOR-Batterie-Etikett ist. Die Kamera läuft nur, solange die Ansicht offen ist, und schaltet sich nach 60 s ab. Nicht auf einer Platine erprobt.
* Die Zeile, die sagt, welche Zellen ein Modul ausgleicht, hat eine eigene Reihe unter den Zellwerten und liegt nicht mehr über der niedrigsten und höchsten Zelle.
* Eine zweite Art Batterie-Etikett für die Steckplätze: ein Bogen mit sechs Etiketten von 50 x 50 mm, jedes mit dem QR `ARMOR-SLOT:<Knoten>:<Gerät>:<Richtung>` und daneben Knoten, Gruppe, Port und Adresse im Klartext, erzeugt von der Etiketten-Seite des Webzugangs. Am Computer getestet, noch nicht auf einem Etikettendrucker gedruckt.
* Der Batterie-Wartungsassistent (Einstellung `service.local`, standardmäßig aus): Er führt Schritt für Schritt durch das zeitweise oder endgültige Entfernen eines Moduls, den Austausch oder das Hinzufügen; er kennt jede Batterie an ihrem Code, warnt nur, wenn eine Spannung um mehr als 500 mV abweicht, erinnert jede Stunde auf dem Bildschirm und kehrt nach einem Neustart zum selben Schritt zurück. Seine Befehle warten in einem Fach mit bis zu 32 Plätzen auf die Route `POST /api/v1/panel/solar/service` von ARMOR-SERVER, die es jetzt gibt; der Bildschirm übergibt sie einzeln und der Reihe nach, nur aus dem Haus oder dem VPN; ein Befehl wartet, wenn es keinen Server oder keine Anmeldung gibt oder die Option `solar.service` aus ist, und einer, den der Server nach fünf Minuten weiter ablehnt, wird fallen gelassen. Die Übergabe ist nur am Computer getestet. Vom Simulator gezeichnet und am Computer getestet, nicht auf einer Platine.
* Eine geschützte Route `POST /api/v1/update/push` nimmt ein von einem Computer gesendetes neues Firmware-Abbild an: standardmäßig aus (Einstellung `web.push`), verlangt Konto und Passwort, nimmt nur ein mit dem Schlüssel der Versionen signiertes und gegenüber dem laufenden neueres Abbild an und startet den anderen Slot, mit Rücknahme, wenn er nicht startet. Am Computer getestet, nicht auf einer Platine.
* Ein Ersatz-WLAN; eine optionale öffentliche HTTPS-Adresse des Servers, nur genutzt, wenn die Hausadresse nicht antwortet; Updates des Bildschirms vom ARMOR-Server oder von der microSD-Karte mit denselben Signaturprüfungen; die Batterie des Bildschirms aus der Spannung gelesen, Pieptöne über den Lautsprecher und ein Pegeltest des Mikrofons. Nur am Computer getestet, nicht auf einer Platine.
* Eine Uhransicht, eine Schaltfläche, die nach einer neueren Version sucht, die beiden Prüfer in der Demonstration mit erfundenen Geräten und Einstellungen auf der microSD (Passwörter nur, wenn eingeschaltet, und verschlüsselt). Der Webzugang zeichnet auch den Energiefluss und zeigt die Verlaufsdiagramme. Am Computer getestet.
* Adapterplatine für den Prüfer an der Stiftleiste JP1: RS232 TX GPIO2 / RX GPIO3 (MAX3232), TTL-UART TX GPIO4 / RX GPIO5, CAN TX GPIO32 / RX GPIO33 (TJA1057, 120 Ohm fest); RS485 über J4 (GPIO26 / GPIO27). CAN hört nur zu, außer die Bestätigung der Rahmen ist eingeschaltet; es wird nie ein Rahmen gesendet. Nicht auf der Platine erprobt.
* Der Webzugang hat eine Uhrenansicht zum Ablesen quer durch den Raum: die Uhrzeit des Bildschirms, die Ladung der Batterien, den Modus des Wechselrichters (er sagt Bypass, wenn der Wechselrichter es sagt) und die Leistung von Modulen und Haus. Am Computer getestet, nicht auf einer Platine und nicht in einem Browser gegen sie erprobt.
* Die Markierungen der Seiten Übersicht, Batterien und Wechselrichter des Webzugangs bewegen sich wie auf dem Bildschirm: zwei Punkte, die sich drehen, solange ein Wechselrichter das Haus speist, ein Hof bei Fehler oder Bypass, ein Licht für jeden Modul-Eingang, der Strom liefert, und ein Balken, der sich füllt, während eine Batterie lädt, und leert, während sie entlädt. Eine Markierung steht bei alter Messung, bei ausgeschaltetem `screen.animations` und bei gewünschter Bewegungsreduktion des Browsers still. Nur Simulator und Host-Tests, nicht auf einer Platine erprobt.
* Der Webzugang kann eine Geräte-Firmware von der microSD-Karte vorbereiten: Eine Seite (angemeldet, Änderungen über das Web eingeschaltet) wählt eine Datei Ordner für Ordner, zeigt Größe, SHA-256 und Beschreibung sowie was jede Batterie oder jeder Wechselrichter dazu sagt, und vermerkt eine Zeile auf der Karte. Kein Befehl sendet etwas an eine Batterie, einen Wechselrichter, einen Knoten oder den Server, und in der Demonstration wird nichts vermerkt. Nur Simulator und Host-Tests, nicht auf einer Platine erprobt.
* Alarme vollständig erzählt: Jede Zeile der Alarmseite nennt das Gerät, die Batterie, die Zelle, was mit ihrem Wert nicht stimmt und die überschrittene Grenze, den Knoten und wie lange der Bildschirm sie sieht, und eine Berührung öffnet eine Detailseite mit je einer Zeile dafür. Die Stufen sind Einstellungen (`alarm.cell_high`, `alarm.cell_low`, `alarm.spread`, `alarm.temp_high`, `alarm.temp_low`, `alarm.soc_low`; nur Konsole und Einstellungsdatei) mit den alten Werten als Standard, und `alarm.forget` sagt, wie lange ein Alarm fehlen darf, bevor seine Zeit neu beginnt. Vom Simulator gezeichnet und am Computer getestet, nicht auf einer Platine erprobt.
* Batteriehinweise des Servers auf der Alarmseite (nur Lesen, `GET /api/v1/panel/solar/notices`): ein Titel mit der Zählung des Servers und je eine ruhige Zeile (Batterie und Modul, was nicht stimmt, neu, bekannt oder stummgeschaltet). Ein Server ohne die Route lässt sie unbekannt, und es wird nichts gesagt; am Bildschirm lässt sich nichts quittieren, und das Stummschalten von dort ist eine eigene Einstellung (unten). Nur Simulator und Host-Tests.
* Eine Energieseite und Diagramme der Zellen: Von der Energieflussseite öffnet Energie, was der Server für die Wechselrichter über einen Tag, eine Woche oder einen Monat gezählt hat (sechs Summen und Balken in kWh, der Netzbezug als Schätzung gekennzeichnet); die Zellenseite einer Batterie öffnet je Zelle ein Diagramm auf einer gemeinsamen Skala, mit niedrigster, höchster und letzter Spannung, einer roten Markierung für eine Zelle außerhalb der Grenzen und einem letzten Diagramm für die Temperatur, von 1 h bis 30 d. Beide lesen den Server über dieselbe Verbindung und Sitzung und fragen bei geöffneter Seite alle 30 s neu. Nur Simulator und Host-Tests.
* WLAN: ein Empfangssymbol in der Kopfzeile (vier Balken, ein Kreuz, ein Warndreieck oder ein LAN-Stecker), das Info öffnet; ein Aktualisieren-Symbol, das den Server sofort neu liest; die Einstellung `wifi.prefer` (`auto`, `main` oder `backup`), um das Netz von Hand zu wählen; eine stabilere Verbindung (kein Funk-Schlaf, 20-MHz-Kanal, der stärkste Zugangspunkt des Namens, wachsende Wartezeiten nach einem Abbruch und eine offene Verbindung mit Keep-alive); und die Werte der Verbindung unter Info und im Webzugang. Host-Tests; das Funkmodul ist auf der Platine weiter unregelmäßig und diese Änderungen sind dort nicht verifiziert.
* Ein fehlgeschlagener Update-Download sagt, warum: vier Gründe des Netzes in acht Sprachen (keine Verbindung, keine Antwort, Weiterleitung abgelehnt, ein HTTP-Status) statt einem, ein ausgelasteter Server (5xx) wird neu versucht, und das Protokoll hat für jeden Schritt eine Zeile (`update: step N, host: ...`), die nie die signierte Adresse enthält. Host-Tests; das erste Update über das Netz auf der Platine schlug fehl, die Ursache ist nicht bestätigt.
* Die PIN wird einmal beim Betreten der Einstellungen abgefragt und bleibt 1, 5 (Standard) oder 60 Minuten offen; der Export auf die microSD-Karte kann die Passwörter enthalten, stets mit einer Passphrase verschlüsselt (`sd.passwords`, standardmäßig aus, im Webzugang nur mit HTTPS); eine Einstellung CAN-Rahmen bestätigen (standardmäßig aus) lässt den CAN-Controller bestätigen, was er hört, und es wird nie ein Rahmen gesendet. Host-Tests, nicht auf einer Platine erprobt.
* Gesprochene Befehle (`voice.orders`, standardmäßig aus): Eine Taste in der Kopfzeile nimmt einen Befehl auf, ARMOR-SERVER lässt ihn aufschreiben (dafür braucht es `ARMOR_PANEL_VOICE=1`), und der Bildschirm handelt nur bei einem exakten Satz aus einer geschlossenen Liste von zehn Befehlen in acht Sprachen, die in `main/voice_config.json` steht. Befehle zeigen Seiten, lesen die Alarme vor oder beenden den Ton; keiner ändert etwas. Es gibt kein Aktivierungswort: Das Mikrofon nimmt nur nach der Berührung auf. Nur Simulator und Host-Tests, nicht auf einer Platine erprobt.
* Wiederholte gesprochene Alarme (`sound.repeat`, standardmäßig aus): Solange ein Alarm einer Batterie oder eines Wechselrichters besteht, wird er erneut gesagt, wie `main/voice_config.json` es festlegt (`speak.repeat`, standardmäßig 2 und höchstens 5), und der Befehl zum Schweigen beendet das. Gesprochene Meldungen sind standardmäßig aus. Nicht auf einer Platine erprobt.
* Einen Batteriehinweis am Bildschirm stummschalten (`alerts.silence`, standardmäßig aus): eine Taste an jedem Hinweis, eine Rückfrage und dann die PIN des Panel-Kontos. Der Befehl wird einmal gesendet, nie über die öffentliche Adresse, und der Server wendet seinen eigenen Schalter (`ARMOR_PANEL_SILENCE=1`) und seine Prüfungen von Konto, Herkunft und PIN an; der Alarm wird weiterhin ausgelöst und gespeichert. Nicht auf einer Platine erprobt.
* Diagramme der ganzen Batteriebank (`view.bank`, standardmäßig aus): die Verläufe der Stapel, auf dem Bildschirm nach der Regel von ARMOR-STUDIO zusammengeführt. Nicht auf einer Platine erprobt.
* Seite der Anlage (`view.topology`, standardmäßig aus): was in der Energieanlage wozu gehört, nur Lesen, von der Seite des Energieflusses aus. Nicht auf einer Platine erprobt.
* Die RS-485-Messung des Prüfers sagt, wie viele Zellen die Batterie hat (`cell_count`, 15 oder 16 gleichermaßen), und erfindet nichts, was die Batterie nicht meldet (Modell, Hersteller, Seriennummer, Chip). Nur Host-Tests mit simulierten Geräten.
* Die Batterieseite sagt, wie lange jede Bank noch braucht (bis voll beim Laden, bis leer beim Entladen, beim jetzigen Strom, nach der Regel von ARMOR-STUDIO), und bei weit auseinander liegenden Zellen, welches Modul und welche Zelle die niedrigste und die höchste ist. Nur Host-Tests.
* Ein Update über WLAN schreibt mit Takt: Nach jedem Block gibt die Schleife dem Prozessor mit einer Pause an die anderen Aufgaben ab und füttert den Watchdog (`CONFIG_SOLAR_OTA_PAUSE_MS`, standardmäßig 20 ms, und `CONFIG_SOLAR_OTA_BLOCK_BYTES`, standardmäßig 4096, beide in der Build-Konfiguration), ebenso bei einem von der Webseite hochgeladenen Abbild; und der letzte Schritt, die Bytes und die Blockanzahl bleiben in einem Speicher, den ein Neustart ohne Stromausfall nicht löscht, und erscheinen nach dem Neustart in Info und im Web-Status. Nur Host-Tests mit langsamem oder unterbrochenem Transport; nicht auf einer Platine erprobt, und die Ursache des Resets, auf den es antwortet, ist die wahrscheinlichste aus dem Code, nicht eine bewiesene.
* Die Batterieseite sagt, wie viele Anschlüsse der Server auflistet und wie viele davon jetzt antworten („3“ oder „2 / 3“, wenn einer veraltet ist), wie der obere Teil des Batterie-Menüs von ARMOR-STUDIO. Host-Tests; nicht auf einer Platine erprobt.

## 🔒 Sicherheit und Schutz

| Bedrohung | Abwehr |
|---|---|
| Jemand errät die PIN | Wachsende Sperren, die einen Neustart überdauern; kurze Sitzung, die ohne Berührung endet |
| Handeln nach alten Daten | Ohne frische Antwort liest der Bildschirm nur und bietet keine Aktion an |
| Der Flash wird ausgelesen | Eine kurze PIN hält dem nicht stand: Die Platine muss ihren Flash verschlüsseln; der Server entscheidet weiterhin jeden Befehl |

## 🚀 Schnellstart

**Voraussetzungen:** CMake 3.16+, ein C++17-Compiler und Python 3.11+.

```powershell
python tools/armor_project_tool.py build-test .  # die Host-Tests (braucht CMake und einen C++17-Compiler)
build/host/solar_sim cell-high                   # eine Antwort des Simulators
```

## 🧪 Tests

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| Datei | Was sie abdeckt |
|---|---|
| `test_solar_data.cpp` | was gelesen und was weggelassen wird |
| `test_solar_view.cpp` | alte Daten, Stufen, Blinken |
| `test_pin_gate.cpp` | PIN-Hash, Sperren, Sitzung |
| `test_write_gate.cpp` | jeder Grund, der eine Aktion verhindert |
| `test_battery_order.cpp` | der Batteriebefehl: zwei Schritte, Absagen, Schweigen, nichts doppelt |
| `test_plant.cpp` | die sechs Szenarien |
| `test_screen_text.cpp` | jeder Text in acht Sprachen |
| `test_server_link.cpp` | das Lesen des Servers: Abbrüche, Absagen |
| `test_panel.cpp` | Einstellungen, serielle Konsole, Sitzung, Update-Prüfung |
| `test_screen_model.cpp` | gelistete Alarme, Zahlen, Pins |
| `test_slot_trust.cpp` | welcher Firmware-Slot starten darf |
| `test_flow_model.cpp` | in welche Richtung die Leistung läuft |
| `test_battery_code.cpp` | der Code eines Batterie-Etiketts, geschrieben und gelesen |
| `test_scan_model.cpp` | was die Scan-Ansicht zu jedem gelesenen Code sagt |
| `test_radio_update.cpp` | die Warnung zum Funkchip, die signierte Karte des Updates auf der microSD-Karte, das Angebot, der Nachweis seines Abbilds und jeder Schritt des Updates |
| `test_order_log.cpp` | der Verlauf der an den Server gesendeten Befehle, die Befehle, die darin enden, und die Werte der PIN-Sitzung aus der Einstellungsdatei |
| `test_config_import.cpp` | Import der auf die Karte exportierten Einstellungen, Einstellung für Einstellung |
| `test_labels.js` | die Etiketten-Seite: der gezeichnete QR und der Bogen |
| `test_service_session.cpp` | die Phasen, Fragen und Antworten des Batterie-Wartungsassistenten |
| `test_remote_and_backup.cpp` | das Ersatz-WLAN, die öffentliche Adresse und ihr Passwort, die vom Server erfragte Firmware |
| `test_board_extras.cpp` | die Batterie des Bildschirms, seine Töne und der Mikrofonpegel |
| `test_push_gate.cpp` | jeder Grund, ein geschicktes Firmware-Abbild abzulehnen |
| `check_font_glyphs.py` | die Schriften haben jedes Zeichen |
| `check_simulator.py` | der Simulator folgt den Schemas |
| `check_base_copies.py` | gemeinsame Dateien entsprechen der Quelle |
| `test_energy_data.cpp` | die Energieseite: Summen, Balken und Lücken |
| `test_cell_history.cpp` | der Verlauf jeder Zelle und ihre Diagramme |
| `test_notices_data.cpp` | die Batteriehinweise des Servers |
| `test_wifi_prefer.cpp` | die Wahl des WLAN-Netzes und das Aktualisieren-Symbol |
| `test_service_delivery.cpp` | die an den Server übergebenen Befehle des Servicemodus |
| `test_screen_extras.cpp` | der gesprochene Befehl, das Stummschalten eines Hinweises, die Bankdiagramme und die Anlagenseite |
| `test_voice_orders.cpp` | die gesprochenen Befehle: Grammatik, Treffer und Wiederholungen |
| `test_ota_pacing.cpp` | der Takt eines in den Flash geschriebenen Updates und die Spur seines letzten Schritts |

## 🏗️ Build und Veröffentlichung

Das Release enthält eine Datei je Variante (Bildschirmrevision, Panel und WLAN), in GitHub Actions gebaut, mit Hash und Signatur, und ein komplettes Abbild, das mit `esptool` ab Adresse 0 geschrieben wird; das reine Anwendungsabbild wird bei 0x20000 geschrieben und behält die Einstellungen. **Auf der Guition JC1060P470C mit Chip-Revision 3.2 und neuem Panel erprobt; die anderen Varianten werden gebaut, aber nicht erprobt.** Der Workflow `Screen pictures (simulator)` zeichnet die Bildschirme.

## 📂 Struktur des Repositorys

<p align="center">
  <img src="images/repository-structure.svg" alt="Repository-Struktur von ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

<details>
<summary>Textversion des Baums</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       was vom Server gelesen wird
│   ├── solar_view.hpp       alte Daten, Stufen, Blinken
│   ├── pin_gate.hpp         die PIN des Bildschirms
│   ├── battery_order.hpp    der Batteriebefehl
│   ├── write_gate.hpp       wann eine Batterieaktion erscheint
│   ├── screen_text.hpp      Texte in 8 Sprachen
│   ├── screen_model.hpp     Alarme und Zahlen
│   ├── server_link.hpp      liest den Server
│   ├── history_data.hpp     Verlauf eines Stapels vom Server
│   ├── chart_model.hpp      Diagramme: Skala, Zoom, Punkte
│   ├── web_config.hpp       Änderungen aus dem Browser
│   ├── panel_*.hpp          Einstellungen, Konsole, Sitzung
│   ├── update_policy.hpp    welches Abbild installiert
│   ├── slot_trust.hpp       welcher Slot starten darf
│   ├── flow_model.hpp       wohin die Leistung fließt
│   ├── device_facts.hpp     was ein Gerät über sich sagt
│   ├── crash_store.hpp      der gespeicherte Absturzbericht
│   ├── board_p4_jc1060.h    Pins der Platine
│   ├── json.hpp             aus der gemeinsamen Firmware-Basis
│   ├── hmac_sha256.hpp      aus der gemeinsamen Firmware-Basis
│   ├── tester_eval.hpp      Grenzwerte, Urteil
│   └── tester_drivers.hpp   Protokoll-Leser
├── main/
│   ├── ui.cpp               die Solarseiten
│   ├── diag_ui.cpp          der Platinentest
│   ├── board.c              Anzeige, Touch, Netz
│   ├── link.cpp             liest den Server
│   ├── store.cpp            Einstellungen im Flash
│   ├── serial_console.cpp   die serielle Konsole
│   ├── ota.cpp              signierte Updates
│   ├── web_panel.cpp        der Webzugang
│   ├── emblem.cpp           das Emblem, gezeichnet
│   ├── motion.cpp           die Bewegung im Bild
│   ├── app_main.cpp         Start und Protokoll
│   ├── fonts/               Schriften
│   └── tester_ui.cpp        Prüfer-Bildschirm
├── components/
│   └── fatfs/               FAT mit exFAT an
├── solar_wifi/
│   └── solar_wifi.c         WLAN über den ESP32-C6
├── simulator/
│   ├── plant.hpp            sechs Szenarien
│   ├── main.cpp             gibt die Antworten aus
│   ├── screens/             Bilder am PC
│   └── tester_sim.hpp       simulierte Geräte
├── tests/                   Host-Tests und Vertragsprüfungen
├── docs/                    Entwurf und Bildquellen
├── CMakeLists.txt           Firmware-Projekt
├── sdkconfig.defaults       Build-Vorgaben
├── partitions.csv           Flash-Aufteilung
├── variants/                anderer Chip, Panel
├── panel/                   Webseiten
├── tools/                   gemeinsame Prüfungen
├── images/                  Banner, Bilder, Screenshots
├── .github/                 Workflows, Formulare
├── armor.project.json       Manifest
├── CHANGELOG.md             Änderungen
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          wie man beiträgt
├── CODE_OF_CONDUCT.md       Verhaltenskodex
├── SECURITY.md              Schwachstellen melden
└── SUPPORT.md               Hilfe erhalten
```

</details>

## 🗺️ Roadmap und bekannte Grenzen

**Bekannte Grenzen heute**

* **Was es tut**: Zeigt die Summen, die Batterien mit ihren Zellen und die Wechselrichter von ARMOR-SERVER auf der Platine, mit dem Aussehen der Handy-App; speichert seine Einstellungen im Flash, verbindet sich mit dem WLAN (sucht die Netze in der Nähe), nimmt eine feste Adresse, zeigt die Uhrzeit in der gewählten Zone, wird nach einer Zeit dunkel, fragt nach einer PIN und sucht einmal am Tag ein signiertes Update, das eine Person per Fingertipp installiert. Ein Prüfer für Batterien und Wechselrichter (nur Lesen, aus, bis die Warnung gelesen ist) gibt ein Urteil mit den Gründen und den vom Gerät gemeldeten Fehlern, über den RS485 der Platine und mit einer Adapterplatine über RS232, einen TTL-UART und CAN; bisher nur mit simulierten Geräten getestet.
* **Was es nicht tut**: Einer Batterie einen anderen Befehl als das Löschen der Zähler senden (und dieser lief nie mit echten Geräten), die WLAN-Funkprobleme schon lösen oder ein Update von allein installieren.

**Als Nächstes**

* Ein über das Netz installiertes Update auf der Platine erproben.
* Die Einrichtung mit der Bildschirmtastatur auf der Platine erproben.
* Den Befehl zum Zählerlöschen auf der Platine mit Server und Batterie erproben.
* Die mit ARMOR-NODE-HMI gemeinsame Platinenschicht.
* Den Prüfer mit echten Batterien und Wechselrichtern und der Adapterplatine erproben.
* Den Batterie-Etiketten-Scanner mit der Frontkamera auf der Platine erproben.
* Die Batterie-Etiketten auf dem Etikettendrucker drucken und ausmessen.
* Die Einstellungsbereiche, den Import der Einstellungen und das Update des Funkchips auf der Platine erproben.
* Die Firmware-Slots und die Wartungsseite auf der Platine erproben.
* Auf der Platine den Wartungsassistenten mit einer echten Batteriegruppe, den gedruckten Etikettenbogen der Steckplätze und ein von einem Computer geschicktes Abbild erproben.
* Auf der Platine das Alarmdetail, die Energieseite, die Zelldiagramme, die Wahl des WLAN-Netzes und das Aktualisieren-Symbol erproben, dazu ein Update über das Netz noch einmal, nun da seine Fehler benannt werden.
* Auf der Platine die gesprochenen Befehle, die wiederholten Alarme, das Stummschalten eines Hinweises, die Bankdiagramme und die Anlagenseite erproben.

## 🌍 Sprachen

README und Texte gibt es auf Englisch, Spanisch, Französisch, Italienisch, Deutsch, Chinesisch, Japanisch und europäischem Portugiesisch.

## 🔗 Verwandte Projekte

**A.R.M.O.R.** (Autonomous Radar & Multimodal Observation Range) ist ein Perimeter-Sicherheitssystem aus unabhängigen Repositorys. Jedes hat eine eigene Version, eigene Tests und ein eigenes README; hier ist die Familie:

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - Nachrichtenverträge, Validierer, Konformitätsvektoren und generierte Typen
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - Feldknoten-Firmware für ESP32-S3 mit drei Radaren und eigenem Web-Panel
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - Protokolle für Solar-Wechselrichter und -Batterien und die Nachrichten eines Gateway-Knotens
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - Elektroknoten: Zähler, die Nachricht der Netzmesswerte und die Regeln fürs Schalten
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - Alarmknoten und Alarmzentrale: Zonen, Scharfschalten, Verzögerungen, Sirene und PIN, mit dem Server oder ohne ihn
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - Touch-Panel: der Systemzustand auf einem Wandbildschirm, Scharf- und Quittieren sowie das Zuhause des Sprachassistenten
* **ARMOR-NODE-SOLAR-HMI** (dieses Repository) - Solar-Touchscreen: Batterien und Wechselrichter, wie ARMOR-SERVER sie kennt (läuft auf ihrer echten Platine; das Update über das Netz wurde dort nicht erprobt)
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - Das lokale Netzwerk: seine Geräte, das Internet und was sich ändert
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - Zentraler Koordinator: Telemetrie, Alarme, Geräte, Solarmesswerte und Kameras
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - Web-Konsole: Kameras, Radar, Alarme, Solarenergie und 2D/3D-Standortdesigner
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - Android-Bedienclient mit Live-Radar in 2D/3D
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - iPhone-Bedienclient
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - Minimaler Uhren-Client: Alarmmeldungen und Alarmbestätigung
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - Visuelle Inferenzrichtlinie, die ihre Entscheidungen erklärt und nie handelt
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - Kamerazonen, Masken und Erkennungsregeln für den Jetson Orin NX
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - Offline-Sprachabsichten mit einer nicht fälschbaren Bestätigung
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - Gehäuse, Elektronik und die Abnahmematrix am Prüfstand
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - Bereitstellung, CM5-Prüfstand, Backup und TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - Offline-Telemetriesimulator mit wiederholbaren Fehlern
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - Erkennt, installiert und aktualisiert die eigenen Repositorys des Ökosystems
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - Architektur, Sicherheitsgrundlage und die Fähigkeitsmatrix

## 📚 Dokumentation

* [Entwurf](docs/DESIGN.md): Regeln und Plan
* [Fähigkeitsmatrix: was belegt ist und was nicht](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [Projektkatalog: Versionen und wie die Repositorys voneinander abhängen](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [Änderungsverlauf dieses Repositorys](CHANGELOG.md)

## 🤝 Mitwirken und Community

* Führe vor einem Pull Request `python tools/armor_project_tool.py build-test .` und `python -I tools/armor_ci_validate.py` aus: Beides muss bestehen. Siehe [CONTRIBUTING.md](CONTRIBUTING.md) und den [Verhaltenskodex](CODE_OF_CONDUCT.md).
* Das README gibt es in acht Sprachen, und es wird aus den Quellen in ARMOR-DOCS erzeugt: Eine Textänderung erfolgt dort.
* Eine Änderung an einer Nachricht zwischen Komponenten beginnt in ARMOR-COMMON.
* Beschreibe nichts als auf einer Platine funktionierend, was nur gebaut wurde.
* Melde eine Schwachstelle privat: [SECURITY.md](SECURITY.md). Fragen, Ideen und Meldungen: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTOR

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LIZENZ

GPL-3.0-or-later - siehe [LICENSE](LICENSE).
