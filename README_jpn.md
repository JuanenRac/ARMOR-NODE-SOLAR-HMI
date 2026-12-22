<!-- =============================================================================
ARMOR-NODE-SOLAR-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/ARMOR_BANNER.svg" alt="ARMOR-NODE-SOLAR-HMI banner" width="100%">
</p>

# 🔋 ARMOR-NODE-SOLAR-HMI

<p align="center">
  <a href="README.md">🇺🇸 English</a> |
  <a href="README_spa.md">🇪🇸 Español</a> |
  <a href="README_fra.md">🇫🇷 Français</a> |
  <a href="README_ita.md">🇮🇹 Italiano</a> |
  <a href="README_deu.md">🇩🇪 Deutsch</a> |
  <a href="README_zho.md">🇨🇳 简体中文</a> |
  🇯🇵 <b>日本語</b> |
  <a href="README_por.md">🇵🇹 Português</a>
</p>

### 家のエネルギー画面：バッテリースタック、セル、インバーターを ARMOR-SERVER が把握している通りに表示する 7 インチタッチ画面

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Language">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-54%20host%20programs-2ea44f.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.3.5-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Maturity">
</p>

---

**正直さのチェック - 今日動いているもの:** 画面は実機（Guition JC1060P470C、ESP32-P4 と ESP32-C6）で動作します。ケーブルまたは Wi-Fi で ARMOR-SERVER にサインインし、合計、セル付きのバッテリー、インバーターを表示します。設定、時計、PIN、更新確認は画面上で行います。ロジックと画面はコンピュータでもテストしています（ホストプログラム 54 本）。**既知の制限：Wi-Fi の無線は不安定で、更新はまだ基板に導入しておらず、バッテリーへの唯一の命令（カウンタ消去、初期設定はオフ）はテスト用の代役でのみ実行しており、基板・サーバー・電池では一度も実行していません。**

---

## 📋 ひと目で

| | |
|---|---|
| バージョン | `0.3.5` |
| 成熟度 | 機能する |
| 役割 | A.R.M.O.R. の太陽光タッチ画面（ファミリー：Clients、親：ARMOR-SERVER） |
| 技術 | C++17 のコアとシミュレータ、CMake、Python の検査 |
| テスト | ホストプログラム 54 本 |
| 基板 | Guition JC1060P470C（ESP32-P4 と ESP32-C6、7 インチ 1024 x 600）。基板上で動作、Wi-Fi には既知の制限あり |
| 動作環境 | CMake、C++17 コンパイラ、Python 3.11+ を備えた PC |
| 実機で | 動作中：画面、サーバー接続、設定、更新確認 |
| ライセンス | GPL-3.0-or-later |

**移動先：** [概要](#-概要) · [アーキテクチャ](#-アーキテクチャ) · [機能](#-機能) · [セキュリティ](#-セキュリティと安全) · [クイックスタート](#-クイックスタート) · [テスト](#-テスト) · [構成](#-リポジトリの構成) · [関連](#-関連プロジェクト)

## 🚦 プロジェクトの状況

各行はこのリポジトリの一部分で、信号は今日どこまで進んでいるかを示します。計画ではなく、リポジトリが示せるもの（テスト、ビルド、実行）に基づいて書かれています。

🟢 完了・検証済み · 🟡 動作する（既知の制限あり） · 🟠 一部のみ、または未検証 · 🔴 未実装または動作しない

| 領域 | 状態 | ここでの意味 |
|---|---|---|
| ソフトウェア | 🟡 | 画面、サーバー接続、設定、時計、PIN、更新確認は基板上で動作。Wi-Fi には既知の制限があります。 |
| テスト | 🟡 | ホストプログラムと ARMOR-COMMON に対する 2 つの検査。基板は手作業で確認。 |
| インターフェース | 🟡 | 画面は実機パネルとコンピュータ上のシミュレータで描画。見た目はスマホアプリに合わせています。 アラームの詳細、エネルギーページ、セルのグラフはシミュレータで描画しコンピュータで試験済み。基板では未試験。 |
| ハードウェア | 🟡 | Guition JC1060P470C（チップ リビジョン 3.2、新パネル）で動作。Wi-Fi の無線は不安定です。 |
| セキュリティ | 🟠 | PIN と封印された設定は基板で使用中。署名付き更新はコンピュータでのみ確認。第三者レビューなし。 |
| アップデート | 🟠 | 新バージョンの毎日の確認とタッチでのインストールは実装済み。署名済みイメージは公開済みですが、更新はまだ基板に導入していません。 ダウンロードの失敗は理由を表示します（接続できない、応答なし、リダイレクト拒否、HTTP ステータス）。基板での最初のネットワーク更新は失敗しており、原因は未確認です。 |
| 連携 | 🟡 | 基板から ARMOR-SERVER にサインインし、ケーブルまたは Wi-Fi で太陽光機器を読み取ります。 |
| ドキュメント | 🟡 | 8 言語の README と設計メモ。 |

## 🎯 概要

* 設備のエネルギー面（合計、バッテリースタック、セル、インバーター）を表示します。
* すべてネットワーク経由でサーバーから読み取り、シリアルやバッテリーへの配線はありません。
* データが古いときは読み取り専用になり、そのことを表示します。

## 🧩 A.R.M.O.R. での役割

[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) が機器を読み取り、[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) がその内容を保持してすべての命令を判断し、この画面が表示します。[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) はシステム全体のパネルで、こちらはエネルギー専用です。

## 🏛️ アーキテクチャ

<p align="center">
  <img src="images/architecture.svg" alt="ARMOR-NODE-SOLAR-HMI の構成：シミュレータ、テスト済みコア、サーバー" width="100%">
</p>

## 🖼️ スクリーンショット

テストベンチで架空のサンプルデータを使って撮影したもので、実際の設備は接続されていません。

<p align="center">
  <img src="images/screenshots/summary.png" alt="概要" width="100%">
</p>

<p align="center"><em>概要：パネル、バッテリー、消費を実際の電力の向きに動く線で結びます。</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="電力の流れ" width="100%">
</p>

<p align="center"><em>電力の流れ：パネル、系統、インバーター、家、バッテリー。</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="バッテリー" width="100%">
</p>

<p align="center"><em>バッテリー：スタックと各バッテリー。</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="バッテリー詳細" width="100%">
</p>

<p align="center"><em>バッテリー詳細：各セル、温度、警告。</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="インバーター" width="100%">
</p>

<p align="center"><em>インバーター：系統、出力、パネル、バッテリー、負荷。</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="警報" width="100%">
</p>

<p align="center"><em>警報：確認が必要な項目をアイコンと言葉で示します。</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="設定" width="100%">
</p>

<p align="center"><em>設定：画面の状態と 6 つのセクション。どれもワンタッチで開きます。</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="更新" width="100%">
</p>

<p align="center"><em>更新：この画面、2 つのファームウェアスロット、無線チップ ESP32-C6。</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="システム" width="100%">
</p>

<p align="center"><em>システム：PIN、基板の確認、障害報告、再起動、初期化、ログ、このソフトについて。</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="このアプリについて" width="100%">
</p>

<p align="center"><em>このアプリについて：ファミリーの新しいエンブレム。</em></p>

## ✨ 機能

* 欠けている値やあり得ない値は表示せず、ゼロにもしません。
* セル、モジュール、スタックにはアイコンと言葉付きのレベルがあり、点滅するのは警報のみで毎秒 2 回までです。
* PIN はソルト付きハッシュで保存し、ロックは次第に長くなり、セッションは短時間です。
* バッテリー操作は、サーバーが許可し、データが新しく、PIN が開かれ、本人が確認した場合のみ提示します。
* 送れる命令は 1 つだけです：電池のカウンタ消去。初期設定はオフで、画面で PIN を使ってのみ有効にできます。サーバーの保護はすべて維持され、ポート、シリアル番号、アカウントの PIN を 2 段階で入力します。画面は送信、受付、拒否、未送信、不明を表示し、命令を再送しません。
* 機器の製造元と、電池が伝える内容を注意・保護・回路故障の 3 段階で表示します。回路故障は点滅しない赤です。
* 6 つのシナリオを持つシミュレータ。メッセージスキーマと照合します。
* 1024 x 600 の画面を 8 言語で表示。ファームウェアと同じコードをコンピュータ上で描画します。
* 初日用の基板確認画面：チップ、メモリ、パネル、タッチ、I2C、有線ネットワーク、カラーバーと四隅。
* 画面の Web ページ（初期状態はオフ）：同じ数値を表示し、2 つ目のスイッチを入れるとブラウザーから画面を設定できます。画面にはアドレス、または応答しない理由が表示されます。
* ファームウェアの 2 つのスロットを手動で扱えます（画面、Web、コンソール）。もう一方は証明されたイメージのときだけ起動し、失敗した起動は元に戻ります。PC で試験済み、基板では未試験。
* PIN の内側の保守ページ：基板の数値、障害報告、パスワードを隠したログ、初期化。シミュレータで描画、基板では未試験。
* 概要と電力の流れのページで電力の動きが見えます。設定 `screen.animations` で動きをすべて止められます。
* 起動画面、このアプリについて、Web アクセスに、図形で描いた共通のエンブレム。
* 各インバーターは系統と出力の電圧と周波数、太陽光入力（1 または 2）ごとの値と合計と当日の発電量、家が系統・太陽光・バッテリーのどれから給電されているか、設定された出力の優先順位を表示します。表示のみ。シミュレータで描画。
* 作り物の値を使うデモモード。すべてのページに DEMO と表示します。
* Web ページの microSD カードのファイル管理（初期設定はオフ）。基板では未試験。
* microSD カードのファイルから機器のファームウェアを準備できます（サイズ、SHA-256、説明、バッテリーやインバーターごとの確認）。どの機器にも何も送りません。太陽光入力が 2 つのインバーターには入力ごとのグラフがあります。シミュレータと PC の試験のみ。
* 設定は 6 つのセクション（ネットワーク、画面、機器、microSD、更新、システム）に整理され、どれも 2 タッチ以内で開け、先頭に画面の状態カードがあります。シミュレータで描画、基板では未試験。
* 無線チップ（ESP32-C6）を、画面と Web アクセスのバージョン情報に表示します（チップ、ファームウェア、`esp_hosted` のバージョン、リンク、Wi-Fi）。画面または Web アクセスから更新でき、新しいイメージは、ファームウェアの鍵で署名したカードとともに microSD カードに置き、署名が正しくない場合やバージョンがチップのものより新しくない場合は何も提案せず、サイズ、ハッシュ、チップ、バージョンを確認するまで何も送りません。基板の無線チップは `esp_hosted` 3.1.0 で動作しており、バージョン情報で確認できます。画面からの更新はコンピュータでのみ試験済みです。
* microSD カードにエクスポートした設定は、画面または Web アクセスから取り込めます。各設定を変更前と変更後で示し、2 回目のタッチの後にのみすべてを適用します。コンピュータで試験済み、基板では未試験。
* Web アクセスからのバッテリーラベル：ラベルのページに画面が把握しているバッテリーを一覧し、203 dpi のサーマルラベルプリンタ向けに、50 x 50 mm のラベル 6 枚を載せた 150 x 100 mm のシートを印刷します。各ラベルには、ページ自身がライブラリなしで描く QR `ARMOR-BAT:<ブランド>:<シリアル>` が付きます。コンピュータで試験済み、ラベルプリンタでの印刷は未実施。
* ラベルの QR でバッテリーを探す：前面カメラ（OV02C10）はビルドが要求しない限りオフです（`SOLAR_CAMERA`、既定ではオフ）。要求されて応答する場合、スキャンボタンで、ラベルのバッテリーのページを開きます。この画面が表示しないバッテリーのラベル、または ARMOR のバッテリーラベルではないコードの場合は、その旨を表示します。カメラはビューを開いている間だけ動作し、60 秒後に停止します。基板では未試験。
* モジュールがどのセルをバランスしているかを示す行は、セルの数値の下に専用の行を持ち、最低セルと最高セルに重ならなくなりました。
* スロット用のもう一つのバッテリーラベル：50 x 50 mm のラベル 6 枚のシートで、それぞれに QR `ARMOR-SLOT:<ノード>:<デバイス>:<方向>` と、横にノード、グループ、ポート、アドレスを文字で表示。Web アクセスのラベルページが作成します。PC で試験済み、ラベルプリンターでの印刷はまだです。
* バッテリー保守アシスタント（設定 `service.local`、既定はオフ）：モジュールを一時的または恒久的に外す、交換する、追加する手順を一歩ずつ案内します。各バッテリーをコードで識別し、電圧差が 500 mV を超えたときは警告するだけで、1 時間ごとに画面でお知らせし、再起動後も同じ手順に戻ります。指示は最大 32 件のトレイで ARMOR-SERVER の `POST /api/v1/panel/solar/service` を待ちます（このルートは現在あります）。画面は 1 件ずつ順番に、家または VPN からのみ引き渡します。サーバーがない、サインインしていない、またはオプション `solar.service` がオフのときは待機し、5 分後もサーバーが拒否する命令は破棄されます。引き渡しはコンピュータでのみ試験済み。シミュレータで描画、PC で試験済み、基板では未試験。
* 保護されたルート `POST /api/v1/update/push` が、コンピューターから送られた新しいファームウェアイメージを受け取ります。既定はオフ（設定 `web.push`）。アカウントとパスワードを求め、リリース鍵で署名され、動作中より新しいイメージだけを受け付け、もう一方のスロットを起動し、起動しなければ元に戻します。PC で試験済み、基板では未試験。
* 予備の Wi-Fi、自宅のアドレスが応答しないときだけ使う任意の公開 HTTPS アドレス、同じ署名確認を行う ARMOR サーバーや microSD カードからの更新、電圧から読む画面の電池、スピーカーの警告音、マイクのレベル確認。PC でのみ試験し、基板では未試験です。
* 時計表示、新しい版を探すボタン、架空の機器を使うデモでの 2 つの診断、microSD への設定保存（パスワードは有効にした場合のみ、暗号化して保存）。Web アクセスはエネルギーの流れと履歴グラフも表示します。パソコン上で試験しました。
* 診断用アダプター基板（JP1 ヘッダー）: RS232 TX GPIO2 / RX GPIO3（MAX3232）、TTL UART TX GPIO4 / RX GPIO5、CAN TX GPIO32 / RX GPIO33（TJA1057、120 Ω 固定）。RS485 は J4（GPIO26 / GPIO27）。CAN はフレーム確認応答を有効にしない限り受信のみで、フレームは送信しません。基板では未確認です。
* Web アクセスには、部屋の向こうからでも読める時計表示ページがあります。画面の時刻、バッテリーの充電量、インバーターのモード（インバーターがバイパスと言えばバイパスと表示）、パネルと家の電力を表示します。コンピュータで試験済み。基板や、基板に接続したブラウザーでは未確認です。
* Web アクセスの概要、バッテリー、インバーターの各ページの印は、画面と同じように動きます。インバーターが家に給電している間回る 2 つの点、故障やバイパスの光輪、電流を出しているパネル入力ごとの灯り、バッテリーが充電される間は満ち、放電される間は減るバーです。古い読み取り、`screen.animations` がオフのとき、ブラウザーが動きの軽減を求めるときは、印は止まったままです。シミュレータとホストテストのみで、基板では未確認です。
* Web アクセスから microSD カードの機器ファームウェアを準備できます。ページ（サインイン済みで、Web からの変更がオンのとき）で 1 フォルダーずつファイルを選び、サイズ、SHA-256、説明、各バッテリーやインバーターがそれについて言う内容を表示し、カードに 1 行を記録します。バッテリー、インバーター、ノード、サーバーに何かを送る命令はなく、デモでは何も記録しません。シミュレータとホストテストのみで、基板では未確認です。
* アラームを詳しく表示：アラームページの各行に、機器、バッテリー、セル、値の何が問題か、超えた上限、ノード、画面が何分前から見ているかが表示され、タッチするとそれぞれ 1 行ずつの詳細ページが開きます。しきい値は設定です（`alarm.cell_high`、`alarm.cell_low`、`alarm.spread`、`alarm.temp_high`、`alarm.temp_low`、`alarm.soc_low`。コンソールと設定ファイルのみ）。既定値は従来の値で、`alarm.forget` はアラームが消えていてもその時間をやり直さない猶予を決めます。シミュレータで描画し、コンピュータで試験済み。基板では未試験。
* アラームページにサーバーのバッテリー通知を表示（読み取り専用、`GET /api/v1/panel/solar/notices`）：サーバー自身の件数を示す見出しと、通知ごとの控えめな 1 行（バッテリーとモジュール、問題の内容、新規・既知・消音）。ルートのないサーバーでは不明のままで何も表示せず、画面から確認することはできず、画面からの消音は別の設定です（下記）。シミュレータとホストテストのみ。
* エネルギーページとセルのグラフ：電力の流れのページから「エネルギー」を開くと、サーバーが集計したインバーターの 1 日・1 週間・1 か月の値が表示されます（6 つの合計と kWh の棒グラフ、系統からの購入量は推定と明記）。バッテリーのセルのページでは、共通の目盛りでセルごとのグラフ（最低・最高・最新の電圧、上限外のセルは赤い印）と最後に温度のグラフを 1 時間から 30 日の範囲で開けます。どちらも同じ接続とセッションでサーバーを読み、開いている間は 30 秒ごとに再取得します。シミュレータとホストテストのみ。
* Wi-Fi：ヘッダーの電波アイコン（4 本のバー、×、警告の三角、LAN プラグ）をタッチすると「このアプリについて」が開きます。更新アイコンはサーバーをすぐに読み直します。設定 `wifi.prefer`（`auto`、`main`、`backup`）でネットワークを手動で選べます。接続はより安定します（無線のスリープなし、20 MHz チャンネル、同名で最も強いアクセスポイント、切断後は待ち時間を延ばす、keep-alive 付きで接続を開いたままにする）。接続の数値は「このアプリについて」と Web アクセスに表示されます。ホストテストのみ。基板では無線は依然として不安定で、これらの変更は基板では確認していません。
* 更新のダウンロードが失敗すると理由を表示：ネットワークの理由は 1 つではなく 4 つ（接続できない、応答なし、リダイレクト拒否、HTTP ステータス）で、8 言語に対応します。混雑したサーバー（5xx）は再試行し、ログには各手順の行（`update: step N, host: ...`）があり、署名付きアドレスは記録しません。ホストテストのみ。基板での最初のネットワーク更新は失敗しており、原因は未確認です。
* PIN は設定に入るときに 1 回だけ求められ、1 分、5 分（既定）、60 分のあいだ開いたままになります。microSD カードへのエクスポートにはパスワードを含められ、常にパスフレーズで暗号化されます（`sd.passwords`、既定はオフ、Web アクセスでは HTTPS が必要）。設定「CAN フレームを確認」（既定はオフ）は CAN コントローラーが聞こえたフレームに応答することを許可しますが、フレームは一切送信しません。ホストテストのみ。基板では未試験。
* 音声命令（`voice.orders`、既定はオフ）：ヘッダーのボタンで命令を 1 件録音し、ARMOR-SERVER が文字に起こします（`ARMOR_PANEL_VOICE=1` が必要）。画面は `main/voice_config.json` にある 8 言語 10 個の固定リストの語句と完全に一致したときだけ動作します。命令はページの表示、アラームの読み上げ、音の停止のみで、何も変更しません。ウェイクワードはなく、マイクはタッチした後だけ録音します。シミュレータとホストテストのみで、基板では未試験です。
* 音声アラームの繰り返し（`sound.repeat`、既定はオフ）：バッテリーやインバーターのアラームが続くあいだ、`main/voice_config.json` の設定どおりに繰り返し読み上げます（`speak.repeat`、既定 2 回、最大 5 回）。静かにする命令で止まります。音声メッセージは既定でオフです。基板では未試験です。
* 画面からのバッテリー通知の消音（`alerts.silence`、既定はオフ）：通知ごとのボタン、確認の質問、続いてパネルアカウントの PIN。命令は 1 回だけ送られ、公開アドレス経由では送られません。サーバーは独自のスイッチ（`ARMOR_PANEL_SILENCE=1`）とアカウント、接続元、PIN の確認を適用し、アラームは引き続き発生して記録されます。基板では未試験です。
* バンク全体のグラフ（`view.bank`、既定はオフ）：各スタックの履歴を ARMOR-STUDIO の規則で画面上にまとめます。基板では未試験です。
* 設備ページ（`view.topology`、既定はオフ）：エネルギー設備の中で何が何に属するかを、エネルギーフローのページから読み取り専用で表示します。基板では未試験です。
* チェッカーの RS-485 読み取りは、バッテリーのセル数（`cell_count`、15 でも 16 でも同様）を示し、バッテリーが伝えないもの（モデル、メーカー、シリアル番号、チップ）は作り出しません。模擬機器でのホストテストのみ。
* バッテリーのページは各バンクの残り時間（充電中は満充電まで、放電中は空になるまで。現在の電流で、ARMOR-STUDIO と同じ計算）を示し、セルの差が大きいときは最低と最高のモジュールとセルも示します。ホストテストのみ。
* Wi-Fi 経由の更新は一定のペースで書き込みます。ブロックごとにループが休止を入れて他のタスクへプロセッサを渡し、ウォッチドッグを更新します（ビルド設定の `CONFIG_SOLAR_OTA_PAUSE_MS`、既定 20 ms、と `CONFIG_SOLAR_OTA_BLOCK_BYTES`、既定 4096）。Web ページから送ったイメージも同じです。最後のステップ、バイト数、ブロック数は電源断のない再起動では消えないメモリに残り、再起動後に「情報」ページと Web の状態に表示されます。低速または途切れる通信を模したホストテストのみ。基板では未試験で、対処しているリセットの原因はコードから見て最も可能性が高いもので、証明されたものではありません。
* バッテリーのページに、サーバーが挙げるソケット数と現在応答している数を表示します（「3」、1 つが古いときは「2 / 3」）。ARMOR-STUDIO のバッテリーメニュー上部と同じです。ホストテストのみ、基板では未試験。

## 🔒 セキュリティと安全

| 脅威 | 防御 |
|---|---|
| PIN を推測される | 再起動後も続く段階的なロックと、操作がないと終わる短いセッション |
| 古いデータで操作する | 新しい応答がなければ画面は読み取り専用で、操作を提示しません |
| フラッシュを読み出される | 短い PIN では防げません。基板のフラッシュ暗号化が必要で、命令の判断は常にサーバーが行います |

## 🚀 クイックスタート

**要件：** CMake 3.16 以降、C++17 コンパイラ、Python 3.11 以降。

```powershell
python tools/armor_project_tool.py build-test .  # ホストテスト（CMake と C++17 コンパイラが必要）
build/host/solar_sim cell-high                   # シミュレータの応答を 1 件
```

## 🧪 テスト

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| ファイル | 対象 |
|---|---|
| `test_solar_data.cpp` | 読む値と除外する値 |
| `test_solar_view.cpp` | 古いデータ、レベル、点滅 |
| `test_pin_gate.cpp` | PIN のハッシュ、ロック、セッション |
| `test_write_gate.cpp` | 操作を止めるすべての理由 |
| `test_battery_order.cpp` | 電池への命令：2 段階、拒否、無応答、二重送信なし |
| `test_plant.cpp` | 6 つのシナリオ |
| `test_screen_text.cpp` | 全文言の 8 言語 |
| `test_server_link.cpp` | サーバー読取：切断と拒否 |
| `test_panel.cpp` | 設定、シリアルコンソール、セッション、更新の確認 |
| `test_screen_model.cpp` | 警報一覧、数値、ピン |
| `test_slot_trust.cpp` | 起動できるスロット |
| `test_flow_model.cpp` | 表示する電力の向き |
| `test_battery_code.cpp` | バッテリーラベルのコードの書き込みと読み取り |
| `test_scan_model.cpp` | 読み取ったコードごとのスキャン画面の表示 |
| `test_radio_update.cpp` | 無線チップの警告、microSD カード上の署名付き更新カード、提案、イメージの確認、更新の各手順 |
| `test_order_log.cpp` | サーバーへ送った命令の履歴、そこに記録される命令、設定ファイルから決まる PIN セッションの値 |
| `test_config_import.cpp` | カードにエクスポートした設定の取り込み（設定ごと） |
| `test_labels.js` | ラベルページ：描画する QR とシート |
| `test_service_session.cpp` | バッテリー保守アシスタントの手順、質問、回答 |
| `test_remote_and_backup.cpp` | 予備の Wi-Fi、公開アドレスとそのパスワード、サーバーに問い合わせるファームウェア |
| `test_board_extras.cpp` | 画面の電池、その音とマイクのレベル |
| `test_push_gate.cpp` | 送られたファームウェアイメージを拒否する全理由 |
| `check_font_glyphs.py` | フォントに全文字がある |
| `check_simulator.py` | シミュレータがスキーマに従う |
| `check_base_copies.py` | 共有ファイルが元と一致 |
| `test_energy_data.cpp` | エネルギーページ：合計、棒グラフ、欠損 |
| `test_cell_history.cpp` | セルごとの履歴とそのグラフ |
| `test_notices_data.cpp` | サーバーのバッテリー通知 |
| `test_wifi_prefer.cpp` | Wi-Fi ネットワークの選択と更新アイコン |
| `test_service_delivery.cpp` | サーバーに引き渡す保守モードの命令 |
| `test_screen_extras.cpp` | 音声命令、通知の消音、バンクのグラフ、設備ページ |
| `test_voice_orders.cpp` | 音声命令：文法、一致判定、繰り返し |
| `test_ota_pacing.cpp` | フラッシュへ書き込む更新のペースと、最後のステップの記録 |

## 🏗️ ビルドとリリース

リリースには、画面リビジョン・パネル・Wi-Fi の組み合わせごとに 1 つのファイルがあり、GitHub Actions でビルドしてハッシュと署名を付け、完全イメージは `esptool` でアドレス 0 に書き込みます。アプリケーションのイメージだけなら 0x20000 に書き込み、設定は保持されます。**Guition JC1060P470C（チップ リビジョン 3.2、新パネル）で動作確認済み。他の組み合わせはビルドのみで未確認です。** ワークフロー `Screen pictures (simulator)` が画面を描画します。

## 📂 リポジトリの構成

<p align="center">
  <img src="images/repository-structure.svg" alt="ARMOR-NODE-SOLAR-HMI のリポジトリ構造" width="100%">
</p>

<details>
<summary>ツリーのテキスト版</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       サーバーから読む内容
│   ├── solar_view.hpp       古いデータ、レベル、点滅
│   ├── pin_gate.hpp         画面の PIN
│   ├── battery_order.hpp    電池への命令
│   ├── write_gate.hpp       電池操作を提示する条件
│   ├── screen_text.hpp      8 言語の文言
│   ├── screen_model.hpp     警報と数値
│   ├── server_link.hpp      サーバーを読む
│   ├── history_data.hpp     サーバーからの履歴
│   ├── chart_model.hpp      グラフ：目盛り、ズーム、点
│   ├── web_config.hpp       ブラウザーからの変更
│   ├── panel_*.hpp          設定・コンソール・接続
│   ├── update_policy.hpp    導入できるイメージ
│   ├── slot_trust.hpp       起動できるスロット
│   ├── flow_model.hpp       電力の流れる向き
│   ├── device_facts.hpp     機器が伝える情報
│   ├── crash_store.hpp      保存した障害報告
│   ├── board_p4_jc1060.h    基板のピン
│   ├── json.hpp             共通ファームウェア基盤から
│   ├── hmac_sha256.hpp      共通ファームウェア基盤から
│   ├── tester_eval.hpp      しきい値と判定
│   └── tester_drivers.hpp   プロトコルの読み取り
├── main/
│   ├── ui.cpp               太陽光の各画面
│   ├── diag_ui.cpp          基板の確認画面
│   ├── board.c              画面・タッチ・通信
│   ├── link.cpp             サーバーを読む
│   ├── store.cpp            フラッシュの設定
│   ├── serial_console.cpp   シリアルコンソール
│   ├── ota.cpp              署名付き更新
│   ├── web_panel.cpp        Web アクセス
│   ├── emblem.cpp           描画するエンブレム
│   ├── motion.cpp           画面の動き
│   ├── app_main.cpp         起動とログ
│   ├── fonts/               画面フォント
│   └── tester_ui.cpp        チェッカー画面
├── components/
│   └── fatfs/               exFAT 有効の FAT
├── solar_wifi/
│   └── solar_wifi.c         ESP32-C6 経由の Wi-Fi
├── simulator/
│   ├── plant.hpp            6 つのシナリオ
│   ├── main.cpp             応答を出力
│   ├── screens/             PC で画面描画
│   └── tester_sim.hpp       模擬機器
├── tests/                   ホストテストと契約の検査
├── docs/                    設計と図の元データ
├── CMakeLists.txt           ファーム構成
├── sdkconfig.defaults       ビルド設定
├── partitions.csv           フラッシュ配置
├── variants/                別チップ・パネル
├── panel/                   Web ページ
├── tools/                   共通の検査
├── images/                  バナー、図、スクリーンショット
├── .github/                 ワークフローとフォーム
├── armor.project.json       マニフェスト
├── CHANGELOG.md             変更履歴
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          貢献方法
├── CODE_OF_CONDUCT.md       行動規範
├── SECURITY.md              脆弱性の報告
└── SUPPORT.md               サポート
```

</details>

## 🗺️ ロードマップと既知の制限

**現時点の既知の制限**

* **できること**: ARMOR-SERVER の合計、セル付きバッテリー、インバーターを基板上でスマホアプリと同じ見た目で表示します。設定をフラッシュに保存し、Wi-Fi に接続（周囲のネットワークを検索）、固定アドレス、選んだタイムゾーンの時刻表示、一定時間後の消灯、PIN の要求に対応し、署名付き更新を 1 日 1 回確認して、人がタッチでインストールします。電池とインバーターのチェッカー（読み取り専用、警告を読むまでオフ）が、基板の RS485、および変換基板があれば RS232、TTL UART、CAN を通して、判定と理由、機器が報告する故障の一覧を出します。今のところ模擬機器でのみ試験済みです。
* **できないこと**: カウンタ消去以外の命令の電池への送信（その命令も実機では未試験）、Wi-Fi 無線の問題の解決、更新の自動インストールは行いません。

**今後**

* ネットワーク経由でインストールする更新を基板上で試す。
* 基板上で画面キーボードによる設定を試す。
* 基板、サーバー、電池を使ってカウンタ消去の命令を試す。
* ARMOR-NODE-HMI と共有する基板レイヤー。
* 変換基板を使って実際のバッテリーとインバーターでチェッカーを試す。
* 基板で前面カメラによるバッテリーラベルのスキャンを試す。
* ラベルプリンタでバッテリーラベルを印刷し、寸法を測る。
* 基板で設定のセクション、設定の取り込み、無線チップの更新を試す。
* 基板でファームウェアスロットと保守ページを試す。
* 実際のバッテリーグループでの保守アシスタント、印刷したスロットラベルのシート、コンピューターから送ったイメージを基板で試す。
* 基板でアラームの詳細、エネルギーページ、セルのグラフ、Wi-Fi ネットワークの選択、更新アイコンを試し、失敗の理由が表示されるようになったネットワーク更新も再度試す。
* 基板で音声命令、アラームの繰り返し、通知の消音、バンクのグラフ、設備ページを試す。

## 🌍 言語

README とテキストは、英語、スペイン語、フランス語、イタリア語、ドイツ語、中国語、日本語、ヨーロッパポルトガル語で提供されています。

## 🔗 関連プロジェクト

**A.R.M.O.R.**（Autonomous Radar & Multimodal Observation Range）は、独立したリポジトリで構成される境界セキュリティシステムです。各リポジトリは独自のバージョン、テスト、README を持ちます。ファミリーは次のとおりです：

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - メッセージのコントラクト、バリデーター、適合ベクトル、生成された型
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - 3 つのレーダーと独自の Web パネルを備えた ESP32-S3 向けフィールドノードのファームウェア
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - ソーラーインバーターとバッテリーのプロトコル、ゲートウェイノードのメッセージ
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - 電気ノード：メーター、系統の読み取り値のメッセージ、切り替えのルール
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - 警報ノードとパネル：ゾーン、警戒、遅延、サイレン、PIN。サーバーありでもなしでも動作
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - タッチパネル：壁面画面でのシステムの状態、警戒と確認応答、そして音声アシスタントの置き場
* **ARMOR-NODE-SOLAR-HMI**（このリポジトリ） - 太陽光タッチ画面：ARMOR-SERVER が把握するバッテリーとインバーター（実機の基板で動作。ネットワーク経由の更新は基板で未確認）
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - ローカルネットワーク：そのデバイス、インターネット、そして変化
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - 中央コーディネーター：テレメトリ、警報、デバイス、ソーラーの読み取り値、カメラ
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - Web コンソール：カメラ、レーダー、警報、太陽光エネルギー、2D/3D のサイトデザイナー
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - ライブの 2D/3D レーダーを備えた Android オペレータークライアント
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - iPhone オペレータークライアント
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - 最小のウォッチクライアント：アラーム通知とアラームの確認
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - 判断を説明し、決して作動させない視覚推論ポリシー
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - Jetson Orin NX 向けのカメラゾーン、マスク、検出ルール
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - 偽造できない確認つきのオフライン音声インテント
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - 筐体、電子回路、ベンチ受け入れマトリクス
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - デプロイ、CM5 テストベンチ、バックアップ、TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - 再現可能な障害を持つオフラインのテレメトリシミュレーター
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - エコシステム自身のリポジトリを検出、インストール、更新
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - アーキテクチャ、セキュリティのベースライン、機能マトリクス

## 📚 ドキュメント

* [設計](docs/DESIGN.md)：ルールと計画
* [機能マトリクス：何が証明され、何が証明されていないか](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [プロジェクトカタログ：バージョンと、リポジトリ同士の依存関係](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [このリポジトリの変更履歴](CHANGELOG.md)

## 🤝 コントリビュートとコミュニティ

* プルリクエストの前に `python tools/armor_project_tool.py build-test .` と `python -I tools/armor_ci_validate.py` を実行してください。両方の成功が必要です。[CONTRIBUTING.md](CONTRIBUTING.md) と[行動規範](CODE_OF_CONDUCT.md)を参照してください。
* README は 8 言語で提供され、ARMOR-DOCS のソースから生成されます。文面の変更はそちらで行います。
* コンポーネント間のメッセージの変更は ARMOR-COMMON から始めます。
* ビルドしただけのものを、ボード上で動いているかのように書かないでください。
* 脆弱性は非公開で報告してください：[SECURITY.md](SECURITY.md)。質問、アイデア、報告：electrohobby3d@gmail.com（[SUPPORT.md](SUPPORT.md)）。

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 ライセンス

GPL-3.0-or-later - [LICENSE](LICENSE) を参照してください。
