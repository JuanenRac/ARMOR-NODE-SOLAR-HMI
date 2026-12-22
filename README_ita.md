<!-- =============================================================================
ARMOR-NODE-SOLAR-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/ARMOR_BANNER.svg" alt="Banner di ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

# 🔋 ARMOR-NODE-SOLAR-HMI

<p align="center">
  <a href="README.md">🇺🇸 English</a> |
  <a href="README_spa.md">🇪🇸 Español</a> |
  <a href="README_fra.md">🇫🇷 Français</a> |
  🇮🇹 <b>Italiano</b> |
  <a href="README_deu.md">🇩🇪 Deutsch</a> |
  <a href="README_zho.md">🇨🇳 简体中文</a> |
  <a href="README_jpn.md">🇯🇵 日本語</a> |
  <a href="README_por.md">🇵🇹 Português</a>
</p>

### Lo schermo dell'energia di casa: uno schermo touch da 7 pollici che mostra le batterie, le loro celle e gli inverter come li conosce ARMOR-SERVER

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 o successiva">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Linguaggio">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-54%20host%20programs-2ea44f.svg" alt="Test">
  <img src="https://img.shields.io/badge/Version-0.3.4-0f6cbd.svg" alt="Versione">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Maturità">
</p>

---

**Controllo di onestà - cosa funziona oggi:** Lo schermo funziona sulla scheda reale (Guition JC1060P470C, ESP32-P4 con ESP32-C6): accede ad ARMOR-SERVER via cavo o Wi-Fi e mostra i totali, le batterie con le loro celle e gli inverter, con impostazioni, orologio, PIN e ricerca di aggiornamenti configurati sul vetro. La logica e le schermate sono provate anche su un computer (54 programmi host). **Limiti noti: la radio Wi-Fi è irregolare, non è ancora stato installato un aggiornamento sulla scheda e l'unico ordine a una batteria (azzerare i contatori, spento di default) è girato solo contro controfigure di test, mai con una scheda, un server o una batteria.**

---

## 📋 In breve

| | |
|---|---|
| Versione | `0.3.4` |
| Maturità | Funzionale |
| Ruolo | Schermo touch solare di A.R.M.O.R. (famiglia: Clients, genitore: ARMOR-SERVER) |
| Tecnologia | Nucleo e simulatore in C++17, CMake; controlli in Python |
| Test | 54 programmi host |
| Scheda | Guition JC1060P470C (ESP32-P4 con ESP32-C6, 7 pollici, 1024 x 600); ci gira, Wi-Fi con limiti noti |
| Gira su | Un computer con CMake, un compilatore C++17 e Python 3.11+ |
| Su hardware reale | Funziona: schermate, collegamento al server, impostazioni e ricerca di aggiornamenti |
| Licenza | GPL-3.0-or-later |

**Vai a:** [Panoramica](#-panoramica) · [Architettura](#-architettura) · [Funzionalità](#-funzionalità) · [Sicurezza](#-sicurezza-e-protezione) · [Avvio rapido](#-avvio-rapido) · [Test](#-test) · [Struttura](#-struttura-del-repository) · [Correlati](#-progetti-correlati)

## 🚦 Stato del progetto

Ogni riga è una parte di questo repository e il semaforo dice a che punto è oggi. È scritta in base a ciò che il repository può mostrare (test, compilazioni, esecuzioni), non a ciò che è previsto.

🟢 Fatto e verificato · 🟡 Funziona, con limiti noti · 🟠 Fatto a metà o non ancora verificato · 🔴 Non fatto o non funzionante

| Area | Stato | Cosa significa qui |
|---|---|---|
| Software | 🟡 | Schermate, collegamento al server, impostazioni, orologio, PIN e ricerca di aggiornamenti funzionano sulla scheda; il Wi-Fi ha limiti noti. |
| Test | 🟡 | Programmi host e due controlli con ARMOR-COMMON; la scheda si prova a mano. |
| Interfaccia | 🟡 | Le schermate sono disegnate sul pannello e da un simulatore su computer; l'aspetto segue quello dell'app mobile. Il dettaglio degli allarmi, la pagina dell'energia e i grafici delle celle sono disegnati dal simulatore e provati su computer, non su una scheda. |
| Hardware | 🟡 | Funziona sulla Guition JC1060P470C (chip revisione 3.2, pannello nuovo); la radio Wi-Fi è irregolare. |
| Sicurezza | 🟠 | PIN e impostazioni sigillate si usano sulla scheda; gli aggiornamenti firmati sono provati solo al computer; nessuna revisione indipendente. |
| Aggiornamenti | 🟠 | La ricerca quotidiana di una nuova versione e l'installazione con un tocco sono scritte; le immagini firmate sono pubblicate, ma non è ancora stato installato un aggiornamento sulla scheda. Un download che fallisce dice perché (connessione impossibile, nessuna risposta, reindirizzamento rifiutato o uno stato HTTP); il primo aggiornamento via rete sulla scheda è fallito e la causa non è confermata. |
| Integrazione | 🟡 | Accede ad ARMOR-SERVER dalla scheda e legge gli apparecchi solari, via cavo o Wi-Fi. |
| Documentazione | 🟡 | README in otto lingue e la nota di progetto. |

## 🎯 Panoramica

* Mostra la parte energetica di un impianto: totali, batterie, celle e inverter.
* Legge tutto dal server via rete; non ha cavi seriali né verso la batteria.
* Diventa di sola lettura, e lo dice, quando i dati sono vecchi.

## 🧩 Ruolo in A.R.M.O.R.

[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) legge gli apparecchi, [ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) conserva ciò che dicono e decide ogni ordine, e questo schermo lo mostra. [ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) è il pannello di tutto il sistema; questo riguarda solo l'energia.

## 🏛️ Architettura

<p align="center">
  <img src="images/architecture.svg" alt="Architettura di ARMOR-NODE-SOLAR-HMI: il simulatore, il nucleo provato e il server" width="100%">
</p>

## 🖼️ Schermate

Catturate su un banco di prova con dati di esempio inventati e senza alcuna installazione reale dietro.

<p align="center">
  <img src="images/screenshots/summary.png" alt="Riepilogo" width="100%">
</p>

<p align="center"><em>Riepilogo: pannelli, batterie e consumo uniti da linee che seguono la potenza reale.</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="Flusso di energia" width="100%">
</p>

<p align="center"><em>Flusso di energia: pannelli, rete, inverter, casa e batterie.</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="Batterie" width="100%">
</p>

<p align="center"><em>Batterie: il pacco e ciascuna delle sue batterie.</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="Dettaglio batteria" width="100%">
</p>

<p align="center"><em>Dettaglio di una batteria: ogni cella, temperature e avvisi.</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="Inverter" width="100%">
</p>

<p align="center"><em>Inverter: rete, uscita, pannelli, batteria e carico.</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="Allarmi" width="100%">
</p>

<p align="center"><em>Allarmi: ciò che va guardato, con icona e parola.</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="Impostazioni" width="100%">
</p>

<p align="center"><em>Impostazioni: lo stato dello schermo e sei sezioni, ognuna a un tocco.</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="Aggiornamenti" width="100%">
</p>

<p align="center"><em>Aggiornamenti: questo schermo, i due slot del firmware e il chip radio ESP32-C6.</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="Sistema" width="100%">
</p>

<p align="center"><em>Sistema: PIN, controllo della scheda, rapporto di crash, riavvio, ripristino, registro e Informazioni.</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="Informazioni" width="100%">
</p>

<p align="center"><em>Informazioni: il nuovo emblema della famiglia.</em></p>

## ✨ Funzionalità

* Un valore mancante o impossibile non viene mostrato, mai come zero.
* Celle, moduli e batterie hanno un livello con icona e parola; lampeggia solo un allarme, al massimo due volte al secondo.
* PIN conservato come hash con sale, con blocchi crescenti e sessione breve.
* Un'operazione sulla batteria è proposta solo se il server la consente, i dati sono recenti, il PIN è aperto e la persona ha confermato.
* Si può inviare un ordine: azzerare i contatori di una batteria. Spento di default e attivabile solo sullo schermo con il PIN; il server mantiene tutte le protezioni; porta, numero di serie e PIN dell'account si digitano, in due passi; lo schermo dice inviato, accettato, rifiutato, non inviato o sconosciuto, e non ripete mai un ordine.
* Chi ha prodotto l'apparecchio e cosa dice la batteria su tre livelli: avviso, protezione e guasto dell'elettronica, in rosso fisso.
* Simulatore con sei scenari, verificato con gli schemi dei messaggi.
* Schermate 1024 x 600 in otto lingue, disegnate al computer dallo stesso codice del firmware.
* Schermata di controllo per il primo giorno: chip, memoria, pannello, tocco, I2C, rete via cavo, barre di colore e angoli.
* Una pagina web dello schermo (spenta per impostazione): mostra gli stessi valori e, con un secondo interruttore, configura lo schermo dal browser; lo schermo indica l'indirizzo o perché non risponde.
* I due slot del firmware a mano (schermo, accesso web e console): l'altro parte solo con un'immagine provata e un avvio fallito viene annullato. Provato su computer, non su una scheda.
* Una pagina di manutenzione dietro il PIN: dati della scheda, rapporto di crash, registro con password nascoste e ripristino di fabbrica. Disegnata dal simulatore, non provata su una scheda.
* La potenza si vede muovere nel riepilogo e in una pagina del flusso di energia; l'impostazione `screen.animations` ferma ogni movimento.
* Un solo emblema, disegnato con forme, per l'immagine di avvio, la pagina Informazioni e l'accesso web.
* Ogni inverter mostra tensione e frequenza di rete e di uscita, ogni ingresso dei pannelli (uno o due) con il totale e l'energia del giorno, se la casa è alimentata dalla rete, dal sole o dalla batteria, e la priorità di uscita impostata. Solo visualizzazione. Disegnato dal simulatore.
* Una modalità dimostrativa con letture inventate, contrassegnata DEMO in ogni pagina.
* Un gestore dei file della scheda microSD nelle pagine web, spento di default. Non provato su una scheda.
* Il firmware di un apparecchio si prepara da un file della scheda microSD (dimensione, SHA-256, descrizione e controlli per batteria o inverter), senza inviare nulla ad alcun apparecchio. Un inverter con due ingressi dei pannelli ha un grafico per ciascuno. Solo simulatore e test su computer.
* Impostazioni in sei sezioni (Rete, Schermo, Apparecchi, microSD, Aggiornamenti, Sistema), nessuna a più di due tocchi, con una scheda dello stato dello schermo in alto. Disegnato dal simulatore, non provato su una scheda.
* Il chip radio (ESP32-C6) è mostrato in Informazioni, sullo schermo e nell'accesso web (chip, firmware, versione di `esp_hosted`, collegamento, Wi-Fi) e si può aggiornare dallo schermo o dall'accesso web: un'immagine più recente si mette sulla scheda microSD con una scheda firmata con la chiave del firmware, non si offre nulla se la firma non è giusta o la versione non è più recente di quella del chip, e non si invia nulla prima di aver provato dimensione, hash, chip e versione. Il chip radio della scheda esegue `esp_hosted` 3.1.0, come conferma Informazioni; l'aggiornamento dallo schermo è provato solo su un computer.
* Le impostazioni esportate sulla scheda microSD si possono riprendere, dallo schermo o dall'accesso web: ogni impostazione è mostrata prima e dopo, e tutto è applicato solo dopo un secondo tocco. Provato su un computer, non su una scheda.
* Etichette delle batterie dall'accesso web: una pagina Etichette elenca le batterie che lo schermo conosce e stampa fogli da 150 x 100 mm con sei etichette da 50 x 50 mm per una stampante termica di etichette da 203 dpi, ognuna con un QR `ARMOR-BAT:<marca>:<seriale>` che la pagina disegna da sé, senza librerie. Provato su un computer; non ancora stampato su una stampante di etichette.
* Una batteria trovata dal QR della sua etichetta: la fotocamera frontale (OV02C10) è spenta salvo che una compilazione la richieda (`SOLAR_CAMERA`, spenta per impostazione predefinita); dove è richiesta e risponde, un pulsante Scansiona apre la pagina della batteria la cui etichetta è mostrata, oppure dice che l'etichetta è di una batteria che questo schermo non mostra, o che non è un'etichetta di batteria ARMOR. La fotocamera funziona solo mentre la vista è aperta e si spegne dopo 60 s. Non provato su una scheda.
* La riga che dice quali celle un modulo bilancia ha una riga propria sotto le cifre delle celle, non più sopra la cella più bassa e quella più alta.
* Un secondo tipo di etichetta di batteria per gli slot: un foglio di sei etichette da 50 x 50 mm, ciascuna con il QR `ARMOR-SLOT:<nodo>:<dispositivo>:<direzione>` e nodo, gruppo, porta e indirizzo scritti accanto, prodotto dalla pagina delle etichette dell'accesso web. Provato su computer, non ancora stampato con una stampante di etichette.
* L'assistente di manutenzione delle batterie (impostazione `service.local`, spenta per impostazione predefinita): guida la persona passo dopo passo a togliere un modulo per un po' o per sempre, a sostituirne uno o ad aggiungerne uno; conosce ogni batteria dal suo codice, avvisa soltanto se una tensione differisce di oltre 500 mV, ricorda sullo schermo ogni ora e dopo un riavvio torna allo stesso passo. I suoi ordini attendono in un vassoio fino a 32 per la rotta `POST /api/v1/panel/solar/service` di ARMOR-SERVER, che ora esiste; lo schermo li consegna uno alla volta e in ordine, solo da casa o dalla VPN; un ordine attende se non c'è il server, l'accesso o se l'opzione `solar.service` è spenta, e quello che il server rifiuta ancora dopo cinque minuti viene lasciato cadere. La consegna è provata solo su computer. Disegnato dal simulatore e provato su computer, non su una scheda.
* Una rotta protetta `POST /api/v1/update/push` riceve una nuova immagine del firmware inviata da un computer: spenta per impostazione predefinita (impostazione `web.push`), chiede l'account e la sua password, accetta solo un'immagine firmata con la chiave delle versioni e più recente di quella in esecuzione, e avvia l'altro slot, tornando indietro se non parte. Provato su computer, non su una scheda.
* Una rete Wi-Fi di riserva; un indirizzo pubblico HTTPS facoltativo del server, usato solo se quello di casa non risponde; aggiornamenti dello schermo dal server ARMOR o dalla microSD con le stesse verifiche di firma; la batteria dello schermo letta dalla tensione, segnali dall'altoparlante e una prova di livello del microfono. Provato solo su computer, non su una scheda.
* Una vista orologio, un pulsante che cerca una versione più recente, le due verifiche nella dimostrazione con apparecchi inventati e le impostazioni salvate sulla microSD (password solo se attivate, e cifrate). L'accesso web disegna anche il flusso di energia e mostra i grafici dello storico. Provato su computer.
* Scheda di adattamento per la verifica sul connettore JP1: RS232 TX GPIO2 / RX GPIO3 (MAX3232), UART TTL TX GPIO4 / RX GPIO5, CAN TX GPIO32 / RX GPIO33 (TJA1057, 120 ohm fissi); RS485 su J4 (GPIO26 / GPIO27). Il CAN ascolta soltanto, salvo che si attivi la conferma dei frame; non viene mai inviato alcun frame. Non provata sulla scheda.
* L'accesso web ha una pagina con la vista orologio da leggere dall'altra parte della stanza: l'ora dello schermo, la carica delle batterie, la modalità dell'inverter (dice bypass quando lo dice l'inverter) e la potenza dei pannelli e della casa. Provato su un computer, non su una scheda né in un browser contro di essa.
* I segni delle pagine Riepilogo, Batterie e Inverter dell'accesso web si muovono come sullo schermo: due punti che girano mentre un inverter alimenta la casa, un alone per un guasto o un bypass, una luce per ogni ingresso di pannelli che dà corrente e una barra che si riempie mentre una batteria si carica e si svuota mentre si scarica. Un segno resta fermo con una lettura vecchia, con `screen.animations` spento e quando il browser chiede meno movimento. Solo simulatore e test host, non provato su una scheda.
* L'accesso web può preparare un firmware di apparecchio dalla scheda microSD: una pagina (con accesso eseguito e modifiche dal web attive) sceglie un file una cartella alla volta, mostra dimensione, SHA-256 e descrizione e ciò che ne dice ogni batteria o inverter, e annota una riga sulla scheda. Nessun ordine invia qualcosa a una batteria, un inverter, un nodo o al server, e nella dimostrazione non si annota nulla. Solo simulatore e test host, non provato su una scheda.
* Allarmi raccontati per intero: ogni riga della pagina Allarmi dice l'apparecchio, la batteria, la cella, cosa non va nel suo valore e il limite superato, il nodo e da quanto tempo lo schermo la vede, e un tocco apre una pagina di dettaglio con una riga per ciascuno. I livelli sono impostazioni (`alarm.cell_high`, `alarm.cell_low`, `alarm.spread`, `alarm.temp_high`, `alarm.temp_low`, `alarm.soc_low`; solo console e file delle impostazioni) con i vecchi valori come predefiniti, e `alarm.forget` dice per quanto un allarme può mancare prima che il suo tempo ricominci. Disegnato dal simulatore e provato su computer, non provato su una scheda.
* Avvisi delle batterie dal server nella pagina Allarmi (sola lettura, `GET /api/v1/panel/solar/notices`): un titolo con il conteggio del server e una riga discreta per ciascuno (batteria e modulo, cosa non va, nuovo, noto o silenziato). Un server senza la rotta li lascia sconosciuti e non si dice nulla; dallo schermo non si può confermare nulla, e silenziare da esso è un'impostazione a parte (sotto). Solo simulatore e test host.
* Una pagina dell'energia e i grafici delle celle: dalla pagina del flusso di energia, Energia apre ciò che il server ha contato per gli inverter in un giorno, una settimana o un mese (sei totali e barre in kWh, con l'importazione dalla rete indicata come stima); la pagina delle celle di una batteria apre un grafico per cella su una scala comune, con tensione minima, massima e ultima, un segno rosso per una cella fuori dai limiti e un ultimo grafico per la temperatura, da 1 h a 30 g. Entrambe leggono il server con lo stesso collegamento e la stessa sessione e chiedono di nuovo ogni 30 s finché sono aperte. Solo simulatore e test host.
* Wi-Fi: un'icona di copertura nell'intestazione (quattro barre, una croce, un triangolo di avviso o una presa di rete) che apre Informazioni; un'icona di aggiornamento che rilegge subito il server; l'impostazione `wifi.prefer` (`auto`, `main` o `backup`) per scegliere la rete a mano; un collegamento più stabile (senza sospensione della radio, canale da 20 MHz, il punto di accesso più forte del nome, attese crescenti dopo un'interruzione e una connessione aperta con keep-alive); e le cifre del collegamento in Informazioni e nell'accesso web. Test host; la radio resta irregolare sulla scheda e queste modifiche non vi sono verificate.
* Un download di aggiornamento che fallisce dice perché: quattro motivi della rete nelle otto lingue (connessione impossibile, nessuna risposta, reindirizzamento rifiutato, uno stato HTTP) invece di uno, un server occupato (5xx) viene ritentato, e il registro ha una riga per ogni passo (`update: step N, host: ...`) che non porta mai l'indirizzo firmato. Test host; il primo aggiornamento via rete sulla scheda è fallito e la causa non è confermata.
* Il PIN si chiede una volta, entrando nelle Impostazioni, e resta aperto 1, 5 (predefinito) o 60 minuti; l'esportazione sulla scheda microSD può contenere le password, sempre cifrate con una frase segreta (`sd.passwords`, spento di default, HTTPS necessario nell'accesso web); un'impostazione Conferma i frame CAN (spenta di default) lascia che il controller CAN confermi ciò che sente, e non viene mai inviato alcun frame. Test host, non provato su una scheda.
* Ordini parlati (`voice.orders`, spento di default): un pulsante nell'intestazione registra un ordine, ARMOR-SERVER lo fa trascrivere (serve `ARMOR_PANEL_VOICE=1`) e lo schermo agisce solo su una frase esatta di un elenco chiuso di dieci ordini nelle otto lingue, conservato in `main/voice_config.json`. Gli ordini mostrano pagine, leggono gli allarmi o fermano il suono; nessuno cambia nulla. Non c'è parola di attivazione: il microfono registra solo dopo il tocco. Solo simulatore e test host, non provato su una scheda.
* Ripetizione degli allarmi parlati (`sound.repeat`, spenta di default): finché dura un allarme di una batteria o di un inverter viene ripetuto come fissa `main/voice_config.json` (`speak.repeat`, 2 di default e al massimo 5), e l'ordine di tacere lo ferma. I messaggi parlati sono spenti di default. Non provato su una scheda.
* Silenziare un avviso di batteria dallo schermo (`alerts.silence`, spento di default): un pulsante su ogni avviso, una domanda e poi il PIN dell'account del pannello. L'ordine viene inviato una sola volta, mai attraverso l'indirizzo pubblico, e il server applica il proprio interruttore (`ARMOR_PANEL_SILENCE=1`) e i controlli di account, origine e PIN; l'allarme continua a essere generato e conservato. Non provato su una scheda.
* Grafici dell'intero banco (`view.bank`, spento di default): le serie storiche delle pile unite sullo schermo con la regola di ARMOR-STUDIO. Non provato su una scheda.
* Pagina dell'impianto (`view.topology`, spenta di default): che cosa appartiene a che cosa nell'impianto di energia, in sola lettura, dalla pagina del flusso di energia. Non provato su una scheda.
* La lettura RS-485 del verificatore dice quante celle ha la batteria (`cell_count`, 15 o 16 indifferentemente) e non inventa nulla di ciò che la batteria non dice (modello, produttore, numero di serie, chip). Solo test host con unità simulate.
* La pagina delle batterie dice quanto manca a ogni banco (alla carica completa o allo scaricamento, con la corrente di adesso e la regola di ARMOR-STUDIO) e, quando le celle sono molto distanti, quali modulo e cella sono la più bassa e la più alta. Solo test host.
* Un aggiornamento via Wi-Fi scrive con un ritmo: dopo ogni blocco il ciclo cede il processore alle altre attività con una pausa e alimenta il watchdog (`CONFIG_SOLAR_OTA_PAUSE_MS`, 20 ms per impostazione predefinita, e `CONFIG_SOLAR_OTA_BLOCK_BYTES`, 4096 per impostazione predefinita, entrambi nella configurazione di compilazione), lo stesso per un'immagine caricata dalla pagina web; e l'ultimo passo, i byte e il numero di blocchi restano in una memoria che un riavvio senza perdita di alimentazione non cancella e compaiono in Informazioni e nello stato web dopo il riavvio. Solo test host con un trasporto lento o interrotto; non provato su una scheda, e la causa del reset a cui risponde è la più probabile secondo il codice, non una provata.
* La pagina delle batterie dice quante prese elenca il server e quante rispondono ora («3», o «2 / 3» quando una è vecchia), come la parte alta del menu Batterie di ARMOR-STUDIO. Test host; non provato su una scheda.

## 🔒 Sicurezza e protezione

| Minaccia | Difesa |
|---|---|
| Qualcuno indovina il PIN | Blocchi crescenti che sopravvivono a un riavvio; sessione breve che termina senza tocchi |
| Si agisce su dati vecchi | Senza una risposta recente lo schermo legge soltanto e non propone operazioni |
| La flash viene letta | Un PIN corto non resiste: la scheda dovrà cifrare la flash; il server decide comunque ogni ordine |

## 🚀 Avvio rapido

**Requisiti:** CMake 3.16+, un compilatore C++17 e Python 3.11+.

```powershell
python tools/armor_project_tool.py build-test .  # i test host (servono CMake e un compilatore C++17)
build/host/solar_sim cell-high                   # una risposta del simulatore
```

## 🧪 Test

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| File | Cosa copre |
|---|---|
| `test_solar_data.cpp` | cosa si legge e cosa si scarta |
| `test_solar_view.cpp` | dati vecchi, livelli, lampeggio |
| `test_pin_gate.cpp` | hash del PIN, blocchi, sessione |
| `test_write_gate.cpp` | ogni motivo che blocca un'operazione |
| `test_battery_order.cpp` | l'ordine a una batteria: due passi, rifiuti, silenzi, nulla inviato due volte |
| `test_plant.cpp` | i sei scenari |
| `test_screen_text.cpp` | ogni testo nelle otto lingue |
| `test_server_link.cpp` | la lettura del server: interruzioni, rifiuti |
| `test_panel.cpp` | impostazioni, console seriale, sessione, verifica aggiornamento |
| `test_screen_model.cpp` | allarmi elencati, cifre, pin |
| `test_slot_trust.cpp` | quale slot del firmware può partire |
| `test_flow_model.cpp` | il verso mostrato della potenza |
| `test_battery_code.cpp` | il codice di un'etichetta di batteria, scritto e letto |
| `test_scan_model.cpp` | cosa dice la vista di scansione per ogni codice letto |
| `test_radio_update.cpp` | l'avviso del chip radio, la scheda firmata dell'aggiornamento sulla scheda microSD, l'offerta, la prova della sua immagine e ogni passo dell'aggiornamento |
| `test_order_log.cpp` | lo storico degli ordini inviati al server, gli ordini che vi finiscono e i valori della sessione del PIN dal file delle impostazioni |
| `test_config_import.cpp` | l'importazione delle impostazioni esportate sulla scheda, una per una |
| `test_labels.js` | la pagina delle etichette: il QR che disegna e il foglio |
| `test_service_session.cpp` | le fasi, le domande e le risposte dell'assistente di manutenzione delle batterie |
| `test_remote_and_backup.cpp` | la rete di riserva, l'indirizzo pubblico e la sua password, il firmware chiesto al server |
| `test_board_extras.cpp` | la batteria dello schermo, i suoi suoni e il livello del microfono |
| `test_push_gate.cpp` | ogni motivo per rifiutare un'immagine del firmware inviata |
| `check_font_glyphs.py` | i font hanno ogni carattere |
| `check_simulator.py` | il simulatore rispetta gli schemi |
| `check_base_copies.py` | i file condivisi coincidono con l'origine |
| `test_energy_data.cpp` | la pagina dell'energia: totali, barre e vuoti |
| `test_cell_history.cpp` | lo storico di ogni cella e i suoi grafici |
| `test_notices_data.cpp` | gli avvisi delle batterie dal server |
| `test_wifi_prefer.cpp` | la scelta della rete Wi-Fi e l'icona di aggiornamento |
| `test_service_delivery.cpp` | gli ordini della modalità di servizio consegnati al server |
| `test_screen_extras.cpp` | l'ordine parlato, il silenziamento di un avviso, i grafici del banco e la pagina dell'impianto |
| `test_voice_orders.cpp` | gli ordini parlati: grammatica, corrispondenza e ripetizioni |
| `test_ota_pacing.cpp` | il ritmo di un aggiornamento scritto nella flash e la traccia del suo ultimo passo |

## 🏗️ Compilazione e rilascio

La release contiene un file per variante (revisione dello schermo, pannello e Wi-Fi), compilato in GitHub Actions, con il suo hash e la sua firma, e un'immagine completa scritta all'indirizzo 0 con `esptool`; la sola immagine dell'applicazione si scrive a 0x20000 e conserva le impostazioni. **Provata sulla Guition JC1060P470C con chip revisione 3.2 e pannello nuovo; le altre varianti si compilano ma non sono provate.** Il workflow `Screen pictures (simulator)` disegna le schermate.

## 📂 Struttura del repository

<p align="center">
  <img src="images/repository-structure.svg" alt="Struttura del repository di ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

<details>
<summary>Versione testuale dell'albero</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       ciò che si legge dal server
│   ├── solar_view.hpp       dati vecchi, livelli, lampeggio
│   ├── pin_gate.hpp         il PIN dello schermo
│   ├── battery_order.hpp    l'ordine a una batteria
│   ├── write_gate.hpp       quando proporre un'operazione
│   ├── screen_text.hpp      testi in 8 lingue
│   ├── screen_model.hpp     allarmi e cifre
│   ├── server_link.hpp      legge il server
│   ├── history_data.hpp     storico di un pacco dal server
│   ├── chart_model.hpp      grafici: scala, zoom, punti
│   ├── web_config.hpp       modifiche dal browser
│   ├── panel_*.hpp          impostazioni, console, sessione
│   ├── update_policy.hpp    quale immagine installare
│   ├── slot_trust.hpp       quale slot può partire
│   ├── flow_model.hpp       dove va la potenza
│   ├── device_facts.hpp     ciò che l'unità dice di sé
│   ├── crash_store.hpp      il rapporto di crash
│   ├── board_p4_jc1060.h    pin della scheda
│   ├── json.hpp             dalla base firmware comune
│   ├── hmac_sha256.hpp      dalla base firmware comune
│   ├── tester_eval.hpp      soglie, verdetto
│   └── tester_drivers.hpp   lettori di protocollo
├── main/
│   ├── ui.cpp               le pagine solari
│   ├── diag_ui.cpp          controllo scheda
│   ├── board.c              schermo, tocco, rete
│   ├── link.cpp             legge il server
│   ├── store.cpp            impostazioni in flash
│   ├── serial_console.cpp   la console seriale
│   ├── ota.cpp              aggiornamenti firmati
│   ├── web_panel.cpp        l'accesso web
│   ├── emblem.cpp           l'emblema, disegnato
│   ├── motion.cpp           il movimento a schermo
│   ├── app_main.cpp         avvio e registro
│   ├── fonts/               font dello schermo
│   └── tester_ui.cpp        schermata verificatore
├── components/
│   └── fatfs/               FAT con exFAT attivo
├── solar_wifi/
│   └── solar_wifi.c         Wi-Fi tramite l'ESP32-C6
├── simulator/
│   ├── plant.hpp            sei scenari
│   ├── main.cpp             stampa le risposte
│   ├── screens/             immagini al PC
│   └── tester_sim.hpp       unità simulate
├── tests/                   test host e controlli di contratto
├── docs/                    progetto e sorgenti delle figure
├── CMakeLists.txt           progetto firmware
├── sdkconfig.defaults       impostazioni build
├── partitions.csv           mappa della flash
├── variants/                altro chip o pannello
├── panel/                   pagine web
├── tools/                   controlli comuni
├── images/                  banner, immagini, schermate
├── .github/                 workflow e moduli
├── armor.project.json       manifesto
├── CHANGELOG.md             modifiche
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          come contribuire
├── CODE_OF_CONDUCT.md       codice di condotta
├── SECURITY.md              segnalare vulnerabilità
└── SUPPORT.md               ottenere aiuto
```

</details>

## 🗺️ Roadmap e limiti noti

**Limiti noti oggi**

* **Cosa fa**: Mostra sulla scheda i totali, le batterie con le loro celle e gli inverter di ARMOR-SERVER, con l'aspetto dell'app mobile; conserva le impostazioni in flash, si collega al Wi-Fi (cerca le reti intorno), accetta un indirizzo fisso, mostra l'ora nel fuso scelto, si spegne dopo un po', chiede un PIN e cerca una volta al giorno un aggiornamento firmato che una persona installa con un tocco. Un verificatore di batterie e inverter (sola lettura, spento finché non si legge l'avviso) dà un verdetto con i motivi e i guasti elencati dall'unità, tramite l'RS485 della scheda e, con una scheda di adattamento, RS232, un UART TTL e CAN; finora provato solo su unità simulate.
* **Cosa non fa**: Inviare a una batteria un ordine diverso dall'azzerare i contatori (e quello non è mai stato provato su apparecchi veri), risolvere già i problemi della radio Wi-Fi né installare un aggiornamento da solo.

**Prossimi passi**

* Provare sulla scheda un aggiornamento installato dalla rete.
* Provare sulla scheda la configurazione con la tastiera sullo schermo.
* Provare sulla scheda l'ordine che azzera i contatori, con un server e una batteria.
* Lo strato di scheda condiviso con ARMOR-NODE-HMI.
* Provare il verificatore con batterie e inverter reali e la scheda di adattamento.
* Provare sulla scheda il lettore di etichette delle batterie con la fotocamera frontale.
* Stampare le etichette delle batterie sulla stampante di etichette e misurarle.
* Provare sulla scheda le sezioni delle impostazioni, l'importazione delle impostazioni e l'aggiornamento del chip radio.
* Provare sulla scheda gli slot del firmware e la pagina di manutenzione.
* Provare sulla scheda l'assistente di manutenzione con un vero gruppo di batterie, il foglio stampato delle etichette degli slot e un'immagine inviata da un computer.
* Provare sulla scheda il dettaglio degli allarmi, la pagina dell'energia, i grafici delle celle, la scelta della rete Wi-Fi e l'icona di aggiornamento, e un aggiornamento via rete di nuovo, ora che i suoi fallimenti vengono spiegati.
* Provare sulla scheda gli ordini parlati, gli allarmi ripetuti, il silenziamento di un avviso, i grafici del banco e la pagina dell'impianto.

## 🌍 Lingue

Il README e i testi esistono in inglese, spagnolo, francese, italiano, tedesco, cinese, giapponese e portoghese europeo.

## 🔗 Progetti correlati

**A.R.M.O.R.** (Autonomous Radar & Multimodal Observation Range) è un sistema di sicurezza perimetrale fatto di repository indipendenti. Ognuno ha la propria versione, i propri test e il proprio README; ecco la famiglia:

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - Contratti dei messaggi, validatori, vettori di conformità e tipi generati
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - Firmware del nodo di campo per ESP32-S3 con tre radar e un proprio pannello web
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - Protocolli di inverter e batterie solari e messaggi di un nodo gateway
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - Nodo elettrico: contatori, il messaggio delle letture della rete e le regole di manovra
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - Nodo e centrale d'allarme: zone, inserimento, ritardi, sirena e PIN, con il server o senza
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - Pannello touch: lo stato del sistema su uno schermo a parete, attivare e riconoscere gli allarmi, e la casa dell'assistente vocale
* **ARMOR-NODE-SOLAR-HMI** (questo repository) - Schermo touch solare: batterie e inverter come li conosce ARMOR-SERVER (funziona sulla sua scheda reale; l'aggiornamento via rete non è stato provato)
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - La rete locale: i suoi dispositivi, internet e ciò che cambia
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - Coordinatore centrale: telemetria, allarmi, dispositivi, letture solari e telecamere
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - Console web: telecamere, radar, allarmi, energia solare e progettista del sito 2D/3D
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - Client Android dell'operatore con radar 2D/3D in tempo reale
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - Client operatore per iPhone
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - Client orologio minimale: avvisi di allarme e conferma dell'allarme
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - Politica di inferenza visiva che spiega le sue decisioni e non agisce mai
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - Zone delle telecamere, maschere e regole di rilevamento per la Jetson Orin NX
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - Intenti vocali offline con una conferma impossibile da falsificare
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - Contenitori, elettronica e matrice di accettazione da banco
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - Distribuzione, banco di prova CM5, backup e TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - Simulatore di telemetria offline con guasti ripetibili
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - Rileva, installa e aggiorna i repository stessi dell'ecosistema
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - Architettura, base di sicurezza e matrice delle capacità

## 📚 Documentazione

* [Progetto](docs/DESIGN.md): le regole e il piano
* [Matrice delle capacità: cosa è provato e cosa no](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [Catalogo dei progetti: versioni e dipendenze tra i repository](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [Cronologia delle modifiche di questo repository](CHANGELOG.md)

## 🤝 Contribuire e comunità

* Prima di una pull request esegui `python tools/armor_project_tool.py build-test .` e `python -I tools/armor_ci_validate.py`: devono passare entrambi. Vedi [CONTRIBUTING.md](CONTRIBUTING.md) e il [codice di condotta](CODE_OF_CONDUCT.md).
* Il README esiste in otto lingue ed è generato dalle sorgenti in ARMOR-DOCS: una modifica al testo si fa lì.
* Una modifica a un messaggio tra componenti parte da ARMOR-COMMON.
* Non descrivere come funzionante su una scheda ciò che è stato solo compilato.
* Segnala una vulnerabilità in privato: [SECURITY.md](SECURITY.md). Domande, idee e segnalazioni: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTORE

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENZA

GPL-3.0-or-later - vedi [LICENSE](LICENSE).
