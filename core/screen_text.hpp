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

// Each language by its own name, in the order of kLanguages: what every chooser of the screen shows. Drawn with the fonts solar_font_names_* (Latin and the letters of these names).
constexpr std::array<std::string_view, 8> kLanguageNames{"English", "Español", "Deutsch", "Français", "Italiano", "日本語", "中文", "Português"};

// The name of a language; a code that is not known is given back as it is.
constexpr std::string_view language_name(std::string_view code) {
  for (std::size_t i = 0; i < kLanguages.size(); ++i)
    if (kLanguages[i] == code) return kLanguageNames[i];
  return code;
}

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
    {"order_not_sent", {"Not sent. The battery was not changed.", "No se ha enviado. La batería no ha cambiado.", "Nicht gesendet. Die Batterie wurde nicht verändert.", "Non envoyé. La batterie n'a pas été modifiée.", "Non inviato. La batteria non è stata modificata.", "送信していません。電池は変更されていません。", "未发送。电池未改变。", "Não foi enviada. A bateria não mudou."}},
    {"block_switch_off", {"Sending orders is off on this screen", "El envío de órdenes está apagado en esta pantalla", "Befehle senden ist an diesem Bildschirm aus", "L'envoi d'ordres est désactivé sur cet écran", "L'invio di ordini è spento su questo schermo", "この画面では命令の送信がオフです", "本屏幕的指令发送已关闭", "O envio de ordens está desligado neste ecrã"}},
    {"orders_switch", {"Battery orders", "Órdenes a batería", "Batteriebefehle", "Ordres batterie", "Ordini batteria", "電池への命令", "电池指令", "Ordens à bateria"}},
    {"orders_help", {"Off by default. Turned on only here, with the PIN.", "Apagado por defecto. Solo se activa aquí, con el PIN.", "Standardmäßig aus. Nur hier mit PIN einschaltbar.", "Désactivé par défaut. Activable ici seulement, avec le code.", "Spento di default. Si attiva solo qui, con il PIN.", "初期設定はオフ。ここで PIN を使ってのみ有効にできます。", "默认关闭。只能在此处用 PIN 开启。", "Desligado por omissão. Só se liga aqui, com o PIN."}},
    {"orders_need_pin", {"Open with the PIN of the screen first", "Abre antes con el PIN de la pantalla", "Zuerst mit der Bildschirm-PIN öffnen", "Ouvrez d'abord avec le code de l'écran", "Apri prima con il PIN dello schermo", "先に画面の PIN で解除してください", "请先输入屏幕 PIN", "Abra primeiro com o PIN do ecrã"}},
    {"check_reading", {"The screen reads this battery again by itself.", "La pantalla vuelve a leer esta batería sola.", "Der Bildschirm liest diese Batterie selbst neu.", "L'écran relit cette batterie tout seul.", "Lo schermo rilegge da solo questa batteria.", "画面はこの電池を自動で読み直します。", "屏幕会自动重新读取此电池。", "O ecrã volta a ler esta bateria sozinho."}},
    {"order_port", {"Port of the battery on its node (1-10)", "Puerto de la batería en su nodo (1-10)", "Anschluss der Batterie am Knoten (1-10)", "Port de la batterie sur son nœud (1-10)", "Porta della batteria sul nodo (1-10)", "ノード上の電池ポート (1-10)", "电池在节点上的端口 (1-10)", "Porta da bateria no nó (1-10)"}},
    {"order_port_label", {"Port", "Puerto", "Anschluss", "Port", "Porta", "ポート", "端口", "Porta"}},
    {"order_port_bad", {"A port is a number from 1 to 10", "El puerto es un número del 1 al 10", "Der Anschluss ist eine Zahl von 1 bis 10", "Le port est un nombre de 1 à 10", "La porta è un numero da 1 a 10", "ポートは 1 から 10 の数字です", "端口为 1 到 10 的数字", "A porta é um número de 1 a 10"}},
    {"order_serial", {"Serial number of the battery", "Número de serie de la batería", "Seriennummer der Batterie", "Numéro de série de la batterie", "Numero di serie della batteria", "電池のシリアル番号", "电池序列号", "Número de série da bateria"}},
    {"order_serial_again", {"Type the serial number again", "Escribe otra vez el número de serie", "Seriennummer erneut eingeben", "Saisissez à nouveau le numéro de série", "Riscrivi il numero di serie", "シリアル番号をもう一度入力", "再次输入序列号", "Escreva outra vez o número de série"}},
    {"order_account_pin", {"PIN of the panel account in the server", "PIN de la cuenta del panel en el servidor", "PIN des Panel-Kontos im Server", "Code du compte du panneau sur le serveur", "PIN dell'account del pannello sul server", "サーバーのパネル用アカウントの PIN", "服务器上面板账户的 PIN", "PIN da conta do painel no servidor"}},
    {"order_sending", {"Sending...", "Enviando...", "Wird gesendet...", "Envoi...", "Invio...", "送信中...", "正在发送...", "A enviar..."}},
    {"order_waiting_node", {"The server has it. Waiting for the node. Nothing erased yet.", "El servidor la tiene. Esperando al nodo. Aún no se ha borrado nada.", "Der Server hat ihn. Warten auf den Knoten. Noch nichts gelöscht.", "Le serveur l'a. En attente du nœud. Rien n'est encore effacé.", "Il server l'ha ricevuto. In attesa del nodo. Nulla ancora cancellato.", "サーバーが受け付けました。ノードを待っています。まだ消去していません。", "服务器已收到。等待节点。尚未清除任何内容。", "O servidor tem-na. À espera do nó. Ainda nada foi apagado."}},
    {"order_armed", {"The node accepted it. Nothing erased yet: continue to carry it out.", "El nodo la ha aceptado. Aún no se ha borrado nada: continúa para ejecutarla.", "Der Knoten hat ihn angenommen. Noch nichts gelöscht: zum Ausführen fortfahren.", "Le nœud l'a accepté. Rien n'est effacé : continuez pour l'exécuter.", "Il nodo l'ha accettato. Nulla ancora cancellato: continua per eseguirlo.", "ノードが受け付けました。まだ消去していません。実行するには続行します。", "节点已接受。尚未清除：继续以执行。", "O nó aceitou-a. Ainda nada foi apagado: continue para a executar."}},
    {"order_continue", {"Continue", "Continuar", "Fortfahren", "Continuer", "Continua", "続行", "继续", "Continuar"}},
    {"order_sent", {"Sent. Waiting for what the node says.", "Enviada. Esperando lo que diga el nodo.", "Gesendet. Warten auf die Antwort des Knotens.", "Envoyé. En attente de la réponse du nœud.", "Inviato. In attesa della risposta del nodo.", "送信しました。ノードの応答を待っています。", "已发送。等待节点的回复。", "Enviada. À espera do que o nó disser."}},
    {"order_done", {"The node reports it done.", "El nodo informa de que está hecho.", "Der Knoten meldet: ausgeführt.", "Le nœud indique que c'est fait.", "Il nodo riferisce che è fatto.", "ノードは完了を報告しました。", "节点报告已完成。", "O nó informa que está feito."}},
    {"order_partial", {"The node reports it only partly done. Check the battery.", "El nodo informa de que solo se hizo en parte. Revisa la batería.", "Der Knoten meldet: nur teilweise ausgeführt. Batterie prüfen.", "Le nœud indique que ce n'est fait qu'en partie. Vérifiez la batterie.", "Il nodo riferisce che è fatto solo in parte. Controlla la batteria.", "ノードは一部のみ実行と報告しました。電池を確認してください。", "节点报告仅部分完成。请检查电池。", "O nó informa que só foi feito em parte. Verifique a bateria."}},
    {"order_failed", {"The node reports that it failed. Check the battery.", "El nodo informa de que ha fallado. Revisa la batería.", "Der Knoten meldet einen Fehler. Batterie prüfen.", "Le nœud signale un échec. Vérifiez la batterie.", "Il nodo segnala un errore. Controlla la batteria.", "ノードは失敗を報告しました。電池を確認してください。", "节点报告失败。请检查电池。", "O nó informa que falhou. Verifique a bateria."}},
    {"order_refused", {"Refused.", "Rechazada.", "Abgelehnt.", "Refusé.", "Rifiutato.", "拒否されました。", "已被拒绝。", "Recusada."}},
    {"order_unknown", {"Unknown: it may or may not have been done. Check the battery before ordering again.", "Desconocido: puede que se haya hecho o no. Revisa la batería antes de ordenar otra vez.", "Unbekannt: vielleicht ausgeführt, vielleicht nicht. Vor einem neuen Befehl die Batterie prüfen.", "Inconnu : peut-être fait, peut-être pas. Vérifiez la batterie avant un nouvel ordre.", "Sconosciuto: forse eseguito, forse no. Controlla la batteria prima di un nuovo ordine.", "不明：実行されたかどうか分かりません。再度命令する前に電池を確認してください。", "未知：可能已执行，也可能没有。再次下达前请检查电池。", "Desconhecido: pode ter sido feita ou não. Verifique a bateria antes de ordenar outra vez."}},
    {"order_reason", {"Reason", "Motivo", "Grund", "Motif", "Motivo", "理由", "原因", "Motivo"}},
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
    {"web_switch", {"Web access", "Acceso web", "Webzugang", "Accès web", "Accesso web", "Web アクセス", "网页访问", "Acesso web"}},
    {"web_edit", {"Changes from the web", "Cambios desde la web", "Änderungen über das Web", "Changements par le web", "Modifiche dal web", "Web からの変更", "网页设置", "Alterações pela web"}},
    {"brightness", {"Brightness", "Brillo", "Helligkeit", "Luminosité", "Luminosità", "明るさ", "屏幕光度", "Brilho"}},
    {"web_https_memory", {"HTTPS is off: not enough memory. HTTP works.", "HTTPS apagado: no hay memoria. HTTP funciona.", "HTTPS aus: zu wenig Speicher. HTTP läuft.", "HTTPS coupé : mémoire insuffisante. HTTP marche.", "HTTPS spento: poca memoria. HTTP funziona.", "HTTPS は停止：メモリ不足。HTTP は動作中。", "HTTPS 已关闭：内存不足。HTTP 可用。", "HTTPS desligado: sem memória. HTTP funciona."}},
    {"web_https_failed", {"HTTPS could not start. HTTP works.", "HTTPS no pudo arrancar. HTTP funciona.", "HTTPS startet nicht. HTTP läuft.", "HTTPS n'a pas démarré. HTTP marche.", "HTTPS non si è avviato. HTTP funziona.", "HTTPS は使えません。HTTP は動作中。", "HTTPS 无法启动。HTTP 可用。", "HTTPS não arrancou. HTTP funciona."}},
    {"web_http_failed", {"HTTP could not start. HTTPS works.", "HTTP no pudo arrancar. HTTPS funciona.", "HTTP startet nicht. HTTPS läuft.", "HTTP n'a pas démarré. HTTPS marche.", "HTTP non si è avviato. HTTPS funziona.", "HTTP は使えません。HTTPS は動作中。", "HTTP 无法启动。HTTPS 可用。", "HTTP não arrancou. HTTPS funciona."}},
    {"web_no_network", {"Not running: the network did not start.", "No arranca: la red no se inició.", "Läuft nicht: das Netz startete nicht.", "Arrêté : le réseau n'a pas démarré.", "Fermo: la rete non si è avviata.", "停止中：ネットワークがありません。", "未运行：网络未启动。", "Não arranca: a rede não iniciou."}},
    {"web_low_memory", {"Not running: not enough internal memory.", "No arranca: no hay memoria interna.", "Läuft nicht: zu wenig interner Speicher.", "Arrêté : mémoire interne insuffisante.", "Fermo: memoria interna insufficiente.", "停止中：内部メモリが不足しています。", "未运行：内部内存不足。", "Não arranca: falta memória interna."}},
    {"web_no_certificate", {"Not running: no certificate could be made.", "No arranca: no se pudo crear el certificado.", "Läuft nicht: kein Zertifikat erzeugt.", "Arrêté : certificat impossible à créer.", "Fermo: certificato non creato.", "停止中：証明書がありません。", "未运行：没有证书。", "Não arranca: sem certificado."}},
    {"web_server_failed", {"Not running: the server could not start.", "No arranca: el servidor no pudo iniciarse.", "Läuft nicht: der Server startet nicht.", "Arrêté : le serveur n'a pas démarré.", "Fermo: il server non si è avviato.", "停止中：サーバーが使えません。", "未运行：服务器无法启动。", "Não arranca: o servidor não iniciou."}},
    {"web_sources", {"Allowed addresses", "Direcciones permitidas", "Erlaubte Adressen", "Adresses autorisées", "Indirizzi ammessi", "許可するアドレス", "允许的地址", "Endereços permitidos"}},
    {"web_private", {"Private networks only", "Solo redes privadas", "Nur private Netze", "Réseaux privés seulement", "Solo reti private", "プライベートネットワークのみ", "仅限专用网络", "Apenas redes privadas"}},
    {"web_stopped", {"The web access is not running.", "El acceso web no está en marcha.", "Der Webzugang läuft nicht.", "L'accès web n'est pas en marche.", "L'accesso web non è in funzione.", "Web アクセスは動作していません。", "网页访问未运行。", "O acesso web não está a funcionar."}},
    {"web_fingerprint", {"Certificate fingerprint (SHA-256)", "Huella del certificado (SHA-256)", "Zertifikat-Fingerabdruck (SHA-256)", "Empreinte du certificat (SHA-256)", "Impronta del certificato (SHA-256)", "証明書のフィンガープリント (SHA-256)", "证书指纹 (SHA-256)", "Impressão digital do certificado (SHA-256)"}},
    {"web_hint", {"The screen makes its own certificate, so the browser warns the first time: compare the fingerprint.", "La pantalla crea su propio certificado y el navegador avisa la primera vez: compara la huella.", "Das Zertifikat erzeugt der Bildschirm selbst, der Browser warnt beim ersten Mal: Fingerabdruck vergleichen.", "L'écran crée son certificat, le navigateur avertit la première fois : comparez l'empreinte.", "Lo schermo crea il proprio certificato e il browser avvisa la prima volta: confronta l'impronta.", "証明書は画面が自分で作るため、最初はブラウザーが警告します。フィンガープリントを確認してください。", "证书由屏幕自行生成，浏览器首次会发出警告：请核对指纹。", "O ecrã cria o seu próprio certificado e o navegador avisa na primeira vez: compare a impressão digital."}},
    {"choice_never", {"Never", "Nunca", "Nie", "Jamais", "Mai", "なし", "关", "Nunca"}},
    {"choice_other", {"Other...", "Otro...", "Andere...", "Autre...", "Altro...", "その他...", "其他...", "Outro..."}},
    {"web_user", {"Web user name", "Usuario web", "Web-Benutzername", "Utilisateur web", "Utente web", "Web ユーザー名", "网页用户名", "Utilizador web"}},
    {"web_password", {"Web password", "Contraseña web", "Web-Passwort", "Mot de passe web", "Password web", "Web パスワード", "网页密码", "Palavra-passe web"}},
    {"web_password_rule", {"8 to 64 characters.", "De 8 a 64 caracteres.", "8 bis 64 Zeichen.", "De 8 à 64 caractères.", "Da 8 a 64 caratteri.", "8～64 文字。", "8 到 64 个字符。", "De 8 a 64 caracteres."}},
    {"web_no_user", {"Nobody can sign in yet: set the web user and its password here.", "Aún nadie puede entrar: pon aquí el usuario web y su contraseña.", "Noch kann sich niemand anmelden: hier Benutzer und Passwort festlegen.", "Personne ne peut encore se connecter : définissez ici l'utilisateur et le mot de passe.", "Nessuno può ancora accedere: imposta qui utente e password.", "まだ誰もログインできません。ここでユーザーとパスワードを設定してください。", "目前无人能登录：请在此设置用户名和密码。", "Ainda ninguém pode entrar: defina aqui o utilizador e a palavra-passe."}},
    {"update_download", {"Downloading", "Descargando", "Wird heruntergeladen", "Téléchargement", "Download in corso", "ダウンロード中", "正在下载", "A transferir"}},
    {"update_verify", {"Checking the image", "Comprobando la imagen", "Image wird geprüft", "Vérification de l'image", "Verifica dell'immagine", "イメージを確認中", "正在校验镜像", "A verificar a imagem"}},
    {"update_stalled", {"The update stopped advancing. The screen restarts with the version it had.", "La actualización dejó de avanzar. La pantalla se reinicia con la versión que tenía.", "Das Update kam nicht mehr voran. Der Bildschirm startet mit der bisherigen Version neu.", "La mise à jour n'avançait plus. L'écran redémarre avec la version qu'il avait.", "L'aggiornamento non avanzava più. Lo schermo si riavvia con la versione che aveva.", "アップデートが進まなくなりました。元のバージョンで再起動します。", "更新已停止推进。屏幕将以原版本重启。", "A atualização deixou de avançar. O ecrã reinicia com a versão que tinha."}},
    {"tester_entry", {"Battery and inverter checker", "Comprobador de baterías e inversores", "Batterie- und Wechselrichter-Prüfer", "Testeur de batteries et d'onduleurs", "Verificatore di batterie e inverter", "電池とインバーターのチェッカー", "电池与逆变器检测器", "Verificador de baterias e inversores"}},
    {"tester_title_battery", {"Battery check", "Comprobación de batería", "Batterieprüfung", "Contrôle de batterie", "Controllo della batteria", "電池の検査", "电池检测", "Verificação da bateria"}},
    {"tester_title_inverter", {"Inverter check", "Comprobación de inversor", "Wechselrichterprüfung", "Contrôle d'onduleur", "Controllo dell'inverter", "インバーターの検査", "逆变器检测", "Verificação do inversor"}},
    {"tester_warning_title", {"Electrical warning", "Aviso eléctrico", "Elektrische Warnung", "Avertissement électrique", "Avviso elettrico", "電気に関する警告", "电气警告", "Aviso elétrico"}},
    {"tester_warning", {"Read only. The ports are 3.3 V and are not isolated unless the adapter board is. Never connect a high-voltage battery directly. Use the adapter board with isolation.", "Solo lectura. Los puertos son de 3,3 V y no están aislados salvo que lo esté la placa de adaptación. Nunca conecte directamente una batería de alto voltaje. Use la placa de adaptación con aislamiento.", "Nur Lesen. Die Anschlüsse haben 3,3 V und sind nicht isoliert, außer die Adapterplatine ist es. Niemals eine Hochvoltbatterie direkt anschließen. Die isolierte Adapterplatine verwenden.", "Lecture seule. Les ports sont en 3,3 V et ne sont pas isolés, sauf si la carte d'adaptation l'est. Ne jamais brancher directement une batterie haute tension. Utiliser la carte d'adaptation isolée.", "Sola lettura. Le porte sono a 3,3 V e non sono isolate, salvo che lo sia la scheda di adattamento. Non collegare mai direttamente una batteria ad alta tensione. Usare la scheda di adattamento isolata.", "読み取り専用です。ポートは3.3 Vで、変換基板が絶縁していない限り絶縁されていません。高電圧の電池を直接つながないでください。絶縁した変換基板を使ってください。", "只读。端口为3.3 V，除非转接板有隔离，否则没有隔离。切勿直接连接高压电池。请使用带隔离的转接板。", "Só leitura. As portas são de 3,3 V e não estão isoladas, a menos que a placa de adaptação o esteja. Nunca ligue diretamente uma bateria de alta tensão. Use a placa de adaptação com isolamento."}},
    {"tester_arm", {"I understand, switch on", "Entendido, activar", "Verstanden, einschalten", "Compris, activer", "Capito, attivare", "了解、オンにする", "已了解，启用", "Entendido, ativar"}},
    {"tester_kind_battery", {"Batteries", "Baterías", "Batterien", "Batteries", "Batterie", "電池", "电池", "Baterias"}},
    {"tester_kind_inverter", {"Inverters", "Inversores", "Wechselrichter", "Onduleurs", "Inverter", "インバーター", "逆变器", "Inversores"}},
    {"tester_port", {"Port", "Puerto", "Anschluss", "Port", "Porta", "ポート", "端口", "Porta"}},
    {"tester_protocol", {"Protocol", "Protocolo", "Protokoll", "Protocole", "Protocollo", "プロトコル", "协议", "Protocolo"}},
    {"tester_address", {"Address", "Dirección", "Adresse", "Adresse", "Indirizzo", "アドレス", "地址", "Endereço"}},
    {"tester_start", {"Check", "Comprobar", "Prüfen", "Contrôler", "Controllare", "検査する", "开始检测", "Verificar"}},
    {"tester_stop", {"Stop", "Parar", "Stopp", "Arrêter", "Fermare", "停止", "停止", "Parar"}},
    {"tester_report", {"Report", "Informe", "Bericht", "Rapport", "Rapporto", "レポート", "报告", "Relatório"}},
    {"tester_save", {"Save report", "Guardar informe", "Bericht speichern", "Enregistrer le rapport", "Salva il rapporto", "レポートを保存", "保存报告", "Guardar relatório"}},
    {"tester_saved", {"Report saved", "Informe guardado", "Bericht gespeichert", "Rapport enregistré", "Rapporto salvato", "レポートを保存しました", "报告已保存", "Relatório guardado"}},
    {"tester_simulated", {"Simulation: this port needs the adapter board", "Simulación: este puerto necesita la placa de adaptación", "Simulation: dieser Anschluss braucht die Adapterplatine", "Simulation : ce port nécessite la carte d'adaptation", "Simulazione: questa porta richiede la scheda di adattamento", "シミュレーション：このポートには変換基板が必要です", "模拟：此端口需要转接板", "Simulação: esta porta precisa da placa de adaptação"}},
    {"tester_status_idle", {"Ready", "Listo", "Bereit", "Prêt", "Pronto", "待機中", "就绪", "Pronto"}},
    {"tester_status_reading", {"Reading", "Leyendo", "Lesen", "Lecture", "Lettura", "読み取り中", "读取中", "A ler"}},
    {"tester_status_done", {"Done", "Terminado", "Fertig", "Terminé", "Terminato", "完了", "完成", "Concluído"}},
    {"tester_status_failed", {"Failed", "Fallido", "Fehlgeschlagen", "Échec", "Non riuscito", "失敗", "失败", "Falhou"}},
    {"tester_asked", {"Requests", "Peticiones", "Anfragen", "Requêtes", "Richieste", "要求", "请求", "Pedidos"}},
    {"tester_attempt", {"Attempt", "Intento", "Versuch", "Essai", "Tentativo", "試行", "尝试", "Tentativa"}},
    {"tester_help", {"Pick the type, the port and the protocol, then Check. It only reads: no command that writes or controls is ever sent.", "Elija el tipo, el puerto y el protocolo y pulse Comprobar. Solo lee: nunca se envía una orden que escriba o controle.", "Typ, Anschluss und Protokoll wählen, dann Prüfen. Es wird nur gelesen: nie ein schreibender oder steuernder Befehl gesendet.", "Choisir le type, le port et le protocole, puis Contrôler. Lecture seule : aucune commande d'écriture ou de contrôle n'est envoyée.", "Scegliere tipo, porta e protocollo, poi Controllare. Si legge soltanto: non viene mai inviato un comando di scrittura o controllo.", "種類、ポート、プロトコルを選んで検査します。読み取りのみで、書き込みや制御の命令は送りません。", "选择类型、端口和协议后开始检测。只读取，不会发送写入或控制命令。", "Escolha o tipo, a porta e o protocolo e prima Verificar. Só lê: nunca é enviada uma ordem que escreva ou controle."}},
    {"tester_err_not_armed", {"Not switched on", "No activado", "Nicht eingeschaltet", "Non activé", "Non attivato", "オンになっていません", "未启用", "Não ativado"}},
    {"tester_err_unknown_protocol", {"Unknown protocol", "Protocolo desconocido", "Unbekanntes Protokoll", "Protocole inconnu", "Protocollo sconosciuto", "不明なプロトコル", "未知协议", "Protocolo desconhecido"}},
    {"tester_err_port_unavailable", {"The port is not available", "El puerto no está disponible", "Der Anschluss ist nicht verfügbar", "Le port n'est pas disponible", "La porta non è disponibile", "ポートが使えません", "端口不可用", "A porta não está disponível"}},
    {"tester_err_refused_by_gate", {"Refused: not a reading command", "Rechazado: no es una orden de lectura", "Abgelehnt: kein Lesebefehl", "Refusé : ce n'est pas une commande de lecture", "Rifiutato: non è un comando di lettura", "拒否：読み取りの命令ではありません", "已拒绝：不是读取命令", "Recusado: não é uma ordem de leitura"}},
    {"tester_err_write_failed", {"Could not write to the port", "No se pudo escribir en el puerto", "Schreiben auf den Anschluss fehlgeschlagen", "Écriture sur le port impossible", "Scrittura sulla porta non riuscita", "ポートに書き込めません", "无法写入端口", "Não foi possível escrever na porta"}},
    {"tester_err_total_timeout", {"Out of time", "Se acabó el tiempo", "Zeit abgelaufen", "Temps écoulé", "Tempo scaduto", "時間切れ", "超时", "Tempo esgotado"}},
    {"tester_err_timeout", {"No answer", "Sin respuesta", "Keine Antwort", "Sans réponse", "Nessuna risposta", "応答なし", "无应答", "Sem resposta"}},
    {"tester_err_crc", {"Damaged answer (check failed)", "Respuesta dañada (fallo de verificación)", "Beschädigte Antwort (Prüfsumme falsch)", "Réponse endommagée (contrôle échoué)", "Risposta danneggiata (controllo fallito)", "応答が壊れています（検査に失敗）", "应答已损坏（校验失败）", "Resposta danificada (falha de verificação)"}},
    {"tester_err_nak", {"The unit refused the question", "La unidad rechazó la pregunta", "Das Gerät lehnte die Frage ab", "L'appareil a refusé la question", "L'unità ha rifiutato la domanda", "機器が要求を拒否しました", "设备拒绝了请求", "A unidade recusou a pergunta"}},
    {"tester_err_format", {"The answer is not what was expected", "La respuesta no es la esperada", "Die Antwort ist nicht die erwartete", "La réponse n'est pas celle attendue", "La risposta non è quella attesa", "応答が想定と違います", "应答与预期不符", "A resposta não é a esperada"}},
    {"tester_err_no_reading", {"Nothing could be read", "No se pudo leer nada", "Es konnte nichts gelesen werden", "Rien n'a pu être lu", "Non è stato possibile leggere nulla", "何も読み取れませんでした", "未能读取任何内容", "Não foi possível ler nada"}},
    {"tester_err_no_frames", {"Nothing heard on the bus", "No se oyó nada en el bus", "Nichts auf dem Bus gehört", "Rien entendu sur le bus", "Nulla sentito sul bus", "バスで何も聞こえません", "总线上没有数据", "Nada ouvido no barramento"}},
    {"tester_err_failed", {"The check failed", "La comprobación falló", "Die Prüfung ist fehlgeschlagen", "Le contrôle a échoué", "Il controllo è fallito", "検査に失敗しました", "检测失败", "A verificação falhou"}},
    {"vd_good", {"GOOD", "BUENA", "GUT", "BONNE", "BUONA", "良好", "良好", "BOA"}},
    {"vd_doubtful", {"DOUBTFUL", "DUDOSA", "FRAGLICH", "DOUTEUSE", "DUBBIA", "要注意", "存疑", "DUVIDOSA"}},
    {"vd_bad", {"BAD", "MALA", "SCHLECHT", "MAUVAISE", "CATTIVA", "不良", "不良", "MÁ"}},
    {"rp_when", {"When", "Cuándo", "Wann", "Quand", "Quando", "日時", "时间", "Quando"}},
    {"rp_protocol", {"Protocol", "Protocolo", "Protokoll", "Protocole", "Protocollo", "プロトコル", "协议", "Protocolo"}},
    {"rp_verdict", {"Verdict", "Veredicto", "Urteil", "Verdict", "Verdetto", "判定", "结论", "Veredicto"}},
    {"rp_model", {"Model", "Modelo", "Modell", "Modèle", "Modello", "型式", "型号", "Modelo"}},
    {"rp_serial", {"Serial number", "Número de serie", "Seriennummer", "Numéro de série", "Numero di serie", "製造番号", "序列号", "Número de série"}},
    {"rp_firmware", {"Firmware", "Firmware", "Firmware", "Firmware", "Firmware", "ファームウェア", "固件", "Firmware"}},
    {"rp_soh", {"Health (SOH)", "Salud (SOH)", "Zustand (SOH)", "Santé (SOH)", "Salute (SOH)", "劣化状態（SOH）", "健康度（SOH）", "Saúde (SOH)"}},
    {"rp_capacity", {"Capacity (learned / rated)", "Capacidad (aprendida / nominal)", "Kapazität (gelernt / Nenn)", "Capacité (apprise / nominale)", "Capacità (appresa / nominale)", "容量（学習値／定格）", "容量（学习值/额定）", "Capacidade (aprendida / nominal)"}},
    {"rp_cycles", {"Cycles", "Ciclos", "Zyklen", "Cycles", "Cicli", "サイクル数", "循环次数", "Ciclos"}},
    {"rp_cells", {"Cells", "Celdas", "Zellen", "Cellules", "Celle", "セル数", "电芯数", "Células"}},
    {"rp_reasons", {"Reasons", "Motivos", "Gründe", "Motifs", "Motivi", "理由", "原因", "Motivos"}},
    {"rp_none", {"Nothing found", "Nada que señalar", "Nichts gefunden", "Rien à signaler", "Nulla da segnalare", "問題は見つかりません", "未发现问题", "Nada a assinalar"}},
    {"rp_fault_log", {"Last log entry", "Último registro", "Letzter Eintrag", "Dernière entrée du journal", "Ultima voce del registro", "最後の記録", "最近一条记录", "Último registo"}},
    {"rp_mode", {"Mode", "Modo", "Modus", "Mode", "Modalità", "モード", "模式", "Modo"}},
    {"rp_grid", {"Grid", "Red eléctrica", "Netz", "Réseau", "Rete", "系統", "电网", "Rede elétrica"}},
    {"rp_output", {"Output", "Salida", "Ausgang", "Sortie", "Uscita", "出力", "输出", "Saída"}},
    {"rp_load", {"Load", "Carga", "Last", "Charge", "Carico", "負荷", "负载", "Carga"}},
    {"rp_pv", {"Solar panels", "Paneles solares", "Solarmodule", "Panneaux solaires", "Pannelli solari", "ソーラーパネル", "太阳能板", "Painéis solares"}},
    {"rp_battery", {"Battery", "Batería", "Batterie", "Batterie", "Batteria", "バッテリー", "电池", "Bateria"}},
    {"rs_no_data", {"Not enough data to judge", "Datos insuficientes para juzgar", "Zu wenig Daten für ein Urteil", "Données insuffisantes pour juger", "Dati insufficienti per giudicare", "判定に必要なデータが足りません", "数据不足，无法判断", "Dados insuficientes para avaliar"}},
    {"rs_cell_low", {"Lowest cell voltage", "Tensión de celda más baja", "Niedrigste Zellspannung", "Tension de cellule la plus basse", "Tensione di cella più bassa", "最低セル電圧", "最低电芯电压", "Tensão de célula mais baixa"}},
    {"rs_cell_high", {"Highest cell voltage", "Tensión de celda más alta", "Höchste Zellspannung", "Tension de cellule la plus haute", "Tensione di cella più alta", "最高セル電圧", "最高电芯电压", "Tensão de célula mais alta"}},
    {"rs_cell_spread", {"Difference between cells", "Diferencia entre celdas", "Unterschied zwischen den Zellen", "Écart entre cellules", "Differenza tra le celle", "セル間の差", "电芯之间的压差", "Diferença entre células"}},
    {"rs_cells_missing", {"Cells read (of those expected)", "Celdas leídas (de las esperadas)", "Gelesene Zellen (von den erwarteten)", "Cellules lues (sur celles attendues)", "Celle lette (su quelle attese)", "読めたセル数（想定数）", "读到的电芯数（应有）", "Células lidas (das esperadas)"}},
    {"rs_cell_unread", {"A cell reads 0 V", "Una celda lee 0 V", "Eine Zelle liest 0 V", "Une cellule lit 0 V", "Una cella legge 0 V", "0 Vのセルがあります", "有电芯读数为0 V", "Uma célula lê 0 V"}},
    {"rs_soh_low", {"Health the battery reports", "Salud que informa la batería", "Vom Akku gemeldeter Zustand", "Santé indiquée par la batterie", "Salute indicata dalla batteria", "電池が報告する劣化状態", "电池自报的健康度", "Saúde que a bateria indica"}},
    {"rs_capacity_low", {"Capacity against the rated one", "Capacidad frente a la nominal", "Kapazität gegenüber Nennwert", "Capacité par rapport à la nominale", "Capacità rispetto alla nominale", "定格に対する容量", "容量与额定值之比", "Capacidade face à nominal"}},
    {"rs_cycles_high", {"Charge cycles", "Ciclos de carga", "Ladezyklen", "Cycles de charge", "Cicli di carica", "充電サイクル数", "充电循环次数", "Ciclos de carga"}},
    {"rs_history_events", {"Protections counted in its life", "Protecciones contadas en su vida", "Im Leben gezählte Schutzfälle", "Protections comptées dans sa vie", "Protezioni contate nella sua vita", "これまでに記録された保護動作", "累计保护次数", "Proteções contadas na sua vida"}},
    {"rs_temp_high", {"Highest temperature", "Temperatura más alta", "Höchste Temperatur", "Température la plus haute", "Temperatura più alta", "最高温度", "最高温度", "Temperatura mais alta"}},
    {"rs_temp_low", {"Lowest temperature (charging)", "Temperatura más baja (cargando)", "Niedrigste Temperatur (beim Laden)", "Température la plus basse (en charge)", "Temperatura più bassa (in carica)", "最低温度（充電中）", "最低温度（充电时）", "Temperatura mais baixa (a carregar)"}},
    {"rs_temp_spread", {"Temperature difference", "Diferencia de temperatura", "Temperaturunterschied", "Écart de température", "Differenza di temperatura", "温度差", "温差", "Diferença de temperatura"}},
    {"rs_mos_temp_high", {"Switch (MOSFET) temperature", "Temperatura del interruptor (MOSFET)", "Temperatur des Schalters (MOSFET)", "Température de l'interrupteur (MOSFET)", "Temperatura dell'interruttore (MOSFET)", "スイッチ（MOSFET）の温度", "开关（MOSFET）温度", "Temperatura do interruptor (MOSFET)"}},
    {"rs_resistance_high", {"Internal resistance per cell", "Resistencia interna por celda", "Innenwiderstand je Zelle", "Résistance interne par cellule", "Resistenza interna per cella", "セルあたりの内部抵抗", "单个电芯内阻", "Resistência interna por célula"}},
    {"rs_switch_open", {"A switch is open with no fault told", "Un interruptor abierto sin fallo indicado", "Ein Schalter ist offen, ohne gemeldeten Fehler", "Un interrupteur est ouvert sans défaut indiqué", "Un interruttore è aperto senza guasto indicato", "異常の報告なしにスイッチが開いています", "开关断开但未报告故障", "Um interruptor aberto sem falha indicada"}},
    {"rs_faults_unknown", {"This protocol gives no fault list", "Este protocolo no da lista de fallos", "Dieses Protokoll liefert keine Fehlerliste", "Ce protocole ne donne pas de liste de défauts", "Questo protocollo non fornisce un elenco di guasti", "このプロトコルは故障一覧を出しません", "此协议不提供故障列表", "Este protocolo não dá lista de falhas"}},
    {"rs_grid_voltage", {"Grid voltage", "Tensión de red", "Netzspannung", "Tension du réseau", "Tensione di rete", "系統電圧", "电网电压", "Tensão da rede"}},
    {"rs_grid_frequency", {"Grid frequency", "Frecuencia de red", "Netzfrequenz", "Fréquence du réseau", "Frequenza di rete", "系統周波数", "电网频率", "Frequência da rede"}},
    {"rs_output_voltage", {"Output voltage off its nominal (%)", "Tensión de salida fuera de la nominal (%)", "Ausgangsspannung neben Nennwert (%)", "Tension de sortie hors nominale (%)", "Tensione di uscita fuori dal nominale (%)", "出力電圧の定格からのずれ（%）", "输出电压偏离额定值（%）", "Tensão de saída fora da nominal (%)"}},
    {"rs_load_high", {"Load", "Carga", "Last", "Charge", "Carico", "負荷", "负载", "Carga"}},
    {"rs_battery_voltage_low", {"Battery voltage low", "Tensión de batería baja", "Batteriespannung niedrig", "Tension de batterie basse", "Tensione della batteria bassa", "電池電圧が低い", "电池电压低", "Tensão da bateria baixa"}},
    {"rs_battery_voltage_high", {"Battery voltage high", "Tensión de batería alta", "Batteriespannung hoch", "Tension de batterie haute", "Tensione della batteria alta", "電池電圧が高い", "电池电压高", "Tensão da bateria alta"}},
    {"rs_mode_fault", {"The inverter says it is in fault", "El inversor dice que está en fallo", "Der Wechselrichter meldet einen Fehler", "L'onduleur indique qu'il est en défaut", "L'inverter dichiara di essere in guasto", "インバーターが故障を報告しています", "逆变器报告处于故障状态", "O inversor diz que está em falha"}},
    {"ft_cell_over_voltage", {"Cell over-voltage", "Sobretensión de celda", "Zellen-Überspannung", "Surtension de cellule", "Sovratensione di cella", "セル電圧が高すぎる", "电芯电压过高", "Sobretensão da célula"}},
    {"ft_cell_under_voltage", {"Cell under-voltage", "Subtensión de celda", "Zellen-Unterspannung", "Sous-tension de cellule", "Sottotensione di cella", "セル電圧が低すぎる", "电芯电压过低", "Subtensão da célula"}},
    {"ft_pack_over_voltage", {"Pack over-voltage", "Sobretensión del pack", "Überspannung der Batterie", "Surtension de la batterie", "Sovratensione della batteria", "電池電圧が高すぎる", "电池电压过高", "Sobretensão da bateria"}},
    {"ft_pack_under_voltage", {"Pack under-voltage", "Subtensión del pack", "Unterspannung der Batterie", "Sous-tension de la batterie", "Sottotensione della batteria", "電池電圧が低すぎる", "电池电压过低", "Subtensão da bateria"}},
    {"ft_charge_over_current", {"Charge over-current", "Sobrecorriente de carga", "Ladestrom zu hoch", "Surintensité de charge", "Sovracorrente in carica", "充電電流が大きすぎる", "充电电流过大", "Sobrecorrente de carga"}},
    {"ft_discharge_over_current", {"Discharge over-current", "Sobrecorriente de descarga", "Entladestrom zu hoch", "Surintensité de décharge", "Sovracorrente in scarica", "放電電流が大きすぎる", "放电电流过大", "Sobrecorrente de descarga"}},
    {"ft_short_circuit", {"Short circuit", "Cortocircuito", "Kurzschluss", "Court-circuit", "Cortocircuito", "短絡", "短路", "Curto-circuito"}},
    {"ft_charge_over_temp", {"Over-temperature while charging", "Temperatura alta al cargar", "Übertemperatur beim Laden", "Température élevée en charge", "Temperatura alta in carica", "充電中の温度が高すぎる", "充电时温度过高", "Temperatura alta ao carregar"}},
    {"ft_charge_under_temp", {"Under-temperature while charging", "Temperatura baja al cargar", "Untertemperatur beim Laden", "Température basse en charge", "Temperatura bassa in carica", "充電中の温度が低すぎる", "充电时温度过低", "Temperatura baixa ao carregar"}},
    {"ft_discharge_over_temp", {"Over-temperature while discharging", "Temperatura alta al descargar", "Übertemperatur beim Entladen", "Température élevée en décharge", "Temperatura alta in scarica", "放電中の温度が高すぎる", "放电时温度过高", "Temperatura alta ao descarregar"}},
    {"ft_discharge_under_temp", {"Under-temperature while discharging", "Temperatura baja al descargar", "Untertemperatur beim Entladen", "Température basse en décharge", "Temperatura bassa in scarica", "放電中の温度が低すぎる", "放电时温度过低", "Temperatura baixa ao descarregar"}},
    {"ft_mos_over_temp", {"Switch (MOSFET) over-temperature", "Temperatura alta del interruptor (MOSFET)", "Übertemperatur des Schalters (MOSFET)", "Surchauffe de l'interrupteur (MOSFET)", "Temperatura alta dell'interruttore (MOSFET)", "スイッチ（MOSFET）の温度が高すぎる", "开关（MOSFET）温度过高", "Temperatura alta do interruptor (MOSFET)"}},
    {"ft_mos_fault", {"Switch (MOSFET) fault", "Fallo del interruptor (MOSFET)", "Fehler des Schalters (MOSFET)", "Défaut de l'interrupteur (MOSFET)", "Guasto dell'interruttore (MOSFET)", "スイッチ（MOSFET）の故障", "开关（MOSFET）故障", "Falha do interruptor (MOSFET)"}},
    {"ft_sensor_fault", {"Sensor fault", "Fallo de sensor", "Sensorfehler", "Défaut de capteur", "Guasto del sensore", "センサーの故障", "传感器故障", "Falha de sensor"}},
    {"ft_afe_fault", {"Measuring chip (AFE) fault", "Fallo del chip de medida (AFE)", "Fehler des Messchips (AFE)", "Défaut de la puce de mesure (AFE)", "Guasto del chip di misura (AFE)", "測定チップ（AFE）の故障", "采集芯片（AFE）故障", "Falha do chip de medida (AFE)"}},
    {"ft_comm_fault", {"Communication fault", "Fallo de comunicación", "Kommunikationsfehler", "Défaut de communication", "Guasto di comunicazione", "通信の故障", "通信故障", "Falha de comunicação"}},
    {"ft_cell_diff_high", {"Difference between cells too large", "Diferencia entre celdas demasiado grande", "Zellunterschied zu groß", "Écart entre cellules trop grand", "Differenza tra le celle troppo grande", "セル間の差が大きすぎる", "电芯压差过大", "Diferença entre células demasiado grande"}},
    {"ft_soc_low", {"Charge level low", "Nivel de carga bajo", "Ladezustand niedrig", "Niveau de charge bas", "Livello di carica basso", "充電率が低い", "电量低", "Nível de carga baixo"}},
    {"ft_eeprom_fault", {"Memory (EEPROM) fault", "Fallo de memoria (EEPROM)", "Speicherfehler (EEPROM)", "Défaut de mémoire (EEPROM)", "Guasto della memoria (EEPROM)", "メモリー（EEPROM）の故障", "存储器（EEPROM）故障", "Falha de memória (EEPROM)"}},
    {"ft_balance_fault", {"Balancing fault", "Fallo de equilibrado", "Fehler beim Ausgleich", "Défaut d'équilibrage", "Guasto del bilanciamento", "バランス調整の故障", "均衡故障", "Falha de equilíbrio"}},
    {"ft_grid_loss", {"Grid lost", "Red eléctrica perdida", "Netz ausgefallen", "Réseau perdu", "Rete assente", "系統の停電", "电网掉电", "Rede elétrica perdida"}},
    {"ft_grid_voltage_range", {"Grid voltage out of range", "Tensión de red fuera de rango", "Netzspannung außerhalb des Bereichs", "Tension du réseau hors plage", "Tensione di rete fuori intervallo", "系統電圧が範囲外", "电网电压超出范围", "Tensão da rede fora de gama"}},
    {"ft_grid_frequency_range", {"Grid frequency out of range", "Frecuencia de red fuera de rango", "Netzfrequenz außerhalb des Bereichs", "Fréquence du réseau hors plage", "Frequenza di rete fuori intervallo", "系統周波数が範囲外", "电网频率超出范围", "Frequência da rede fora de gama"}},
    {"ft_pv_loss", {"Solar input lost or low", "Entrada solar perdida o baja", "Solareingang verloren oder niedrig", "Entrée solaire perdue ou faible", "Ingresso solare perso o basso", "太陽光の入力がないか低い", "光伏输入丢失或偏低", "Entrada solar perdida ou baixa"}},
    {"ft_pv_voltage_high", {"Solar voltage too high", "Tensión solar demasiado alta", "Solarspannung zu hoch", "Tension solaire trop élevée", "Tensione solare troppo alta", "太陽光の電圧が高すぎる", "光伏电压过高", "Tensão solar demasiado alta"}},
    {"ft_bus_voltage", {"Internal bus voltage fault", "Fallo de tensión del bus interno", "Fehler der internen Busspannung", "Défaut de tension du bus interne", "Guasto della tensione del bus interno", "内部バス電圧の故障", "内部母线电压故障", "Falha da tensão do barramento interno"}},
    {"ft_inverter_fault", {"Inverter fault", "Fallo del inversor", "Wechselrichterfehler", "Défaut de l'onduleur", "Guasto dell'inverter", "インバーターの故障", "逆变器故障", "Falha do inversor"}},
    {"ft_over_temperature", {"Over-temperature", "Sobretemperatura", "Übertemperatur", "Surchauffe", "Sovratemperatura", "温度が高すぎる", "温度过高", "Sobretemperatura"}},
    {"ft_fan_locked", {"Fan blocked", "Ventilador bloqueado", "Lüfter blockiert", "Ventilateur bloqué", "Ventola bloccata", "ファンが止まっている", "风扇卡住", "Ventoinha bloqueada"}},
    {"ft_overload", {"Overload", "Sobrecarga", "Überlast", "Surcharge", "Sovraccarico", "過負荷", "过载", "Sobrecarga"}},
    {"ft_battery_low", {"Battery low", "Batería baja", "Batterie schwach", "Batterie faible", "Batteria scarica", "電池残量が少ない", "电池电量低", "Bateria fraca"}},
    {"ft_battery_open", {"Battery not connected", "Batería no conectada", "Batterie nicht angeschlossen", "Batterie non connectée", "Batteria non collegata", "電池がつながっていない", "电池未连接", "Bateria não ligada"}},
    {"ft_battery_voltage_high", {"Battery voltage too high", "Tensión de batería demasiado alta", "Batteriespannung zu hoch", "Tension de batterie trop élevée", "Tensione della batteria troppo alta", "電池電圧が高すぎる", "电池电压过高", "Tensão da bateria demasiado alta"}},
    {"ft_current_sensor", {"Current sensor fault", "Fallo del sensor de corriente", "Fehler des Stromsensors", "Défaut du capteur de courant", "Guasto del sensore di corrente", "電流センサーの故障", "电流传感器故障", "Falha do sensor de corrente"}},
    {"ft_parallel_fault", {"Parallel operation fault", "Fallo en funcionamiento paralelo", "Fehler im Parallelbetrieb", "Défaut en fonctionnement parallèle", "Guasto nel funzionamento in parallelo", "並列運転の故障", "并机运行故障", "Falha em funcionamento paralelo"}},
    {"ft_other", {"Other fault (see the code)", "Otro fallo (vea el código)", "Anderer Fehler (siehe Code)", "Autre défaut (voir le code)", "Altro guasto (vedere il codice)", "その他の故障（コード参照）", "其他故障（见代码）", "Outra falha (veja o código)"}},
    {"rp_faults", {"Faults the unit lists", "Fallos que lista la unidad", "Vom Gerät gemeldete Fehler", "Défauts listés par l'appareil", "Guasti elencati dall'unità", "機器が報告する故障", "设备列出的故障", "Falhas que a unidade lista"}},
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
    {"tester_entry_battery", {"Battery and BMS checker", "Comprobador de baterías y BMS", "Batterie- und BMS-Prüfer", "Testeur de batteries et BMS", "Verificatore di batterie e BMS", "電池と BMS のチェッカー", "电池与 BMS 检测器", "Verificador de baterias e BMS"}},
    {"tester_entry_inverter", {"Inverter checker", "Comprobador de inversores", "Wechselrichter-Prüfer", "Testeur d'onduleurs", "Verificatore di inverter", "インバーターのチェッカー", "逆变器检测器", "Verificador de inversores"}},
    {"tester_brand", {"Make and model", "Marca y modelo", "Marke und Modell", "Marque et modèle", "Marca e modello", "メーカーと型式", "品牌与型号", "Marca e modelo"}},
    {"tester_make", {"Make", "Marca", "Marke", "Marque", "Marca", "メーカー", "品牌", "Marca"}},
    {"tester_model", {"Model", "Modelo", "Modell", "Modèle", "Modello", "型式", "型号", "Modelo"}},
    {"tester_speed", {"Speed", "Velocidad", "Tempo (Baud)", "Vitesse", "Velocità", "ボーレート", "bit/s", "Velocidade"}},
    {"tester_needs_adapter", {"This port needs the adapter board", "Este puerto necesita la placa de adaptación", "Dieser Anschluss braucht die Adapterplatine", "Ce port nécessite la carte d'adaptation", "Questa porta richiede la scheda di adattamento", "このポートには変換基板が必要です", "此端口需要转接板", "Esta porta precisa da placa de adaptação"}},
    {"tester_community", {"(?) Community description: not verified", "(?) Descripción comunitaria: no verificada", "(?) Beschreibung aus der Community: nicht geprüft", "(?) Description communautaire : non vérifiée", "(?) Descrizione della comunità: non verificata", "(?) メーカー以外の記録：未確認", "(?) 社区资料：未经验证", "(?) Descrição da comunidade: não verificada"}},
    {"tester_documented", {"From documents or captures: not tried on a unit", "De documentos o capturas: sin probar en un equipo", "Aus Dokumenten oder Mitschnitten: an keinem Gerät erprobt", "D'après documents ou captures : non essayé sur un appareil", "Da documenti o catture: non provato su un apparecchio", "文書や記録が元：実機では未確認", "来自文档或抓包：未在实物上试过", "De documentos ou capturas: não experimentado num aparelho"}},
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
