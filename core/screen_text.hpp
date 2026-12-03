// ARMOR-NODE-SOLAR-HMI - the words of the screen, in the eight languages of the ecosystem.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// One table: a key and its eight texts (en, es, de, fr, it, ja, zh, pt). A key without a row is drawn as the key itself, and the tests fail when a row has an empty text, so a text
// can never reach the screen in only some of the languages. The Latin languages are drawn with the Latin font; Japanese and Chinese have a font of their own with only the glyphs
// these texts use (tools/make_fonts.py makes them, tests/check_font_glyphs.py checks that every character of this table and of main/ui.cpp has its glyph).
#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "release_check.hpp"

namespace armor::solarhmi::text {

constexpr std::array<std::string_view, 8> kLanguages{"en", "es", "de", "fr", "it", "ja", "zh", "pt"};

struct Row {
  std::string_view key;
  std::array<std::string_view, 8> text;   // in the order of kLanguages
};

// clang-format off
constexpr Row kRows[] = {
    {"nav_summary", {"Summary", "Resumen", "Übersicht", "Résumé", "Riepilogo", "概要", "概览", "Resumo"}},
    {"nav_batteries", {"Batteries", "Baterías", "Batterien", "Batteries", "Batterie", "電池", "电池", "Baterias"}},
    {"nav_inverters", {"Inverters", "Inversores", "Wechselrichter", "Onduleurs", "Inverter", "インバーター", "逆变器", "Inversores"}},
    {"nav_alarms", {"Alarms", "Alarmas", "Alarme", "Alarmes", "Allarmi", "警報", "警报", "Alarmes"}},
    {"nav_settings", {"Settings", "Ajustes", "Einstellungen", "Réglages", "Impostazioni", "設定", "设置", "Definições"}},
    {"link_online", {"Connected", "Conectado", "Verbunden", "Connecté", "Collegato", "接続中", "已连接", "Ligado"}},
    {"link_stale", {"No answer", "Sin respuesta", "Keine Antwort", "Sans réponse", "Nessuna risposta", "応答なし", "无应答", "Sem resposta"}},
    {"link_never", {"Not set up", "Sin configurar", "Nicht eingerichtet", "Non configuré", "Non configurato", "未設定", "尚未设置", "Por configurar"}},
    {"old_data", {"Old data: read only", "Datos antiguos: solo lectura", "Alte Daten: nur lesen", "Données anciennes : lecture seule", "Dati vecchi: sola lettura", "古いデータ：読み取りのみ", "数据过旧：只读", "Dados antigos: só leitura"}},
    {"waiting", {"Waiting for the server", "Esperando al servidor", "Warten auf den Server", "En attente du serveur", "In attesa del server", "サーバーを待っています", "正在等待服务器", "A aguardar o servidor"}},
    {"no_devices", {"No solar equipment yet", "Aún no hay equipos solares", "Noch keine Solargeräte", "Aucun équipement solaire", "Ancora nessun apparecchio", "太陽光機器はまだありません", "尚无太阳能设备", "Ainda sem equipamentos solares"}},
    {"not_shown", {"Some equipment is not shown", "Algún equipo no se muestra", "Nicht alle Geräte werden angezeigt", "Certains équipements ne sont pas affichés", "Alcuni apparecchi non sono mostrati", "表示されない機器があります", "部分设备未显示", "Alguns equipamentos não são mostrados"}},
    {"soc", {"State of charge", "Estado de carga", "Ladezustand", "État de charge", "Stato di carica", "充電率", "荷电状态", "Estado de carga"}},
    {"solar_power", {"Solar panels", "Paneles solares", "Solarmodule", "Panneaux solaires", "Pannelli solari", "ソーラーパネル", "太阳能板", "Painéis solares"}},
    {"energy_today", {"today", "hoy", "heute", "aujourd'hui", "oggi", "今日", "今天", "hoje"}},
    {"energy_total", {"in all", "en total", "insgesamt", "au total", "in totale", "累計", "累计", "no total"}},
    {"stack_health", {"Health of the stack", "Salud de la pila", "Zustand des Stapels", "Santé de la pile", "Salute del pacco", "スタックの劣化状態", "电池组健康度", "Saúde do conjunto"}},
    {"load_power", {"Consumption", "Consumo", "Verbrauch", "Consommation", "Consumo", "消費", "用电", "Consumo"}},
    {"battery_power", {"Battery", "Batería", "Batterie", "Batterie", "Batteria", "バッテリー", "电池", "Bateria"}},
    {"stored_energy", {"Stored energy", "Energía guardada", "Gespeicherte Energie", "Énergie stockée", "Energia immagazzinata", "蓄電量", "储存电量", "Energia armazenada"}},
    {"charging", {"charging", "cargando", "lädt", "en charge", "in carica", "充電中", "充电中", "a carregar"}},
    {"discharging", {"discharging", "descargando", "entlädt", "en décharge", "in scarica", "放電中", "放电中", "a descarregar"}},
    {"idle", {"idle", "en reposo", "ruht", "au repos", "a riposo", "待機", "静置", "em repouso"}},
    {"stack", {"Stack", "Conjunto", "Stapel", "Pile", "Pacco", "スタック", "电池组", "Conjunto"}},
    {"module", {"Battery", "Batería", "Batterie", "Batterie", "Batteria", "電池", "电池", "Bateria"}},
    {"cells", {"Cells", "Celdas", "Zellen", "Cellules", "Celle", "セル", "电芯", "Células"}},
    {"no_cells", {"This battery does not say its cells", "Esta batería no dice sus celdas", "Diese Batterie meldet keine Zellen", "Cette batterie ne donne pas ses cellules", "Questa batteria non indica le celle", "この電池はセル値を返しません", "该电池未提供电芯数据", "Esta bateria não indica as células"}},
    {"min", {"Min", "Mín", "Min", "Min", "Min", "最小", "最小", "Mín"}},
    {"max", {"Max", "Máx", "Max", "Max", "Max", "最大", "最大", "Máx"}},
    {"spread", {"Spread", "Diferencia", "Differenz", "Écart", "Scarto", "差", "压差", "Diferença"}},
    {"temperature", {"Temperature", "Temperatura", "Temperatur", "Température", "Temperatura", "温度", "温度", "Temperatura"}},
    {"voltage", {"Voltage", "Tensión", "Spannung", "Tension", "Tensione", "電圧", "电压", "Tensão"}},
    {"current", {"Current", "Corriente", "Strom", "Courant", "Corrente", "電流", "电流", "Corrente"}},
    {"level_ok", {"OK", "Bien", "OK", "OK", "OK", "正常", "正常", "Bem"}},
    {"level_warning", {"Warning", "Aviso", "Warnung", "Attention", "Avviso", "注意", "注意", "Aviso"}},
    {"level_alarm", {"Alarm", "Alarma", "Alarm", "Alarme", "Allarme", "警報", "警报", "Alarme"}},
    {"level_fault", {"Fault", "Fallo", "Defekt", "Panne", "Guasto", "故障", "故障", "Avaria"}},
    {"bms_fault", {"Battery electronics fault (BMS)", "Fallo de la electrónica (BMS)", "Fehler der Elektronik (BMS)", "Panne de l'électronique (BMS)", "Guasto dell'elettronica (BMS)", "電池回路の故障 (BMS)", "电池电路故障 (BMS)", "Falha da eletrónica (BMS)"}},
    {"bms_protect", {"The battery protects itself", "La batería se protege", "Die Batterie schützt sich", "La batterie se protège", "La batteria si protegge", "電池が保護動作中", "电池保护中", "A bateria protege-se"}},
    {"bms_notice", {"Battery notice", "Aviso de la batería", "Hinweis der Batterie", "Avis de la batterie", "Avviso della batteria", "電池の注意", "电池提示", "Aviso da bateria"}},
    {"left_out", {"Impossible figures left out", "Cifras imposibles omitidas", "Unmögliche Werte ausgelassen", "Valeurs impossibles ignorées", "Valori impossibili omessi", "あり得ない値を除外", "已略去不可能的数值", "Valores impossíveis omitidos"}},
    {"deduced", {"deduced", "deducido", "abgeleitet", "déduit", "dedotto", "推定", "推断", "deduzido"}},
    {"mode", {"Mode", "Modo", "Betriebsart", "Mode", "Modo", "モード", "模式", "Modo"}},
    {"grid", {"Grid", "Red", "Netz", "Réseau", "Rete", "系統", "电网", "Rede"}},
    {"output", {"Output", "Salida", "Ausgang", "Sortie", "Uscita", "出力", "输出", "Saída"}},
    {"pv", {"Panels", "Paneles", "Module", "Panneaux", "Pannelli", "パネル", "光伏", "Painéis"}},
    {"heatsink", {"Heatsink", "Disipador", "Kühlkörper", "Dissipateur", "Dissipatore", "放熱板", "散热器", "Dissipador"}},
    {"load_percent", {"Load", "Carga", "Last", "Charge", "Carico", "負荷", "负载", "Carga"}},
    {"warnings", {"Warnings", "Avisos", "Warnungen", "Avertissements", "Avvisi", "注意事項", "警告", "Avisos"}},
    {"none", {"None", "Ninguno", "Keine", "Aucun", "Nessuno", "なし", "无", "Nenhum"}},
    {"mode_power_on", {"Starting", "Arrancando", "Startet", "Démarrage", "Avvio", "起動中", "启动中", "A arrancar"}},
    {"mode_standby", {"Standby", "En espera", "Bereitschaft", "Veille", "Attesa", "スタンバイ", "待机", "Em espera"}},
    {"mode_line", {"Grid", "Con red", "Netzbetrieb", "Sur réseau", "Da rete", "系統運転", "市电模式", "Com rede"}},
    {"mode_battery", {"Battery", "Con batería", "Batteriebetrieb", "Sur batterie", "Da batteria", "電池運転", "电池模式", "Com bateria"}},
    {"mode_fault", {"Fault", "Fallo", "Störung", "Défaut", "Guasto", "故障", "故障", "Falha"}},
    {"mode_power_saving", {"Power saving", "Ahorro", "Sparbetrieb", "Économie", "Risparmio", "省電力", "节能", "Poupança"}},
    {"mode_shutdown", {"Off", "Apagado", "Aus", "Arrêté", "Spento", "停止", "已关闭", "Desligado"}},
    {"mode_unknown", {"Unknown", "Desconocido", "Unbekannt", "Inconnu", "Sconosciuto", "不明", "未知", "Desconhecido"}},
    {"cell_high", {"Cell voltage too high", "Tensión de celda alta", "Zellspannung zu hoch", "Tension de cellule trop haute", "Tensione di cella alta", "セル電圧が高すぎます", "电芯电压过高", "Tensão de célula alta"}},
    {"cell_low", {"Cell voltage too low", "Tensión de celda baja", "Zellspannung zu niedrig", "Tension de cellule trop basse", "Tensione di cella bassa", "セル電圧が低すぎます", "电芯电压过低", "Tensão de célula baixa"}},
    {"spread_high", {"Cells out of balance", "Celdas desequilibradas", "Zellen unausgeglichen", "Cellules déséquilibrées", "Celle sbilanciate", "セルの偏り", "电芯不均衡", "Células desequilibradas"}},
    {"temp_out", {"Temperature out of range", "Temperatura fuera de margen", "Temperatur außer Bereich", "Température hors limites", "Temperatura fuori limite", "温度が範囲外", "温度超出范围", "Temperatura fora dos limites"}},
    {"charge_low", {"Low charge", "Carga baja", "Ladung niedrig", "Charge faible", "Carica bassa", "残量低下", "电量低", "Carga baixa"}},
    {"device_old", {"The equipment is silent", "El equipo no responde", "Das Gerät schweigt", "L'équipement ne répond pas", "L'apparecchio tace", "機器の応答がありません", "设备无响应", "O equipamento não responde"}},
    {"battery_alarm", {"The battery reports an alarm", "La batería indica alarma", "Die Batterie meldet Alarm", "La batterie signale une alarme", "La batteria segnala un allarme", "電池が警報を出しています", "电池报告警报", "A bateria indica alarme"}},
    {"module_missing", {"Battery missing", "Falta una batería", "Batterie fehlt", "Batterie absente", "Batteria assente", "電池がありません", "电池缺失", "Falta uma bateria"}},
    {"inverter_warning", {"Inverter warning", "Aviso del inversor", "Warnung des Wechselrichters", "Avertissement onduleur", "Avviso dell'inverter", "インバーターの注意", "逆变器警告", "Aviso do inversor"}},
    {"inverter_fault", {"Inverter fault", "Fallo del inversor", "Störung des Wechselrichters", "Défaut onduleur", "Guasto dell'inverter", "インバーター故障", "逆变器故障", "Falha do inversor"}},
    {"all_quiet", {"All quiet", "Todo en calma", "Alles ruhig", "Tout est calme", "Tutto tranquillo", "異常なし", "一切正常", "Tudo calmo"}},
    {"check", {"Check again", "Verificar", "Neu prüfen", "Vérifier", "Verifica", "再確認", "复查", "Verificar"}},
    {"reset_counters", {"Reset counters", "Borrar contadores", "Zähler löschen", "Effacer les compteurs", "Azzera contatori", "カウンタ消去", "清零计数器", "Apagar contadores"}},
    {"back", {"Back", "Volver", "Zurück", "Retour", "Indietro", "戻る", "返回", "Voltar"}},
    {"pin_title", {"Type the PIN", "Escribe el PIN", "PIN eingeben", "Saisissez le code", "Digita il PIN", "PIN を入力", "请输入 PIN", "Escreva o PIN"}},
    {"pin_wrong", {"The PIN is not right", "El PIN no es correcto", "Die PIN ist falsch", "Le code n'est pas bon", "Il PIN non è corretto", "PIN が違います", "PIN 不正确", "O PIN não está correto"}},
    {"pin_locked", {"Too many wrong tries: wait", "Demasiados intentos: espera", "Zu viele Fehlversuche: warten", "Trop d'essais : patientez", "Troppi tentativi: attendi", "失敗が多いため待機してください", "错误次数过多：请等待", "Demasiadas tentativas: aguarde"}},
    {"ok", {"OK", "Aceptar", "OK", "Valider", "Conferma", "決定", "确定", "Confirmar"}},
    {"clear", {"Clear", "Borrar", "Löschen", "Effacer", "Cancella", "消去", "清除", "Apagar"}},
    {"cancel", {"Cancel", "Cancelar", "Abbrechen", "Annuler", "Annulla", "中止", "取消", "Cancelar"}},
    {"yes", {"Yes", "Sí", "Ja", "Oui", "Sì", "はい", "是", "Sim"}},
    {"no", {"No", "No", "Nein", "Non", "No", "いいえ", "否", "Não"}},
    {"confirm_check", {"Read this battery again?", "¿Volver a leer esta batería?", "Diese Batterie neu lesen?", "Relire cette batterie ?", "Rileggere questa batteria?", "この電池を読み直しますか？", "重新读取此电池？", "Ler outra vez esta bateria?"}},
    {"confirm_reset", {"This erases ALL the counters of this battery. They cannot be brought back.", "Esto borra TODOS los contadores de esta batería. No se pueden recuperar.", "Dies löscht ALLE Zähler dieser Batterie. Sie lassen sich nicht wiederherstellen.", "Ceci efface TOUS les compteurs de cette batterie. Ils ne pourront pas être récupérés.", "Questo cancella TUTTI i contatori della batteria. Non si possono recuperare.", "この電池のすべてのカウンタを消去します。元に戻せません。", "将清除此电池的全部计数器，且无法恢复。", "Isto apaga TODOS os contadores desta bateria. Não podem ser recuperados."}},
    {"block_not_from_screen", {"Not possible from this screen", "No se puede desde esta pantalla", "Von diesem Bildschirm nicht möglich", "Impossible depuis cet écran", "Non possibile da questo schermo", "この画面では実行できません", "无法在本屏幕执行", "Não é possível neste ecrã"}},
    {"block_server_off", {"Battery operations are off in the server", "El servidor no permite operar con baterías", "Batterieaktionen sind im Server aus", "Opérations batterie désactivées sur le serveur", "Operazioni sulle batterie spente nel server", "サーバーで電池操作が無効です", "服务器未开启电池操作", "O servidor não permite operar baterias"}},
    {"block_no_permission", {"This account may not do it", "Esta cuenta no puede hacerlo", "Dieses Konto darf das nicht", "Ce compte n'y est pas autorisé", "Questo account non può farlo", "このアカウントには権限がありません", "此账户无权执行", "Esta conta não pode fazê-lo"}},
    {"block_no_server", {"No fresh answer from the server", "El servidor no responde ahora", "Keine aktuelle Antwort vom Server", "Pas de réponse récente du serveur", "Il server non risponde ora", "サーバーの応答がありません", "服务器暂无最新应答", "O servidor não responde agora"}},
    {"block_old_data", {"The data of this battery is old", "Los datos de esta batería son antiguos", "Die Daten dieser Batterie sind alt", "Les données de cette batterie sont anciennes", "I dati di questa batteria sono vecchi", "この電池のデータは古いです", "此电池数据过旧", "Os dados desta bateria são antigos"}},
    {"block_example", {"This is an example, not a battery", "Es un ejemplo, no una batería", "Ein Beispiel, keine Batterie", "Un exemple, pas une batterie", "È un esempio, non una batteria", "これは見本データです", "这是示例数据", "É um exemplo, não uma bateria"}},
    {"block_no_pin", {"Open with the PIN first", "Abre antes con el PIN", "Zuerst mit PIN öffnen", "Ouvrez d'abord avec le code", "Apri prima con il PIN", "先に PIN で解除してください", "请先输入 PIN", "Abra primeiro com o PIN"}},
    {"order_not_sent", {"Sending orders is not written yet", "El envío de órdenes aún no está escrito", "Befehle senden ist noch nicht programmiert", "L'envoi d'ordres n'est pas encore écrit", "L'invio degli ordini non è ancora scritto", "命令の送信は未実装です", "指令发送尚未实现", "O envio de ordens ainda não está escrito"}},
    {"language", {"Language", "Idioma", "Sprache", "Langue", "Lingua", "言語", "语言", "Idioma"}},
    {"version", {"Version", "Versión", "Version", "Version", "Versione", "バージョン", "版本", "Versão"}},
    {"address", {"Network address", "Dirección de red", "Netzwerkadresse", "Adresse réseau", "Indirizzo di rete", "ネットワークアドレス", "网络地址", "Endereço de rede"}},
    {"no_address", {"No network", "Sin red", "Kein Netzwerk", "Pas de réseau", "Nessuna rete", "ネットワークなし", "无网络", "Sem rede"}},
    {"pin_none", {"No PIN is set: operations stay closed", "No hay PIN: las operaciones quedan cerradas", "Keine PIN gesetzt: Aktionen bleiben gesperrt", "Aucun code : les opérations restent fermées", "Nessun PIN: le operazioni restano chiuse", "PIN 未設定：操作は無効のままです", "未设置 PIN：操作保持关闭", "Sem PIN: as operações ficam fechadas"}},
    {"lock_now", {"Lock", "Bloquear", "Sperren", "Verrouiller", "Blocca", "ロック", "锁定", "Bloquear"}},
    {"diag_title", {"Board check", "Comprobación de la placa", "Platinentest", "Contrôle de la carte", "Controllo della scheda", "基板の確認", "电路板检查", "Verificação da placa"}},
    {"diag_chip", {"Chip", "Chip", "Chip", "Puce", "Chip", "チップ", "芯片", "Chip"}},
    {"diag_memory", {"Memory", "Memoria", "Speicher", "Mémoire", "Memoria", "メモリ", "内存", "Memória"}},
    {"diag_screen", {"Screen", "Pantalla", "Bildschirm", "Écran", "Schermo", "画面", "屏幕", "Ecrã"}},
    {"diag_touch", {"Touch", "Táctil", "Touch", "Tactile", "Tocco", "タッチ", "触摸", "Toque"}},
    {"diag_i2c", {"I2C bus", "Bus I2C", "I2C-Bus", "Bus I2C", "Bus I2C", "I2C バス", "I2C 总线", "Barramento I2C"}},
    {"diag_ethernet", {"Cable network", "Red por cable", "Kabelnetz", "Réseau filaire", "Rete via cavo", "有線ネットワーク", "有线网络", "Rede por cabo"}},
    {"diag_wifi", {"Wi-Fi radio", "Radio Wi-Fi", "WLAN-Funk", "Radio Wi-Fi", "Radio Wi-Fi", "Wi-Fi 無線", "Wi-Fi 无线", "Rádio Wi-Fi"}},
    {"diag_uptime", {"Time on", "Tiempo encendida", "Laufzeit", "Allumée depuis", "Accesa da", "稼働時間", "运行时间", "Tempo ligada"}},
    {"diag_hint", {"Touch each of the four corners. Red, green and blue must show in that order.", "Toca las cuatro esquinas. Deben verse rojo, verde y azul en ese orden.", "Alle vier Ecken berühren. Rot, Grün und Blau müssen in dieser Folge erscheinen.", "Touchez les quatre coins. Rouge, vert et bleu doivent apparaître dans cet ordre.", "Tocca i quattro angoli. Devono vedersi rosso, verde e blu in questo ordine.", "四隅をタッチしてください。赤、緑、青の順に表示されます。", "请触摸四个角。颜色应依次为红、绿、蓝。", "Toque nos quatro cantos. Deve ver vermelho, verde e azul por esta ordem."}},
    {"diag_open", {"Open the solar screen", "Abrir la pantalla solar", "Solarbildschirm öffnen", "Ouvrir l'écran solaire", "Apri lo schermo solare", "太陽光画面を開く", "打开太阳能界面", "Abrir o ecrã solar"}},
    {"diag_button", {"Board check", "Comprobar placa", "Platinentest", "Contrôle carte", "Controllo scheda", "基板の確認", "电路板检查", "Verificar placa"}},
    {"setup_button", {"Set up", "Configurar", "Einrichten", "Configurer", "Configura", "設定する", "进行设置", "Configurar"}},
    {"setup_locked", {"Setup is locked: use the serial console", "Configuración bloqueada: use la consola serie", "Einrichtung gesperrt: serielle Konsole benutzen", "Configuration verrouillée : utilisez la console série", "Configurazione bloccata: usare la console seriale", "設定はロックされています：シリアルコンソールを使用", "设置已锁定：请使用串口控制台", "Configuração bloqueada: use a consola série"}},
    {"host", {"Server", "Servidor", "Server", "Serveur", "Server", "サーバー", "服务器", "Servidor"}},
    {"port", {"Port", "Puerto", "Port", "Port", "Porta", "ポート", "端口", "Porta"}},
    {"tls", {"Encrypted (TLS)", "Cifrado (TLS)", "Verschlüsselt (TLS)", "Chiffré (TLS)", "Cifrato (TLS)", "暗号化 (TLS)", "加密 (TLS)", "Cifrado (TLS)"}},
    {"fingerprint", {"Certificate fingerprint", "Huella del certificado", "Fingerabdruck des Zertifikats", "Empreinte du certificat", "Impronta del certificato", "証明書の指紋", "证书指纹", "Impressão do certificado"}},
    {"user", {"Account", "Cuenta", "Konto", "Compte", "Account", "アカウント", "账户", "Conta"}},
    {"password", {"Password", "Contraseña", "Passwort", "Mot de passe", "Password", "パスワード", "密码", "Palavra-passe"}},
    {"wifi_name", {"Wi-Fi network", "Red Wi-Fi", "WLAN-Netz", "Réseau Wi-Fi", "Rete Wi-Fi", "Wi-Fi ネットワーク", "Wi-Fi 网络", "Rede Wi-Fi"}},
    {"wifi_password", {"Wi-Fi password", "Contraseña del Wi-Fi", "WLAN-Passwort", "Mot de passe Wi-Fi", "Password Wi-Fi", "Wi-Fi パスワード", "Wi-Fi 密码", "Palavra-passe do Wi-Fi"}},
    {"link_switch", {"Read the server", "Leer el servidor", "Server auslesen", "Lire le serveur", "Leggi il server", "サーバーを読み取る", "读取服务器", "Ler o servidor"}},
    {"wifi_switch", {"Use Wi-Fi", "Usar Wi-Fi", "WLAN benutzen", "Utiliser le Wi-Fi", "Usa il Wi-Fi", "Wi-Fi を使う", "使用 Wi-Fi", "Usar Wi-Fi"}},
    {"value_set", {"set", "puesta", "gesetzt", "défini", "impostata", "設定済み", "已设置", "definida"}},
    {"value_on", {"on", "sí", "ein", "oui", "sì", "オン", "开", "ligado"}},
    {"value_off", {"off", "no", "aus", "non", "no", "オフ", "关", "desligado"}},
    {"value_refused", {"That value is not accepted", "Ese valor no se admite", "Dieser Wert wird nicht angenommen", "Cette valeur n'est pas acceptée", "Questo valore non è accettato", "その値は使えません", "该值无法接受", "Esse valor não é aceite"}},
    {"restart_hint", {"Saved at once; server and network apply after a restart", "Se guarda al momento; servidor y red se aplican al reiniciar", "Wird sofort gespeichert; Server und Netz gelten nach einem Neustart", "Enregistré aussitôt ; serveur et réseau au redémarrage", "Salvato subito; server e rete dopo il riavvio", "すぐに保存。サーバーとネットワークは再起動後に反映", "即时保存；服务器和网络重启后生效", "Guardado de imediato; servidor e rede após reiniciar"}},
    {"restart", {"Restart", "Reiniciar", "Neu starten", "Redémarrer", "Riavvia", "再起動", "重启", "Reiniciar"}},
    {"search_networks", {"Search Wi-Fi networks", "Buscar redes Wi-Fi", "WLAN-Netze suchen", "Rechercher des réseaux Wi-Fi", "Cerca reti Wi-Fi", "Wi-Fi ネットワークを検索", "搜索 Wi-Fi 网络", "Procurar redes Wi-Fi"}},
    {"networks_title", {"Choose your Wi-Fi network", "Elige tu red Wi-Fi", "WLAN-Netz wählen", "Choisissez votre réseau Wi-Fi", "Scegli la tua rete Wi-Fi", "Wi-Fi ネットワークを選択", "选择 Wi-Fi 网络", "Escolha a sua rede Wi-Fi"}},
    {"networks_searching", {"Searching for networks...", "Buscando redes...", "Suche nach Netzen...", "Recherche des réseaux...", "Ricerca delle reti...", "ネットワークを検索中...", "正在搜索网络...", "A procurar redes..."}},
    {"networks_none", {"No network found. Search again.", "No se encontró ninguna red. Busca de nuevo.", "Kein Netz gefunden. Erneut suchen.", "Aucun réseau trouvé. Recherchez à nouveau.", "Nessuna rete trovata. Cerca di nuovo.", "ネットワークが見つかりません。もう一度検索してください。", "未找到网络，请重新搜索。", "Nenhuma rede encontrada. Procure de novo."}},
    {"network_secured", {"password", "con clave", "Passwort", "mot de passe", "con password", "パスワード付き", "需要密码", "com palavra-passe"}},
    {"network_open", {"open", "abierta", "offen", "ouverte", "aperta", "オープン", "开放", "aberta"}},
    {"screen_off", {"Screen off after (s)", "Apagar imagen tras (s)", "Bild aus nach (s)", "Écran éteint après (s)", "Schermo spento dopo (s)", "画面オフまで (秒)", "熄屏时间 (秒)", "Desligar ecrã após (s)"}},
    {"update_check", {"Look for updates", "Buscar actualizaciones", "Nach Updates suchen", "Chercher les mises à jour", "Cerca aggiornamenti", "更新を確認", "检查更新", "Procurar atualizações"}},
    {"watchdog_guard", {"Restart if screen freezes", "Reiniciar si la pantalla se congela", "Neustart bei Bildschirmstillstand", "Redémarrer si l'écran se fige", "Riavvia se lo schermo si blocca", "画面が止まったら再起動", "屏幕停止时重启", "Reiniciar se o ecrã bloquear"}},
    {"watchdog_help", {"On by default. On: a frozen screen restarts the board; the Wi-Fi search runs apart.", "Activado por defecto. Activo: una pantalla congelada reinicia la placa; el Wi-Fi se busca aparte.", "Standardmäßig ein. Ein: ein eingefrorener Bildschirm startet die Platine neu; WLAN-Suche getrennt.", "Activé par défaut. Activé : un écran figé redémarre la carte ; recherche Wi-Fi à part.", "Attivo di default. Attivo: uno schermo bloccato riavvia la scheda; ricerca Wi-Fi separata.", "オンの間、画面が止まったとき基板を再起動します。オフにもできます。", "开启时，屏幕停止时会重启电路板；可关闭。", "Ligado por predefinição. Ligado: ecrã bloqueado reinicia a placa; procura de Wi-Fi à parte."}},
    {"rescue_net", {"Rescue network", "Red de rescate", "Rettungsnetz", "Réseau de secours", "Rete di soccorso", "もう一つのWi-Fi", "备用网络", "Rede de recuperação"}},
    {"rescue_help", {"Off by default. On: a fixed address with no answer from the gateway opens a temporary Wi-Fi network; its name and password are on the board check page.", "Apagado por defecto. Activo: una dirección fija sin respuesta de la puerta de enlace abre una red Wi-Fi temporal; su nombre y clave están en la página de comprobación de la placa.", "Standardmäßig aus. Ein: eine feste Adresse ohne Antwort des Gateways öffnet ein temporäres WLAN; Name und Passwort stehen auf der Platinenprüfseite.", "Désactivé par défaut. Activé : une adresse fixe sans réponse de la passerelle ouvre un réseau Wi-Fi temporaire ; son nom et son mot de passe sont sur la page de contrôle de la carte.", "Disattivato di default. Attivo: un indirizzo fisso senza risposta del gateway apre una rete Wi-Fi temporanea; nome e password sono nella pagina di controllo della scheda.", "オフになっています。オンにすると、入力したアドレスでゲートウェイから応答がないとき、Wi-Fiを開きます。ネットワーク名とパスワードは基板チェック画面にあります。", "关闭时不变。开启后，地址有误、网关无应答时，会开启备用 Wi-Fi；名字和密码在电路板检查页面。", "Desligado por predefinição. Ligado: um endereço fixo sem resposta do gateway abre uma rede Wi-Fi temporária; o nome e a palavra-passe estão na página de verificação da placa."}},
    {"splash_type", {"SOLAR TOUCH SCREEN", "PANTALLA SOLAR", "SOLAR-TOUCHSCREEN", "ÉCRAN SOLAIRE", "SCHERMO SOLARE", "ソーラータッチ画面", "太阳能触摸屏", "ECRÃ SOLAR"}},
    {"splash_starting", {"Starting", "Iniciando", "Startet", "Démarrage", "Avvio", "起動中", "启动中", "A iniciar"}},
    {"pin_field", {"PIN", "PIN", "PIN", "PIN", "PIN", "PIN", "PIN", "PIN"}},
    {"sys_button", {"System and time", "Sistema y hora", "System und Zeit", "Système et heure", "Sistema e ora", "システムと時刻", "系统和时间", "Sistema e hora"}},
    {"time_zone", {"Time zone", "Zona horaria", "Zeitzone", "Fuseau horaire", "Fuso orario", "タイムゾーン", "时区", "Fuso horário"}},
    {"time_server", {"Time server (NTP)", "Servidor de hora (NTP)", "Zeitserver (NTP)", "Serveur de temps (NTP)", "Server orario (NTP)", "時刻サーバー (NTP)", "时间服务器 (NTP)", "Servidor de hora (NTP)"}},
    {"tz_title", {"Choose your time zone", "Elige tu zona horaria", "Zeitzone wählen", "Choisissez votre fuseau horaire", "Scegli il tuo fuso orario", "タイムゾーンを選択", "选择时区", "Escolha o seu fuso horário"}},
    {"net_button", {"Network addresses", "Direcciones de red", "Netzwerkadressen", "Adresses réseau", "Indirizzi di rete", "ネットワークアドレス", "网络地址", "Endereços de rede"}},
    {"ip_dhcp", {"Automatic (DHCP)", "Automática (DHCP)", "Automatisch (DHCP)", "Automatique (DHCP)", "Automatico (DHCP)", "自動 (DHCP)", "自动 (DHCP)", "Automático (DHCP)"}},
    {"ip_address", {"IP address", "Dirección IP", "IP-Adresse", "Adresse IP", "Indirizzo IP", "IP アドレス", "IP 地址", "Endereço IP"}},
    {"ip_mask", {"Subnet mask", "Máscara de subred", "Subnetzmaske", "Masque de sous-réseau", "Maschera di sottorete", "サブネットマスク", "子网掩码", "Máscara de sub-rede"}},
    {"ip_gateway", {"Gateway", "Puerta de enlace", "Gateway", "Passerelle", "Gateway", "ゲートウェイ", "网关", "Gateway"}},
    {"ip_dns", {"DNS server", "Servidor DNS", "DNS-Server", "Serveur DNS", "Server DNS", "DNS サーバー", "DNS 服务器", "Servidor DNS"}},
    {"balancing", {"Cells balancing", "Celdas balanceando", "Zellen im Balancing", "Cellules en équilibrage", "Celle in bilanciamento", "バランス中のセル", "均衡中的电芯", "Células a equilibrar"}},
    {"update_available", {"Update available:", "Actualización disponible:", "Update verfügbar:", "Mise à jour disponible :", "Aggiornamento disponibile:", "アップデートがあります：", "有可用更新：", "Atualização disponível:"}},
    {"update_install", {"Install the update", "Instalar la actualización", "Update installieren", "Installer la mise à jour", "Installa l'aggiornamento", "アップデートをインストール", "安装更新", "Instalar a atualização"}},
    {"update_confirm", {"Touch again to install", "Toca otra vez para instalar", "Zum Installieren erneut tippen", "Touchez encore pour installer", "Tocca di nuovo per installare", "もう一度押すとインストール", "再次点按以安装", "Toque outra vez para instalar"}},
    {"update_installing", {"Installing the update: do not switch the screen off.", "Instalando la actualización: no apagues la pantalla.", "Update wird installiert: Bildschirm nicht ausschalten.", "Installation de la mise à jour : n'éteignez pas l'écran.", "Installazione in corso: non spegnere lo schermo.", "アップデートをインストール中：電源を切らないでください。", "正在安装更新：请勿关闭屏幕电源。", "A instalar a atualização: não desligue o ecrã."}},
    {"update_restarting", {"Update installed: restarting.", "Actualización instalada: reiniciando.", "Update installiert: Neustart.", "Mise à jour installée : redémarrage.", "Aggiornamento installato: riavvio.", "アップデート完了：再起動します。", "更新已安装：正在重启。", "Atualização instalada: a reiniciar."}},
    {"update_failed", {"The update was not installed:", "La actualización no se instaló:", "Das Update wurde nicht installiert:", "La mise à jour n'a pas été installée :", "L'aggiornamento non è stato installato:", "アップデートをインストールできませんでした：", "更新未能安装：", "A atualização não foi instalada:"}},
    {"reason_no_answer", {"no answer from GitHub", "GitHub no responde", "keine Antwort von GitHub", "pas de réponse de GitHub", "nessuna risposta da GitHub", "GitHub から応答がありません", "GitHub 无应答", "sem resposta do GitHub"}},
    {"reason_low_memory", {"not enough free memory", "falta memoria libre", "zu wenig freier Speicher", "mémoire libre insuffisante", "memoria libera insufficiente", "メモリ残量が低すぎます", "可用内存过低", "pouca memória livre"}},
    {"reason_hash_missing", {"hash file missing", "falta el archivo del hash", "Hash-Datei fehlt", "fichier du hash absent", "file dell'hash mancante", "ハッシュがありません", "哈希不可用", "falta o ficheiro do hash"}},
    {"reason_sig_missing", {"signature file missing", "falta el archivo de la firma", "Signaturdatei fehlt", "fichier de signature absent", "file della firma mancante", "署名がありません", "签名不可用", "falta o ficheiro da assinatura"}},
    {"reason_image_missing", {"image file missing", "falta el archivo de la imagen", "Image-Datei fehlt", "fichier de l'image absent", "file dell'immagine mancante", "イメージがありません", "镜像不可用", "falta o ficheiro da imagem"}},
    {"reason_no_published_hash", {"hash file unreadable", "archivo del hash ilegible", "Hash-Datei unlesbar", "fichier du hash illisible", "file dell'hash illeggibile", "ハッシュを読めません", "无法读取哈希", "ficheiro do hash ilegível"}},
    {"reason_bad_answer", {"answer not understood", "respuesta ilegible", "Antwort nicht lesbar", "réponse illisible", "risposta illeggibile", "応答を読めません", "无法读取应答", "resposta ilegível"}},
    {"update_look_ok", {"Looked at GitHub {} ago", "Consultó GitHub hace {}", "GitHub vor {} geprüft", "GitHub consulté il y a {}", "GitHub controllato {} fa", "GitHub の確認から {}", "已检查 GitHub：{} 前", "GitHub consultado há {}"}},
    {"update_look_failed", {"Look at GitHub failed {} ago: {}", "La consulta a GitHub falló hace {}: {}", "Prüfung von GitHub vor {} fehlgeschlagen: {}", "La consultation de GitHub a échoué il y a {} : {}", "Controllo di GitHub fallito {} fa: {}", "GitHub の確認から {}：失敗 ({})", "无法检查 GitHub ({} 前)：{}", "A consulta ao GitHub falhou há {}: {}"}},
    {"update_look_never", {"Has not looked at GitHub yet", "Aún no ha consultado GitHub", "GitHub noch nicht geprüft", "GitHub pas encore consulté", "GitHub non ancora controllato", "GitHub をまだ確認していません", "尚未检查 GitHub", "Ainda não consultou o GitHub"}},
    {"balancing_unknown", {"not reported by this battery", "esta batería no lo informa", "diese Batterie meldet es nicht", "cette batterie ne l'indique pas", "questa batteria non lo indica", "この電池は通知しません", "该电池未提供", "esta bateria não o indica"}},
    {"balancing_which", {"the BMS says how many, not which", "el BMS dice cuántas, no cuáles", "das BMS nennt die Anzahl, nicht welche", "le BMS donne le nombre, pas lesquelles", "il BMS dice quante, non quali", "BMS は数のみを通知します", "BMS 只给出数量，不说明是哪几节", "o BMS indica quantas, não quais"}},
    {"capacity", {"Capacity", "Capacidad", "Kapazität", "Capacité", "Capacità", "容量", "容量", "Capacidade"}},
    {"modules", {"Modules", "Módulos", "Module", "Modules", "Moduli", "モジュール", "模块", "Módulos"}},
    {"about_button", {"About", "Acerca de", "Über", "À propos", "Informazioni", "概要", "关于", "Sobre"}},
    {"about_by", {"Made by", "Creado por", "Entwickelt von", "Créé par", "Creato da", "制作", "开发者", "Criado por"}},
    {"about_third", {"Third-party software", "Software de terceros", "Software von Dritten", "Logiciels tiers", "Software di terze parti", "サードパーティ製ソフトウェア", "第三方软件", "Software de terceiros"}},
    {"about_system", {"System and integrity", "Sistema e integridad", "System und Integrität", "Système et intégrité", "Sistema e integrità", "システムと整合性", "系统与完整性", "Sistema e integridade"}},
    {"about_version", {"Version", "Versión", "Version", "Version", "Versione", "バージョン", "版本", "Versão"}},
    {"about_idf", {"ESP-IDF", "ESP-IDF", "ESP-IDF", "ESP-IDF", "ESP-IDF", "ESP-IDF", "ESP-IDF", "ESP-IDF"}},
    {"about_image", {"Image hash", "Hash de la imagen", "Image-Hash", "Empreinte de l'image", "Hash dell'immagine", "イメージのハッシュ", "镜像哈希", "Hash da imagem"}},
    {"about_key", {"Signing key", "Clave de firma", "Signaturschlüssel", "Clé de signature", "Chiave di firma", "署名鍵", "签名密钥", "Chave de assinatura"}},
    {"about_board", {"Board", "Placa", "Platine", "Carte", "Scheda", "ボード", "电路板", "Placa"}},
    {"about_chip", {"Chip", "Chip", "Chip", "Puce", "Chip", "チップ", "芯片", "Chip"}},
    {"about_memory", {"Memory", "Memoria", "Speicher", "Mémoire", "Memoria", "メモリ", "内存", "Memória"}},
    {"about_mac", {"MAC address", "Dirección MAC", "MAC-Adresse", "Adresse MAC", "Indirizzo MAC", "MAC アドレス", "MAC 地址", "Endereço MAC"}},
    {"about_uptime", {"Running for", "Encendida desde hace", "Laufzeit", "En marche depuis", "In funzione da", "稼働時間", "运行时间", "Ligado há"}},
    {"web_button", {"Web access", "Acceso web", "Webzugang", "Accès web", "Accesso web", "Web アクセス", "网页访问", "Acesso web"}},
    {"web_switch", {"Web access (HTTPS)", "Acceso web (HTTPS)", "Webzugang (HTTPS)", "Accès web (HTTPS)", "Accesso web (HTTPS)", "Web アクセス (HTTPS)", "网页访问 (HTTPS)", "Acesso web (HTTPS)"}},
    {"web_sources", {"Allowed addresses", "Direcciones permitidas", "Erlaubte Adressen", "Adresses autorisées", "Indirizzi ammessi", "許可するアドレス", "允许的地址", "Endereços permitidos"}},
    {"web_private", {"Private networks only", "Solo redes privadas", "Nur private Netze", "Réseaux privés seulement", "Solo reti private", "プライベートネットワークのみ", "仅限专用网络", "Apenas redes privadas"}},
    {"web_stopped", {"The web access is not running.", "El acceso web no está en marcha.", "Der Webzugang läuft nicht.", "L'accès web n'est pas en marche.", "L'accesso web non è in funzione.", "Web アクセスは動作していません。", "网页访问未运行。", "O acesso web não está a funcionar."}},
    {"web_fingerprint", {"Certificate fingerprint (SHA-256)", "Huella del certificado (SHA-256)", "Zertifikat-Fingerabdruck (SHA-256)", "Empreinte du certificat (SHA-256)", "Impronta del certificato (SHA-256)", "証明書のフィンガープリント (SHA-256)", "证书指纹 (SHA-256)", "Impressão digital do certificado (SHA-256)"}},
    {"web_hint", {"The screen makes its own certificate, so the browser warns the first time: compare the fingerprint.", "La pantalla crea su propio certificado y el navegador avisa la primera vez: compara la huella.", "Das Zertifikat erzeugt der Bildschirm selbst, der Browser warnt beim ersten Mal: Fingerabdruck vergleichen.", "L'écran crée son certificat, le navigateur avertit la première fois : comparez l'empreinte.", "Lo schermo crea il proprio certificato e il browser avvisa la prima volta: confronta l'impronta.", "証明書は画面が自分で作るため、最初はブラウザーが警告します。フィンガープリントを確認してください。", "证书由屏幕自行生成，浏览器首次会发出警告：请核对指纹。", "O ecrã cria o seu próprio certificado e o navegador avisa na primeira vez: compare a impressão digital."}},
    {"web_user", {"Web user name", "Usuario web", "Web-Benutzername", "Utilisateur web", "Utente web", "Web ユーザー名", "网页用户名", "Utilizador web"}},
    {"web_password", {"Web password", "Contraseña web", "Web-Passwort", "Mot de passe web", "Password web", "Web パスワード", "网页密码", "Palavra-passe web"}},
    {"web_password_rule", {"8 to 64 characters.", "De 8 a 64 caracteres.", "8 bis 64 Zeichen.", "De 8 à 64 caractères.", "Da 8 a 64 caratteri.", "8～64 文字。", "8 到 64 个字符。", "De 8 a 64 caracteres."}},
    {"web_no_user", {"Nobody can sign in yet: set the web user and its password here.", "Aún nadie puede entrar: pon aquí el usuario web y su contraseña.", "Noch kann sich niemand anmelden: hier Benutzer und Passwort festlegen.", "Personne ne peut encore se connecter : définissez ici l'utilisateur et le mot de passe.", "Nessuno può ancora accedere: imposta qui utente e password.", "まだ誰もログインできません。ここでユーザーとパスワードを設定してください。", "目前无人能登录：请在此设置用户名和密码。", "Ainda ninguém pode entrar: defina aqui o utilizador e a palavra-passe."}},
    {"update_download", {"Downloading", "Descargando", "Wird heruntergeladen", "Téléchargement", "Download in corso", "ダウンロード中", "正在下载", "A transferir"}},
    {"update_verify", {"Checking the image", "Comprobando la imagen", "Image wird geprüft", "Vérification de l'image", "Verifica dell'immagine", "イメージを確認中", "正在校验镜像", "A verificar a imagem"}},
    {"update_stalled", {"The update stopped advancing. The screen restarts with the version it had.", "La actualización dejó de avanzar. La pantalla se reinicia con la versión que tenía.", "Das Update kam nicht mehr voran. Der Bildschirm startet mit der bisherigen Version neu.", "La mise à jour n'avançait plus. L'écran redémarre avec la version qu'il avait.", "L'aggiornamento non avanzava più. Lo schermo si riavvia con la versione che aveva.", "アップデートが進まなくなりました。元のバージョンで再起動します。", "更新已停止推进。屏幕将以原版本重启。", "A atualização deixou de avançar. O ecrã reinicia com a versão que tinha."}},
    {"charts", {"Charts", "Gráficas", "Diagramme", "Graphiques", "Grafici", "グラフ", "统计", "Gráficos"}},
    {"chart_power", {"Power", "Potencia", "Leistung", "Puissance", "Potenza", "電力", "电池输出", "Potência"}},
    {"chart_now", {"now", "ahora", "jetzt", "maintenant", "ora", "今", "现在", "agora"}},
    {"range_hours", {"{} h", "{} h", "{} h", "{} h", "{} h", "{}時間", "{}小时", "{} h"}},
    {"last", {"Last", "Último", "Zuletzt", "Dernier", "Ultimo", "最新", "最新", "Último"}},
    {"touch_hint", {"Touch the chart to read a value", "Toca la gráfica para leer un valor", "Diagramm berühren, um einen Wert zu lesen", "Touchez le graphique pour lire une valeur", "Tocca il grafico per leggere un valore", "グラフをタッチすると値を読めます", "点按以读取数值", "Toque no gráfico para ler um valor"}},
    {"history_loading", {"Reading the history...", "Leyendo el histórico...", "Verlauf wird gelesen ...", "Lecture de l'historique...", "Lettura dello storico...", "データを読んでいます...", "正在读取数据...", "A ler o histórico..."}},
    {"history_empty", {"The server has no readings of this battery yet", "El servidor aún no tiene lecturas de esta batería", "Der Server hat noch keine Werte dieser Batterie", "Le serveur n'a pas encore de mesures de cette batterie", "Il server non ha ancora letture di questa batteria", "この電池のデータはまだありません", "尚无该电池的数据", "O servidor ainda não tem leituras desta bateria"}},
    {"history_sign_in", {"Sign-in refused: check the account", "Acceso rechazado: revisa la cuenta", "Anmeldung abgelehnt: Konto prüfen", "Connexion refusée : vérifiez le compte", "Accesso rifiutato: controlla l'account", "アカウントを確認してください", "请检查账户", "Acesso recusado: verifique a conta"}},
    {"history_not_allowed", {"Not allowed: is panel.solar on in the server?", "No permitido: ¿está panel.solar activado en el servidor?", "Nicht erlaubt: ist panel.solar im Server an?", "Non autorisé : panel.solar est-il activé sur le serveur ?", "Non consentito: panel.solar è attivo nel server?", "許可されていません (panel.solar)", "无权访问 (panel.solar)", "Não permitido: panel.solar está ligado no servidor?"}},
    {"history_refused", {"The server did not give the history", "El servidor no dio el histórico", "Der Server lieferte keinen Verlauf", "Le serveur n'a pas donné l'historique", "Il server non ha dato lo storico", "サーバーがデータを返しません", "服务器未返回数据", "O servidor não deu o histórico"}},
    {"details", {"Details", "Detalles", "Details", "Détails", "Dettagli", "状態", "状态", "Detalhes"}},
    {"cycles", {"Cycles", "Ciclos", "Zyklen", "Cycles", "Cicli", "サイクル", "充放电次数", "Ciclos"}},
    {"health", {"Health", "Salud", "Zustand", "Santé", "Salute", "劣化状態", "健康度", "Saúde"}},
    {"counters", {"Counters", "Contadores", "Zähler", "Compteurs", "Contatori", "カウンタ", "计数器", "Contadores"}},
    {"no_counters", {"This battery sends no counters", "Esta batería no envía contadores", "Diese Batterie sendet keine Zähler", "Cette batterie n'envoie pas de compteurs", "Questa batteria non invia contatori", "この電池はカウンタを返しません", "该电池未提供计数器", "Esta bateria não envia contadores"}},
};
// clang-format on

constexpr std::size_t kRowCount = sizeof(kRows) / sizeof(kRows[0]);

// The language the screen draws in: the asked one when it is one of the eight, else English.
inline std::string_view effective_language(std::string_view asked) {
  for (const std::string_view known : kLanguages)
    if (known == asked) return known;
  return kLanguages[0];
}

inline std::string_view word(std::string_view key, std::string_view language) {
  std::size_t column = 0;
  for (std::size_t i = 0; i < kLanguages.size(); ++i)
    if (kLanguages[i] == language) column = i;
  for (const Row& row : kRows)
    if (row.key == key) return row.text[column];
  return key;
}

inline bool known_key(std::string_view key) {
  for (const Row& row : kRows)
    if (row.key == key) return true;
  return false;
}

// A text with "{}" where a value goes, filled in order with the two values given (a "{}" with no value left is dropped).
inline std::string fill(std::string_view text, std::string_view first, std::string_view second = {}) {
  std::string out;
  int used = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '{' && i + 1 < text.size() && text[i + 1] == '}') {
      out += used == 0 ? first : used == 1 ? second : std::string_view{};
      ++used;
      ++i;
    } else {
      out += text[i];
    }
  }
  return out;
}

// The words for a reason an update did not go through ("no_answer"): its text when it has one, else the code as it is (a code a person can still search for).
inline std::string reason_text(std::string_view code, std::string_view language) {
  const std::string key = "reason_" + std::string(code);
  if (known_key(key)) return std::string(word(key, language));
  return std::string(code);
}

// The line of the System page about the last look at GitHub: when it was and, if it failed, why ("Look at GitHub failed 12 min ago: no answer from GitHub").
inline std::string look_sentence(long age_s, std::string_view reason, std::string_view language) {
  switch (release_check::look_line(age_s, reason)) {
    case release_check::LookLine::kNever: return std::string(word("update_look_never", language));
    case release_check::LookLine::kOk: return fill(word("update_look_ok", language), release_check::age_text(age_s));
    case release_check::LookLine::kFailed: return fill(word("update_look_failed", language), release_check::age_text(age_s), reason_text(reason, language));
  }
  return "";
}

}  // namespace armor::solarhmi::text
