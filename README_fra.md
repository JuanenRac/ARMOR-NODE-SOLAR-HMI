<!-- =============================================================================
ARMOR-NODE-SOLAR-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/ARMOR_BANNER.svg" alt="Bannière d'ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

# 🔋 ARMOR-NODE-SOLAR-HMI

<p align="center">
  <a href="README.md">🇺🇸 English</a> |
  <a href="README_spa.md">🇪🇸 Español</a> |
  🇫🇷 <b>Français</b> |
  <a href="README_ita.md">🇮🇹 Italiano</a> |
  <a href="README_deu.md">🇩🇪 Deutsch</a> |
  <a href="README_zho.md">🇨🇳 简体中文</a> |
  <a href="README_jpn.md">🇯🇵 日本語</a> |
  <a href="README_por.md">🇵🇹 Português</a>
</p>

### L'écran d'énergie de la maison : un écran tactile de 7 pouces qui montre les batteries, leurs cellules et les onduleurs tels qu'ARMOR-SERVER les connaît

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 ou ultérieure">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Langage">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-54%20host%20programs-2ea44f.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.3.5-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Maturité">
</p>

---

**Vérification d'honnêteté - ce qui fonctionne aujourd'hui :** L'écran fonctionne sur la vraie carte (Guition JC1060P470C, ESP32-P4 avec ESP32-C6) : il se connecte à ARMOR-SERVER par le câble ou le Wi-Fi et montre les totaux, les batteries avec leurs cellules et les onduleurs, avec les réglages, l'horloge, un PIN et la recherche de mises à jour configurés sur la vitre. La logique et les écrans sont aussi testés sur ordinateur (54 programmes hôte). **Limites connues : la radio Wi-Fi est irrégulière, aucune mise à jour n'a encore été installée sur la carte et le seul ordre à une batterie (effacer ses compteurs, désactivé par défaut) n'a tourné qu'avec des doublures de test, jamais avec une carte, un serveur ou une batterie.**

---

## 📋 En un coup d'œil

| | |
|---|---|
| Version | `0.3.5` |
| Maturité | Fonctionnel |
| Rôle | Écran tactile solaire d'A.R.M.O.R. (famille : Clients, parent : ARMOR-SERVER) |
| Technologie | Cœur et simulateur en C++17, CMake ; contrôles en Python |
| Tests | 54 programmes hôte |
| Carte | Guition JC1060P470C (ESP32-P4 avec ESP32-C6, 7 pouces, 1024 x 600) ; fonctionne dessus, Wi-Fi avec limites connues |
| Fonctionne sur | Un ordinateur avec CMake, un compilateur C++17 et Python 3.11+ |
| Sur matériel réel | Fonctionne : les écrans, le lien avec le serveur, les réglages et la recherche de mises à jour |
| Licence | GPL-3.0-or-later |

**Aller à :** [Présentation](#-présentation) · [Architecture](#-architecture) · [Fonctionnalités](#-fonctionnalités) · [Sécurité](#-sécurité-et-protection) · [Démarrage rapide](#-démarrage-rapide) · [Tests](#-tests) · [Structure](#-structure-du-dépôt) · [Liés](#-projets-liés)

## 🚦 État du projet

Chaque ligne est une partie de ce dépôt et le feu dit où elle en est aujourd'hui. Elle est écrite d'après ce que le dépôt peut montrer (tests, compilations, exécutions), pas d'après ce qui est prévu.

🟢 Fait et vérifié · 🟡 Fonctionne, avec des limites connues · 🟠 À moitié fait ou pas encore vérifié · 🔴 Pas fait ou ne fonctionne pas

| Domaine | État | Ce que cela veut dire ici |
|---|---|---|
| Logiciel | 🟡 | Les écrans, le lien avec le serveur, les réglages, l'horloge, le PIN et la recherche de mises à jour fonctionnent sur la carte ; le Wi-Fi a des limites connues. |
| Tests | 🟡 | Programmes hôte et deux contrôles avec ARMOR-COMMON ; la carte est essayée à la main. |
| Interface | 🟡 | Les écrans sont dessinés sur la dalle et par un simulateur sur ordinateur ; l'aspect suit celui de l'appli mobile. Le détail des alarmes, la page d'énergie et les courbes des cellules sont dessinés par le simulateur et testés sur ordinateur, pas essayés sur une carte. |
| Matériel | 🟡 | Fonctionne sur la Guition JC1060P470C (puce révision 3.2, nouvelle dalle) ; la radio Wi-Fi est irrégulière. |
| Sécurité | 🟠 | Le PIN et les réglages scellés servent sur la carte ; les mises à jour signées ne sont testées que sur ordinateur ; aucune revue indépendante. |
| Mises à jour | 🟠 | La recherche quotidienne d'une nouvelle version et l'installation d'un toucher sont écrites ; des images signées sont publiées, mais aucune mise à jour n'a encore été installée sur la carte. Un téléchargement qui échoue dit pourquoi (connexion impossible, pas de réponse, redirection refusée ou un état HTTP) ; la première mise à jour par le réseau sur la carte a échoué et sa cause n'est pas confirmée. |
| Intégration | 🟡 | Se connecte à ARMOR-SERVER depuis la carte et lit les équipements solaires, par le câble ou le Wi-Fi. |
| Documentation | 🟡 | README en huit langues et la note de conception. |

## 🎯 Présentation

* Montre le côté énergie d'une installation : totaux, batteries, cellules et onduleurs.
* Lit tout depuis le serveur par le réseau ; aucun câble série ni batterie.
* Passe en lecture seule, et le dit, quand les données sont anciennes.

## 🧩 Rôle dans A.R.M.O.R.

[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) lit les équipements, [ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) garde ce qu'ils disent et décide de chaque ordre, et cet écran l'affiche. [ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) est le panneau de tout le système ; celui-ci ne concerne que l'énergie.

## 🏛️ Architecture

<p align="center">
  <img src="images/architecture.svg" alt="Architecture d'ARMOR-NODE-SOLAR-HMI : le simulateur, le cœur testé et le serveur" width="100%">
</p>

## 🖼️ Captures d'écran

Capturées sur un banc d'essai avec des données d'exemple fictives et sans installation réelle derrière.

<p align="center">
  <img src="images/screenshots/summary.png" alt="Résumé" width="100%">
</p>

<p align="center"><em>Résumé : panneaux, batteries et consommation reliés par des lignes qui suivent la puissance réelle.</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="Flux d'énergie" width="100%">
</p>

<p align="center"><em>Flux d'énergie : panneaux, réseau, onduleur, maison et batteries.</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="Batteries" width="100%">
</p>

<p align="center"><em>Batteries : l'ensemble et chacune de ses batteries.</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="Détail d'une batterie" width="100%">
</p>

<p align="center"><em>Détail d'une batterie : chaque cellule, températures et avertissements.</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="Onduleurs" width="100%">
</p>

<p align="center"><em>Onduleurs : réseau, sortie, panneaux, batterie et charge.</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="Alarmes" width="100%">
</p>

<p align="center"><em>Alarmes : ce qu'il faut regarder, avec icône et mot.</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="Réglages" width="100%">
</p>

<p align="center"><em>Réglages : l'état de l'écran et six sections, chacune à une touche.</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="Mises à jour" width="100%">
</p>

<p align="center"><em>Mises à jour : cet écran, les deux emplacements du micrologiciel et la puce radio ESP32-C6.</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="Système" width="100%">
</p>

<p align="center"><em>Système : PIN, contrôle de la carte, rapport de plantage, redémarrage, réinitialisation, journal et À propos.</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="À propos" width="100%">
</p>

<p align="center"><em>À propos : le nouvel emblème de la famille.</em></p>

## ✨ Fonctionnalités

* Une valeur absente ou impossible n'est pas affichée, jamais comme un zéro.
* Cellules, modules et batteries ont un niveau avec icône et mot ; seule une alarme clignote, deux fois par seconde au plus.
* PIN conservé sous forme de hachage salé, avec blocages croissants et session courte.
* Une opération batterie n'est proposée que si le serveur l'autorise, les données sont récentes, le PIN est ouvert et la personne a confirmé.
* Un ordre peut être envoyé : effacer les compteurs d'une batterie. Désactivé par défaut et activable seulement à l'écran avec le code ; le serveur garde toutes ses protections ; port, numéro de série et code du compte sont saisis, en deux étapes ; l'écran dit envoyé, accepté, refusé, non envoyé ou inconnu, et ne répète jamais un ordre.
* Qui a fabriqué l'équipement et ce que dit la batterie sur trois niveaux : avis, protection et panne de l'électronique, en rouge fixe.
* Simulateur à six scénarios, vérifié contre les schémas des messages.
* Écrans 1024 x 600 en huit langues, dessinés sur ordinateur par le même code que le firmware.
* Écran de contrôle pour le premier jour : puce, mémoire, dalle, tactile, I2C, réseau filaire, barres de couleur et coins.
* Une page web de l'écran (désactivée par défaut) : elle montre les mêmes chiffres et, avec un second interrupteur, configure l'écran depuis un navigateur ; l'écran affiche l'adresse ou la raison du silence.
* Les deux emplacements du micrologiciel à la main (écran, accès web et console) : l'autre ne démarre qu'avec une image prouvée, et un démarrage raté est annulé. Testé sur ordinateur, pas sur une carte.
* Une page de maintenance derrière le PIN : chiffres de la carte, rapport de plantage, journal aux mots de passe masqués et réinitialisation. Dessinée par le simulateur, pas essayée sur une carte.
* La puissance se voit bouger sur le résumé et sur une page de flux d'énergie ; le réglage `screen.animations` arrête tout mouvement.
* Un seul emblème, dessiné avec des formes, pour l'image de démarrage, la page À propos et l'accès web.
* Chaque onduleur montre la tension et la fréquence du réseau et de sortie, chaque entrée solaire (une ou deux) avec le total et l'énergie du jour, si la maison est alimentée par le réseau, le soleil ou la batterie, et la priorité de sortie réglée. Affichage seul. Dessiné par le simulateur.
* Un mode de démonstration avec des mesures inventées, marqué DEMO sur chaque page.
* Un gestionnaire de fichiers de la carte microSD dans les pages web, désactivé par défaut. Pas essayé sur une carte.
* Le micrologiciel d'un appareil se prépare à partir d'un fichier de la carte microSD (taille, SHA-256, description et contrôles par batterie ou onduleur), sans rien envoyer à un appareil. Un onduleur à deux entrées solaires a un graphique de chacune. Simulateur et tests sur ordinateur seulement.
* Réglages en six sections (Réseau, Écran, Équipements, microSD, Mises à jour, Système), aucune à plus de deux touchers, avec une carte de l'état de l'écran en haut. Dessiné par le simulateur, non essayé sur une carte.
* La puce radio (ESP32-C6) s'affiche dans À propos, sur l'écran et sur l'accès web (puce, micrologiciel, version d'`esp_hosted`, liaison, Wi-Fi) et peut être mise à jour depuis l'écran ou l'accès web : une image plus récente se place sur la carte microSD avec une fiche signée par la clé du micrologiciel, rien n'est proposé si la signature n'est pas bonne ou si sa version n'est pas plus récente que celle de la puce, et rien n'est envoyé avant d'avoir prouvé sa taille, son empreinte, sa puce et sa version. La puce radio de la carte fait tourner `esp_hosted` 3.1.0, comme le confirme À propos ; la mise à jour depuis l'écran n'est testée que sur ordinateur.
* Les réglages exportés sur la carte microSD peuvent être repris, depuis l'écran ou l'accès web : chaque réglage est montré avant et après, et tout n'est appliqué qu'après un second toucher. Testé sur ordinateur, pas sur une carte.
* Étiquettes de batterie depuis l'accès web : une page Étiquettes liste les batteries que l'écran connaît et imprime des feuilles de 150 x 100 mm avec six étiquettes de 50 x 50 mm pour une imprimante thermique d'étiquettes de 203 ppp, chacune avec un QR `ARMOR-BAT:<marque>:<série>` que la page dessine elle-même, sans bibliothèque. Testé sur ordinateur ; pas encore imprimé sur une imprimante d'étiquettes.
* Une batterie retrouvée par le QR de son étiquette : la caméra frontale (OV02C10) est éteinte sauf si une compilation la demande (`SOLAR_CAMERA`, éteinte par défaut) ; là où elle est demandée et répond, un bouton Scanner ouvre la page de la batterie dont l'étiquette est montrée, ou dit que l'étiquette est d'une batterie que cet écran ne montre pas, ou que ce n'est pas une étiquette de batterie ARMOR. La caméra ne tourne que tant que la vue est ouverte et s'éteint après 60 s. Non essayé sur une carte.
* La ligne qui dit quelles cellules un module équilibre a sa propre rangée sous les valeurs des cellules, et non plus sur la cellule la plus basse et la plus haute.
* Un second type d'étiquette de batterie pour les emplacements : une feuille de six étiquettes de 50 x 50 mm, chacune avec le QR `ARMOR-SLOT:<nœud>:<appareil>:<direction>` et le nœud, le groupe, le port et l'adresse écrits à côté, produite par la page d'étiquettes de l'accès web. Testé sur ordinateur, pas encore imprimé sur une imprimante d'étiquettes.
* L'assistant de maintenance des batteries (réglage `service.local`, éteint par défaut) : il guide la personne pas à pas pour retirer un module un moment ou pour toujours, en remplacer un ou en ajouter un ; il connaît chaque batterie par son code, avertit seulement si une tension diffère de plus de 500 mV, rappelle à l'écran chaque heure et reprend à la même étape après un redémarrage. Ses ordres attendent dans un bac de 32 au plus pour la route `POST /api/v1/panel/solar/service` d'ARMOR-SERVER, qui existe maintenant ; l'écran les remet un par un et dans l'ordre, depuis la maison ou le VPN seulement ; un ordre attend s'il n'y a pas de serveur, pas de connexion ou si l'option `solar.service` est éteinte, et celui que le serveur refuse encore après cinq minutes est abandonné. La remise n'est testée que sur ordinateur. Dessiné par le simulateur et testé sur ordinateur, pas sur une carte.
* Une route protégée `POST /api/v1/update/push` reçoit une nouvelle image de micrologiciel envoyée depuis un ordinateur : éteinte par défaut (réglage `web.push`), elle demande le compte et son mot de passe, n'accepte qu'une image signée avec la clé des versions et plus récente que celle qui tourne, et démarre l'autre emplacement, en revenant en arrière s'il ne démarre pas. Testé sur ordinateur, pas sur une carte.
* Un réseau Wi-Fi de secours ; une adresse publique HTTPS facultative du serveur, utilisée seulement si l'adresse locale ne répond pas ; des mises à jour de l'écran depuis le serveur ARMOR ou la carte microSD avec les mêmes contrôles de signature ; la batterie de l'écran lue d'après sa tension, des bips par le haut-parleur et un test de niveau du micro. Testé sur ordinateur seulement, pas sur une carte.
* Une vue horloge, un bouton qui cherche une version plus récente, les deux vérificateurs en démonstration avec des appareils inventés et les réglages enregistrés sur la microSD (mots de passe seulement si activés, et chiffrés). L'accès web dessine aussi le flux d'énergie et montre les courbes de l'historique. Testé sur ordinateur.
* Carte d'adaptation du vérificateur sur le connecteur JP1 : RS232 TX GPIO2 / RX GPIO3 (MAX3232), UART TTL TX GPIO4 / RX GPIO5, CAN TX GPIO32 / RX GPIO33 (TJA1057, 120 ohms fixes) ; RS485 sur J4 (GPIO26 / GPIO27). Le CAN écoute seulement, sauf si la confirmation des trames est activée ; aucune trame n'est envoyée. Pas essayé sur la carte.
* L'accès web a une page de vue horloge à lire de l'autre bout de la pièce : l'heure de l'écran, la charge des batteries, le mode de l'onduleur (il dit bypass quand l'onduleur le dit) et la puissance des panneaux et de la maison. Testé sur ordinateur, pas sur une carte ni dans un navigateur face à elle.
* Les repères des pages Résumé, Batteries et Onduleurs de l'accès web bougent comme à l'écran : deux points qui tournent tant qu'un onduleur alimente la maison, un halo pour un défaut ou un bypass, une lumière pour chaque entrée de panneaux qui donne du courant et une barre qui se remplit pendant qu'une batterie charge et se vide pendant qu'elle décharge. Un repère reste immobile pour une lecture ancienne, avec `screen.animations` désactivé et quand le navigateur demande moins de mouvement. Simulateur et tests hôte seulement, pas essayé sur une carte.
* L'accès web peut préparer un micrologiciel d'équipement depuis la carte microSD : une page (connecté, modifications depuis le web activées) choisit un fichier dossier par dossier, montre sa taille, son SHA-256 et sa description et ce qu'en dit chaque batterie ou onduleur, et note une ligne sur la carte. Aucun ordre n'envoie quoi que ce soit à une batterie, un onduleur, un nœud ou le serveur, et rien n'est noté dans la démonstration. Simulateur et tests hôte seulement, pas essayé sur une carte.
* Alarmes racontées en entier : chaque ligne de la page Alarmes dit l'équipement, la batterie, la cellule, ce qui ne va pas avec sa valeur et la limite franchie, le nœud et depuis quand l'écran la voit, et un toucher ouvre une page de détail avec une ligne pour chacun. Les niveaux sont des réglages (`alarm.cell_high`, `alarm.cell_low`, `alarm.spread`, `alarm.temp_high`, `alarm.temp_low`, `alarm.soc_low` ; console et fichier de réglages seulement) avec les anciennes valeurs par défaut, et `alarm.forget` dit combien de temps une alarme peut disparaître avant que son temps recommence. Dessiné par le simulateur et testé sur ordinateur, pas essayé sur une carte.
* Avis de batterie du serveur sur la page Alarmes (lecture seule, `GET /api/v1/panel/solar/notices`) : un titre avec le compte du serveur lui-même et une ligne discrète pour chacun (batterie et module, ce qui ne va pas, nouveau, connu ou mis en sourdine). Un serveur sans la route les laisse inconnus et rien n'est dit ; rien ne peut être acquitté depuis l'écran, et la mise en sourdine depuis celui-ci est un réglage à part (ci-dessous). Simulateur et tests hôte seulement.
* Une page d'énergie et des courbes des cellules : depuis la page du flux d'énergie, Énergie ouvre ce que le serveur a compté pour les onduleurs sur un jour, une semaine ou un mois (six totaux et des barres en kWh, l'import du réseau indiqué comme une estimation) ; la page des cellules d'une batterie ouvre une courbe par cellule sur une échelle commune, avec sa tension la plus basse, la plus haute et la dernière, une marque rouge pour une cellule hors limites et une dernière courbe pour la température, de 1 h à 30 j. Les deux lisent le serveur par le même lien et la même session et redemandent toutes les 30 s tant qu'elles sont ouvertes. Simulateur et tests hôte seulement.
* Wi-Fi : une icône de couverture dans l'en-tête (quatre barres, une croix, un triangle d'avertissement ou une prise réseau) qui ouvre À propos ; une icône d'actualisation qui relit le serveur tout de suite ; le réglage `wifi.prefer` (`auto`, `main` ou `backup`) pour choisir le réseau à la main ; un lien plus stable (sans veille de la radio, canal de 20 MHz, le point d'accès le plus fort du nom, attentes croissantes après une coupure et une connexion ouverte avec keep-alive) ; et les chiffres du lien dans À propos et sur l'accès web. Tests hôte ; la radio reste irrégulière sur la carte et ces changements n'y sont pas vérifiés.
* Un téléchargement de mise à jour qui échoue dit pourquoi : quatre raisons du réseau dans les huit langues (connexion impossible, pas de réponse, redirection refusée, un état HTTP) au lieu d'une, un serveur occupé (5xx) est réessayé, et le journal a une ligne par étape (`update: step N, host: ...`) qui ne porte jamais l'adresse signée. Tests hôte ; la première mise à jour par le réseau sur la carte a échoué et sa cause n'est pas confirmée.
* Le PIN est demandé une fois, à l'entrée des Réglages, et reste ouvert 1, 5 (par défaut) ou 60 minutes ; l'export sur la carte microSD peut contenir les mots de passe, toujours chiffrés avec une phrase secrète (`sd.passwords`, désactivé par défaut, HTTPS requis sur l'accès web) ; un réglage Confirmer les trames CAN (désactivé par défaut) laisse le contrôleur CAN acquitter ce qu'il entend, et aucune trame n'est jamais envoyée. Tests hôte, pas essayé sur une carte.
* Ordres parlés (`voice.orders`, éteint par défaut) : un bouton de l'en-tête enregistre un ordre, ARMOR-SERVER le fait mettre par écrit (il faut `ARMOR_PANEL_VOICE=1`) et l'écran n'agit que sur une phrase exacte d'une liste fermée de dix ordres dans les huit langues, gardée dans `main/voice_config.json`. Les ordres affichent des pages, lisent les alarmes ou coupent le son ; aucun ne change quoi que ce soit. Il n'y a pas de mot d'activation : le micro n'enregistre qu'après le toucher. Simulateur et tests hôte seulement, non essayé sur une carte.
* Répétition des alarmes parlées (`sound.repeat`, éteinte par défaut) : tant qu'une alarme d'une batterie ou d'un onduleur dure, elle est redite comme `main/voice_config.json` le fixe (`speak.repeat`, 2 par défaut et 5 au plus), et l'ordre de se taire l'arrête. Les messages parlés sont éteints par défaut. Non essayé sur une carte.
* Mettre un avis de batterie en sourdine depuis l'écran (`alerts.silence`, éteint par défaut) : un bouton sur chaque avis, une question puis le PIN du compte du panneau. L'ordre est envoyé une seule fois, jamais par l'adresse publique, et le serveur applique son propre interrupteur (`ARMOR_PANEL_SILENCE=1`) et ses contrôles de compte, d'origine et de PIN ; l'alarme reste déclenchée et conservée. Non essayé sur une carte.
* Courbes de tout le banc (`view.bank`, éteint par défaut) : les historiques des piles réunis sur l'écran avec la règle d'ARMOR-STUDIO. Non essayé sur une carte.
* Page de l'installation (`view.topology`, éteinte par défaut) : ce qui appartient à quoi dans l'installation d'énergie, en lecture seule, depuis la page du flux d'énergie. Non essayé sur une carte.
* La lecture RS-485 du testeur dit combien de cellules a la batterie (`cell_count`, 15 ou 16 indifféremment) et n'invente rien de ce que la batterie ne dit pas (modèle, fabricant, numéro de série, puce). Tests hôte sur des appareils simulés seulement.
* La page des batteries dit combien de temps il reste à chaque banc (jusqu'à plein en charge, jusqu'à vide en décharge, au courant actuel, avec la règle d'ARMOR-STUDIO) et, quand les cellules sont très écartées, quels module et cellule sont la plus basse et la plus haute. Tests hôte seulement.
* Une mise à jour par Wi-Fi écrit à un rythme réglé : après chaque bloc, la boucle cède le processeur aux autres tâches avec une pause et nourrit le chien de garde (`CONFIG_SOLAR_OTA_PAUSE_MS`, 20 ms par défaut, et `CONFIG_SOLAR_OTA_BLOCK_BYTES`, 4096 par défaut, tous deux dans la configuration de compilation), de même pour une image envoyée depuis la page web ; et la dernière étape, les octets et le nombre de blocs sont gardés dans une mémoire qu'un redémarrage sans coupure de courant n'efface pas, et s'affichent dans À propos et dans l'état web après le redémarrage. Tests hôte seulement, avec un transport lent ou coupé ; non essayé sur une carte, et la cause de la réinitialisation visée est la plus probable d'après le code, pas une cause prouvée.
* La page des batteries dit combien de prises le serveur liste et combien répondent maintenant (« 3 », ou « 2 / 3 » quand une est périmée), comme le haut du menu Batteries d'ARMOR-STUDIO. Tests hôte ; non essayé sur une carte.

## 🔒 Sécurité et protection

| Menace | Défense |
|---|---|
| Quelqu'un devine le PIN | Blocages croissants qui survivent à un redémarrage ; session courte qui s'arrête sans contact |
| Agir sur des données anciennes | Sans réponse récente, l'écran ne fait que lire et ne propose rien |
| La flash est lue | Un PIN court n'y résiste pas : la carte devra chiffrer sa flash ; le serveur décide toujours de chaque ordre |

## 🚀 Démarrage rapide

**Prérequis :** CMake 3.16+, un compilateur C++17 et Python 3.11+.

```powershell
python tools/armor_project_tool.py build-test .  # les tests hôte (CMake et un compilateur C++17)
build/host/solar_sim cell-high                   # une réponse du simulateur
```

## 🧪 Tests

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| Fichier | Ce qu'il couvre |
|---|---|
| `test_solar_data.cpp` | ce qui est lu et ce qui est écarté |
| `test_solar_view.cpp` | données anciennes, niveaux, clignotement |
| `test_pin_gate.cpp` | hachage du PIN, blocages, session |
| `test_write_gate.cpp` | chaque raison qui bloque une opération |
| `test_battery_order.cpp` | l'ordre à une batterie : deux étapes, refus, silences, rien envoyé deux fois |
| `test_plant.cpp` | les six scénarios |
| `test_screen_text.cpp` | chaque texte en huit langues |
| `test_server_link.cpp` | la lecture du serveur : coupures, refus |
| `test_panel.cpp` | réglages, console série, session, contrôle de mise à jour |
| `test_screen_model.cpp` | alarmes listées, chiffres, broches |
| `test_slot_trust.cpp` | quel emplacement peut démarrer |
| `test_flow_model.cpp` | le sens montré de la puissance |
| `test_battery_code.cpp` | le code d'une étiquette de batterie, écrit et lu |
| `test_scan_model.cpp` | ce que dit la vue de scan pour chaque code lu |
| `test_radio_update.cpp` | l'avertissement de la puce radio, la fiche signée de la mise à jour sur la carte microSD, l'offre, la preuve de son image et chaque étape de la mise à jour |
| `test_order_log.cpp` | l'historique des ordres envoyés au serveur, les ordres qui y aboutissent et les valeurs de la session du code depuis le fichier de réglages |
| `test_config_import.cpp` | l'import des réglages exportés sur la carte, réglage par réglage |
| `test_labels.js` | la page des étiquettes : le QR qu'elle dessine et la feuille |
| `test_service_session.cpp` | les phases, questions et réponses de l'assistant de maintenance des batteries |
| `test_remote_and_backup.cpp` | le réseau de secours, l'adresse publique et son mot de passe, le micrologiciel demandé au serveur |
| `test_board_extras.cpp` | la batterie de l'écran, ses sons et le niveau du micro |
| `test_push_gate.cpp` | chaque raison de refuser une image de micrologiciel envoyée |
| `check_font_glyphs.py` | les polices ont chaque caractère |
| `check_simulator.py` | le simulateur respecte les schémas |
| `check_base_copies.py` | les fichiers partagés correspondent à leur source |
| `test_energy_data.cpp` | la page d'énergie : totaux, barres et trous |
| `test_cell_history.cpp` | l'historique de chaque cellule et ses courbes |
| `test_notices_data.cpp` | les avis de batterie du serveur |
| `test_wifi_prefer.cpp` | le choix du réseau Wi-Fi et l'icône d'actualisation |
| `test_service_delivery.cpp` | les ordres du mode service remis au serveur |
| `test_screen_extras.cpp` | l'ordre parlé, la mise en sourdine d'un avis, les courbes du banc et la page de l'installation |
| `test_voice_orders.cpp` | les ordres parlés : grammaire, correspondance et répétitions |
| `test_ota_pacing.cpp` | le rythme d'une mise à jour écrite en flash et la trace de sa dernière étape |

## 🏗️ Compilation et publication

La version publiée contient un fichier par variante (révision de l'écran, dalle et Wi-Fi), compilé dans GitHub Actions, avec son empreinte et sa signature, et une image complète écrite à l'adresse 0 avec `esptool` ; l'image de l'application seule s'écrit en 0x20000 et garde les réglages. **Essayée sur la Guition JC1060P470C avec puce révision 3.2 et nouvelle dalle ; les autres variantes sont compilées mais pas essayées.** Le workflow `Screen pictures (simulator)` dessine les écrans.

## 📂 Structure du dépôt

<p align="center">
  <img src="images/repository-structure.svg" alt="Structure du dépôt de ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

<details>
<summary>Version texte de l'arborescence</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       ce qui est lu du serveur
│   ├── solar_view.hpp       données anciennes, niveaux, clignotement
│   ├── pin_gate.hpp         le PIN de l'écran
│   ├── battery_order.hpp    l'ordre à une batterie
│   ├── write_gate.hpp       quand proposer une opération
│   ├── screen_text.hpp      textes en 8 langues
│   ├── screen_model.hpp     alarmes et chiffres
│   ├── server_link.hpp      lit le serveur
│   ├── history_data.hpp     historique d'une pile du serveur
│   ├── chart_model.hpp      graphiques : échelle, zoom, points
│   ├── web_config.hpp       changements du navigateur
│   ├── panel_*.hpp          réglages, console, session
│   ├── update_policy.hpp    quelle image installer
│   ├── slot_trust.hpp       quel emplacement démarre
│   ├── flow_model.hpp       sens de la puissance
│   ├── device_facts.hpp     ce que l'appareil dit de lui
│   ├── crash_store.hpp      le rapport de plantage gardé
│   ├── board_p4_jc1060.h    broches de la carte
│   ├── json.hpp             de la base de firmware commune
│   ├── hmac_sha256.hpp      de la base de firmware commune
│   ├── tester_eval.hpp      seuils, verdict
│   └── tester_drivers.hpp   lecteurs de protocole
├── main/
│   ├── ui.cpp               les pages solaires
│   ├── diag_ui.cpp          contrôle de la carte
│   ├── board.c              écran, tactile, réseau
│   ├── link.cpp             lit le serveur
│   ├── store.cpp            réglages en flash
│   ├── serial_console.cpp   la console série
│   ├── ota.cpp              mises à jour signées
│   ├── web_panel.cpp        l'accès web
│   ├── emblem.cpp           l'emblème, dessiné
│   ├── motion.cpp           le mouvement à l'écran
│   ├── app_main.cpp         démarrage et journal
│   ├── fonts/               polices de l'écran
│   └── tester_ui.cpp        écran du testeur
├── components/
│   └── fatfs/               FAT avec exFAT actif
├── solar_wifi/
│   └── solar_wifi.c         Wi-Fi par l'ESP32-C6
├── simulator/
│   ├── plant.hpp            six scénarios
│   ├── main.cpp             affiche les réponses
│   ├── screens/             images sur PC
│   └── tester_sim.hpp       appareils simulés
├── tests/                   tests hôte et contrôles de contrat
├── docs/                    conception et sources des figures
├── CMakeLists.txt           projet du firmware
├── sdkconfig.defaults       réglages de build
├── partitions.csv           plan de la flash
├── variants/                autre puce ou dalle
├── panel/                   pages web
├── tools/                   contrôles communs
├── images/                  bannière, images, captures
├── .github/                 workflows et formulaires
├── armor.project.json       manifeste
├── CHANGELOG.md             changements
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          comment contribuer
├── CODE_OF_CONDUCT.md       code de conduite
├── SECURITY.md              signaler une vulnérabilité
└── SUPPORT.md               obtenir de l'aide
```

</details>

## 🗺️ Feuille de route et limites connues

**Limites connues aujourd'hui**

* **Ce qu'il fait**: Montre sur la carte les totaux, les batteries avec leurs cellules et les onduleurs d'ARMOR-SERVER, avec l'aspect de l'appli mobile ; garde ses réglages en flash, rejoint le Wi-Fi (cherche les réseaux alentour), accepte une adresse fixe, affiche l'heure dans le fuseau choisi, s'éteint après un temps, demande un PIN et cherche une fois par jour une mise à jour signée qu'une personne installe d'un toucher. Un testeur de batteries et d'onduleurs (lecture seule, éteint tant que son avertissement n'est pas lu) donne un verdict avec les motifs et les défauts listés par l'appareil, par le RS485 de la carte et, avec une carte d'adaptation, RS232, un UART TTL et CAN ; testé pour l'instant seulement sur des appareils simulés.
* **Ce qu'il ne fait pas**: Envoyer à une batterie un autre ordre qu'effacer ses compteurs (et celui-là n'a jamais été essayé avec du matériel réel), résoudre déjà les problèmes de la radio Wi-Fi ni installer une mise à jour seul.

**Prochainement**

* Essayer sur la carte une mise à jour installée par le réseau.
* Essayer sur la carte la configuration avec le clavier à l'écran.
* Essayer sur la carte l'ordre d'effacement des compteurs, avec un serveur et une batterie.
* La couche carte partagée avec ARMOR-NODE-HMI.
* Essayer le testeur sur de vraies batteries et de vrais onduleurs avec la carte d'adaptation.
* Essayer sur la carte le lecteur d'étiquettes de batterie avec la caméra frontale.
* Imprimer les étiquettes de batterie sur l'imprimante d'étiquettes et les mesurer.
* Essayer sur la carte les sections des réglages, l'import des réglages et la mise à jour de la puce radio.
* Essayer sur la carte les emplacements du micrologiciel et la page de maintenance.
* Essayer sur la carte l'assistant de maintenance avec un vrai groupe de batteries, la feuille imprimée d'étiquettes des emplacements et une image envoyée depuis un ordinateur.
* Essayer sur la carte le détail des alarmes, la page d'énergie, les courbes des cellules, le choix du réseau Wi-Fi et l'icône d'actualisation, et une mise à jour par le réseau de nouveau, maintenant que ses échecs sont expliqués.
* Essayer sur la carte les ordres parlés, les alarmes répétées, la mise en sourdine d'un avis, les courbes du banc et la page de l'installation.

## 🌍 Langues

Le README et les textes existent en anglais, espagnol, français, italien, allemand, chinois, japonais et portugais européen.

## 🔗 Projets liés

**A.R.M.O.R.** (Autonomous Radar & Multimodal Observation Range) est un système de sécurité périmétrique composé de dépôts indépendants. Chacun a sa propre version, ses propres tests et son propre README ; voici la famille :

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - Contrats de messages, validateurs, vecteurs de conformité et types générés
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - Firmware du nœud de terrain pour ESP32-S3 avec trois radars et son propre panneau web
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - Protocoles des onduleurs et batteries solaires et messages d'un nœud passerelle
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - Nœud électrique : compteurs, le message des mesures du réseau et les règles de commutation
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - Nœud et centrale d'alarme : zones, armement, temporisations, sirène et PIN, avec ou sans le serveur
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - Panneau tactile : l'état du système sur un écran mural, armer et acquitter, et la maison de l'assistant vocal
* **ARMOR-NODE-SOLAR-HMI** (ce dépôt) - Écran tactile solaire : les batteries et les onduleurs tels qu'ARMOR-SERVER les connaît (tourne sur sa vraie carte ; la mise à jour par le réseau n'y a pas été essayée)
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - Le réseau local : ses appareils, internet et ce qui change
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - Coordinateur central : télémétrie, alarmes, appareils, relevés solaires et caméras
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - Console web : caméras, radar, alarmes, énergie solaire et concepteur de site 2D/3D
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - Client Android de l'opérateur avec radar 2D/3D en direct
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - Client opérateur iPhone
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - Client montre minimal : avis d'alarme et confirmation d'alarme
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - Politique d'inférence visuelle qui explique ses décisions et n'agit jamais
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - Zones de caméra, masques et règles de détection pour la Jetson Orin NX
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - Intentions vocales hors ligne avec une confirmation impossible à falsifier
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - Boîtiers, électronique et matrice d'acceptation sur banc
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - Déploiement, banc d'essai CM5, sauvegarde et TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - Simulateur de télémétrie hors ligne avec des pannes reproductibles
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - Détecte, installe et met à jour les propres dépôts de l'écosystème
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - Architecture, base de sécurité et matrice des capacités

## 📚 Documentation

* [Conception](docs/DESIGN.md) : les règles et le plan
* [Matrice des capacités : ce qui est prouvé et ce qui ne l'est pas](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [Catalogue des projets : versions et dépendances entre les dépôts](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [Historique des modifications de ce dépôt](CHANGELOG.md)

## 🤝 Contribuer et communauté

* Avant une pull request, lancez `python tools/armor_project_tool.py build-test .` et `python -I tools/armor_ci_validate.py` : les deux doivent réussir. Voir [CONTRIBUTING.md](CONTRIBUTING.md) et le [code de conduite](CODE_OF_CONDUCT.md).
* Le README existe en huit langues et est généré à partir des sources d'ARMOR-DOCS : une modification du texte se fait là-bas.
* Une modification d'un message entre composants commence dans ARMOR-COMMON.
* Ne décrivez pas comme fonctionnant sur une carte ce qui a seulement été compilé.
* Signalez une vulnérabilité en privé : [SECURITY.md](SECURITY.md). Questions, idées et rapports : electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTEUR

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENCE

GPL-3.0-or-later - voir [LICENSE](LICENSE).
