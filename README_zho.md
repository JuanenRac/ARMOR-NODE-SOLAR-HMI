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
  🇨🇳 <b>简体中文</b> |
  <a href="README_jpn.md">🇯🇵 日本語</a> |
  <a href="README_por.md">🇵🇹 Português</a>
</p>

### 家中的能源屏幕：一块 7 英寸触摸屏，按照 ARMOR-SERVER 掌握的情况显示电池组、电芯和逆变器

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Language">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-57%20host%20programs-2ea44f.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.3.6-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Maturity">
</p>

---

**诚实性检查 - 今天真正能运行的部分：** 屏幕已在真实电路板上运行（Guition JC1060P470C，ESP32-P4 搭配 ESP32-C6）：通过网线或 Wi-Fi 登录 ARMOR-SERVER，显示总量、带电芯的电池组和逆变器，设置、时钟、PIN 和更新检查都在屏幕上完成。逻辑和界面也在电脑上测试（57 个主机程序）。**已知限制：Wi-Fi 无线不稳定，尚未在电路板上安装过更新，对电池的唯一指令（清零计数器，默认关闭）只在测试替身上运行过，从未在电路板、服务器或电池上运行。**

---

## 📋 速览

| | |
|---|---|
| 版本 | `0.3.6` |
| 成熟度 | 可用 |
| 角色 | A.R.M.O.R. 的太阳能触摸屏（家族：Clients，上级：ARMOR-SERVER） |
| 技术栈 | C++17 核心与模拟器、CMake；Python 检查 |
| 测试 | 57 个主机程序 |
| 电路板 | Guition JC1060P470C（ESP32-P4 搭配 ESP32-C6，7 英寸 1024 x 600）；已在板上运行，Wi-Fi 有已知限制 |
| 运行环境 | 装有 CMake、C++17 编译器和 Python 3.11+ 的电脑 |
| 真实硬件上 | 已运行：界面、服务器连接、设置和更新检查 |
| 许可证 | GPL-3.0-or-later |

**跳转到：** [概述](#-概述) · [架构](#-架构) · [功能](#-功能) · [安全](#-安全与防护) · [快速开始](#-快速开始) · [测试](#-测试) · [结构](#-仓库结构) · [相关项目](#-相关项目)

## 🚦 项目状态

每一行是本仓库的一个部分，灯号表示它今天做到了哪一步。内容依据仓库能够展示的证据（测试、构建、运行），而不是计划。

🟢 已完成并验证 · 🟡 可用，有已知限制 · 🟠 部分完成或尚未验证 · 🔴 未完成或不可用

| 领域 | 状态 | 在这里的含义 |
|---|---|---|
| 软件 | 🟡 | 界面、服务器连接、设置、时钟、PIN 和更新检查已在电路板上运行；Wi-Fi 有已知限制。 |
| 测试 | 🟡 | 主机程序以及两项对照 ARMOR-COMMON 的检查；电路板靠手动试验。 |
| 界面 | 🟡 | 界面在面板上和电脑模拟器中绘制；外观与手机应用一致。 警报详情、能量页和电芯图表由模拟器绘制并在电脑上测试，未在电路板上试过。 |
| 硬件 | 🟡 | 已在 Guition JC1060P470C 上运行（芯片版本 3.2，新面板）；Wi-Fi 无线不稳定。 |
| 安全 | 🟠 | PIN 和加封设置已在电路板上使用；签名更新只在电脑上测试；没有独立审查。 |
| 更新 | 🟠 | 每天检查新版本并点按安装已编写；签名映像已发布，但尚未在电路板上安装过更新。 下载失败时会说明原因（无法连接、无应答、重定向被拒绝或 HTTP 状态码）；电路板上第一次通过网络更新失败，原因尚未确认。 |
| 集成 | 🟡 | 从电路板登录 ARMOR-SERVER，通过网线或 Wi-Fi 读取太阳能设备。 |
| 文档 | 🟡 | 八种语言的 README 和设计说明。 |

## 🎯 概述

* 显示设备的能源部分：总量、电池组、电芯和逆变器。
* 全部通过网络从服务器读取；没有串口线或电池线。
* 数据过旧时变为只读，并明确提示。

## 🧩 在 A.R.M.O.R. 中的角色

[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) 读取设备，[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) 保存其数据并决定每一条指令，本屏幕负责显示。[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) 是整个系统的面板；本屏幕只关注能源。

## 🏛️ 架构

<p align="center">
  <img src="images/architecture.svg" alt="ARMOR-NODE-SOLAR-HMI 架构：模拟器、经过测试的核心和服务器" width="100%">
</p>

## 🖼️ 屏幕截图

在测试台上使用虚构的示例数据截取，背后没有真实的安装。

<p align="center">
  <img src="images/screenshots/summary.png" alt="概览" width="100%">
</p>

<p align="center"><em>概览：光伏板、电池和用电由随实际功率流动的线条连接。</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="能量流向" width="100%">
</p>

<p align="center"><em>能量流向：光伏板、电网、逆变器、住宅和电池。</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="电池" width="100%">
</p>

<p align="center"><em>电池：电池组及其中每块电池。</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="电池详情" width="100%">
</p>

<p align="center"><em>电池详情：每个电芯、温度和告警。</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="逆变器" width="100%">
</p>

<p align="center"><em>逆变器：电网、输出、光伏板、电池和负载。</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="警报" width="100%">
</p>

<p align="center"><em>警报：需要查看的内容，带图标和文字。</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="设置" width="100%">
</p>

<p align="center"><em>设置：屏幕状态和六个分区，每个一触即达。</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="更新" width="100%">
</p>

<p align="center"><em>更新：本屏幕、两个固件槽位和无线芯片 ESP32-C6。</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="系统" width="100%">
</p>

<p align="center"><em>系统：PIN、电路板检查、崩溃报告、重启、恢复出厂设置、日志和关于。</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="关于" width="100%">
</p>

<p align="center"><em>关于：系列的新徽标。</em></p>

## ✨ 功能

* 缺失或不可能的数值不显示，也绝不显示为零。
* 电芯、模块和电池组的级别带有图标和文字；只有警报闪烁，每秒最多两次。
* PIN 以加盐哈希保存，锁定时间递增，会话很短。
* 仅当服务器允许、数据新鲜、PIN 已解锁且本人确认时，才提供电池操作。
* 可发送一条指令：清零电池计数器。默认关闭，只能在屏幕上用 PIN 开启；服务器保留全部防护；端口、序列号和账户 PIN 分两步输入；屏幕显示已发送、已接受、已拒绝、未发送或未知，且从不重发指令。
* 显示设备制造商以及电池自述的三个级别：提示、保护和电路故障（红色常亮不闪烁）。
* 包含六个场景的模拟器，并对照消息模式进行检查。
* 八种语言的 1024 x 600 界面，用与固件相同的代码在电脑上绘制。
* 首日使用的电路板检查界面：芯片、内存、面板、触摸、I2C、有线网络、色条和四角。
* 屏幕的网页（默认关闭）：显示相同的数值，打开第二个开关后可在浏览器中配置屏幕；屏幕会显示网址或无法访问的原因。
* 可手动使用两个固件槽位（屏幕、网页和控制台）：另一个槽位只有在映像通过验证时才会启动，启动失败会回退。已在电脑上测试，未在电路板上试过。
* PIN 之后的维护页面：电路板数据、崩溃报告、隐藏密码的日志和恢复出厂设置。由模拟器绘制，未在电路板上试过。
* 在概览页和能量流向页可以看到功率流动；设置 `screen.animations` 可停止所有动效。
* 启动画面、关于页面和网页访问使用同一个以图形绘制的徽标。
* 每台逆变器显示市电和输出的电压与频率、各路光伏输入（一路或两路）及合计和当日发电量、家庭由市电、太阳能还是电池供电，以及设定的输出优先级。仅显示。由模拟器绘制。
* 使用虚构读数的演示模式，每个页面都标有 DEMO。
* 网页上的 microSD 卡文件管理器，默认关闭。未在电路板上试过。
* 可用 microSD 卡中的文件准备设备固件（大小、SHA-256、说明以及逐个电池或逆变器的检查），不向任何设备发送内容。有两路光伏输入的逆变器可分别查看各路图表。仅经模拟器和电脑测试。
* 设置分为六个部分（网络、屏幕、设备、microSD、更新、系统），每个都在两次点按之内，顶部有一张屏幕状态卡。由模拟器绘制，未在电路板上试过。
* 无线芯片（ESP32-C6）显示在屏幕和网页访问的“关于”中（芯片、固件、`esp_hosted` 版本、链路、Wi-Fi），并且可以从屏幕或网页访问更新：更新的映像连同用固件密钥签名的记录一起放在 microSD 卡上，签名不正确或不比芯片已运行的更新时不提供更新，在验证其大小、哈希、芯片和版本之前不会发送任何内容。电路板的无线芯片运行 `esp_hosted` 3.1.0，“关于”页面可以确认；从屏幕更新仅在电脑上测试过。
* 导出到 microSD 卡的设置可以从屏幕或网页访问重新导入：每项设置都显示更改前后的值，只有再点按一次后才会全部应用。已在电脑上测试，未在电路板上试过。
* 网页访问的电池标签：标签页列出屏幕已知的电池，并为 203 dpi 热敏标签打印机打印 150 x 100 mm 的页面，每页六张 50 x 50 mm 的标签，每张都带有由页面自己绘制（不用任何库）的二维码 `ARMOR-BAT:<品牌>:<序列号>`。已在电脑上测试；尚未在标签打印机上打印。
* 通过标签二维码找到电池：前置摄像头（OV02C10）除非构建要求，否则保持关闭（`SOLAR_CAMERA`，默认关闭）；被要求并有响应时，扫描按钮会打开所示标签对应电池的页面；如果标签属于本屏幕未显示的电池，或不是 ARMOR 电池标签，则会如实说明。摄像头只在该视图打开期间运行，60 秒后关闭。未在电路板上试过。
* 说明模块平衡哪些电芯的那一行现在在电芯数值下方单独占一行，不再压在最低和最高电芯上。
* 第二种用于槽位的电池标签：一页六张 50 x 50 毫米的标签，每张带二维码 `ARMOR-SLOT:<节点>:<设备>:<方向>`，旁边以文字写明节点、分组、端口和地址，由网页访问的标签页生成。已在电脑上测试，尚未用标签打印机打印。
* 电池维护助手（设置 `service.local`，默认关闭）：一步一步引导人暂时或永久取下模块、更换或添加模块；按代码识别每块电池，电压相差超过 500 mV 时只提示不拦截，每小时在屏幕上提醒一次，重启后回到同一步。它的指令放在最多 32 条的托盘里，等待 ARMOR-SERVER 的路由 `POST /api/v1/panel/solar/service`（该路由现已存在）；屏幕按顺序逐条交出，仅限从家中或 VPN；没有服务器、未登录或选项 `solar.service` 关闭时指令会等待，服务器五分钟后仍拒绝的指令会被放弃。交出指令仅在电脑上测试过。由模拟器绘制，已在电脑上测试，未在电路板上试过。
* 受保护的路由 `POST /api/v1/update/push` 接收从电脑发来的新固件映像：默认关闭（设置 `web.push`），需要账户及其密码，只接受用版本密钥签名且比正在运行的更新的映像，并启动另一个槽位，若无法启动则回退。已在电脑上测试，未在电路板上试过。
* 备用 Wi-Fi；可选的服务器公网 HTTPS 地址（仅在家中地址无应答时使用）；从 ARMOR 服务器或 microSD 卡更新屏幕（签名检查相同）；按电压读取屏幕电池、扬声器提示音和麦克风电平测试。仅在电脑上测试，未在电路板上测试。
* 时钟视图、查找新版本的按钮、演示模式中使用虚构设备的两个检测工具，以及保存到 microSD 的设置（密码仅在开启后加密保存）。网页访问还会绘制能量流向并显示历史图表。已在电脑上测试。
* 检测用转接板接在 JP1 排针上：RS232 TX GPIO2 / RX GPIO3（MAX3232），TTL UART TX GPIO4 / RX GPIO5，CAN TX GPIO32 / RX GPIO33（TJA1057，固定 120 欧）；RS485 用 J4（GPIO26 / GPIO27）。CAN 只监听，除非开启帧确认；绝不发送任何帧。尚未在电路板上试用。
* 网页访问有一个时钟视图页面，隔着房间也能读：屏幕时间、电池电量、逆变器模式（逆变器显示旁路时就显示旁路）以及光伏板和房屋的功率。已在电脑上测试，未在电路板上或对着电路板的浏览器中试过。
* 网页访问的概览、电池和逆变器页面上的标记会像屏幕上一样移动：逆变器给房屋供电时转动的两个点，故障或旁路时的光晕，每个有电流的光伏输入对应的一盏灯，以及电池充电时变满、放电时变空的一根条。读数过旧、`screen.animations` 关闭或浏览器要求减少动态效果时，标记保持静止。仅有模拟器和主机测试，未在电路板上试过。
* 网页访问可以从 microSD 卡准备设备固件：一个页面（已登录且开启网页修改）逐个文件夹选择文件，显示其大小、SHA-256 和说明，以及每个电池或逆变器对它的说法，并在卡上记下一行。没有任何指令会把东西发送给电池、逆变器、节点或服务器，演示模式下也不记录任何内容。仅有模拟器和主机测试，未在电路板上试过。
* 完整讲述警报：警报页的每一行说明设备、电池、电芯、其数值的问题和超过的限值、节点以及屏幕已看到多久，点按后打开详情页，每项各占一行。各级别是设置（`alarm.cell_high`、`alarm.cell_low`、`alarm.spread`、`alarm.temp_high`、`alarm.temp_low`、`alarm.soc_low`；仅限控制台和设置文件），默认值与以前相同，`alarm.forget` 指定警报消失多久之后其计时才重新开始。由模拟器绘制并在电脑上测试，未在电路板上试过。
* 警报页显示服务器的电池通知（只读，`GET /api/v1/panel/solar/notices`）：标题给出服务器自己的数量，每条通知一行简短说明（电池和模块、问题所在、新的、已知或已静音）。没有该路由的服务器会让它们保持未知，屏幕不显示任何内容；屏幕上不能确认通知，从屏幕静音是单独的设置（见下文）。仅限模拟器和主机测试。
* 能量页和电芯图表：在能量流向页点“能量”，可看服务器统计的逆变器一天、一周或一个月的数据（六项合计和 kWh 柱状图，电网购电标明为估算）；电池的电芯页可打开每个电芯一张图表，使用同一个刻度，显示最低、最高和最新电压，超出限值的电芯用红色标记，最后一张是温度图表，时间范围从 1 小时到 30 天。两者都通过同一链路和会话读取服务器，打开期间每 30 秒再次询问。仅限模拟器和主机测试。
* Wi-Fi：顶栏有覆盖图标（四格信号、叉号、警告三角或网线插头），点按打开“关于”；刷新图标会立即重新读取服务器；设置 `wifi.prefer`（`auto`、`main` 或 `backup`）可手动选择网络；链路更稳定（无线电不休眠、20 MHz 信道、同名中信号最强的接入点、断线后等待时间递增、保持一个带 keep-alive 的连接）；链路的各项数值显示在“关于”和网页访问中。仅限主机测试；电路板上的无线电仍不稳定，这些改动尚未在板上验证。
* 更新下载失败时会说明原因：网络原因由一种变为四种，并支持八种语言（无法连接、无应答、重定向被拒绝、HTTP 状态码）；服务器繁忙（5xx）会重试；日志每一步都有一行（`update: step N, host: ...`），从不记录带签名的地址。仅限主机测试；电路板上第一次通过网络更新失败，原因尚未确认。
* PIN 在进入设置时只询问一次，并保持解锁 1、5（默认）或 60 分钟；导出到 microSD 卡时可以包含密码，且始终用口令加密（`sd.passwords`，默认关闭，网页访问需要 HTTPS）；设置“确认 CAN 帧”（默认关闭）让 CAN 控制器应答它听到的帧，且从不发送任何帧。仅限主机测试，未在电路板上试过。
* 语音指令（`voice.orders`，默认关闭）：标题栏中的按钮录下一条指令，ARMOR-SERVER 将其转写为文字（需要 `ARMOR_PANEL_VOICE=1`），只有与 `main/voice_config.json` 中八种语言、十条指令的封闭列表完全一致的语句，屏幕才会执行。指令只能显示页面、朗读警报或停止声音，不会更改任何内容。没有唤醒词：只有点按之后麦克风才录音。仅经模拟器和主机测试，未在电路板上试过。
* 语音警报重复播报（`sound.repeat`，默认关闭）：电池或逆变器的警报持续期间，按 `main/voice_config.json` 的设置重复播报（`speak.repeat`，默认 2 次，最多 5 次），静音指令可将其停止。语音消息默认关闭。未在电路板上试过。
* 从屏幕静音电池通知（`alerts.silence`，默认关闭）：每条通知有一个按钮，先确认，再输入面板账户的 PIN。指令只发送一次，绝不经由公网地址，服务器会应用自己的开关（`ARMOR_PANEL_SILENCE=1`）以及账户、来源和 PIN 检查；警报仍会发出并保存。未在电路板上试过。
* 整个电池组的图表（`view.bank`，默认关闭）：按 ARMOR-STUDIO 的规则在屏幕上合并各电池堆的历史。未在电路板上试过。
* 系统构成页（`view.topology`，默认关闭）：从能量流页面查看能源系统中各部分的归属关系，只读。未在电路板上试过。
* 检测器的 RS-485 读数会说明电池有多少个电芯（`cell_count`，15 或 16 个均可），并且绝不编造电池没有给出的内容（型号、厂商、序列号、芯片）。仅用模拟设备做主机测试。
* 电池页显示每组电池还需多长时间（充电时到充满，放电时到放空，按当前电流，规则与 ARMOR-STUDIO 相同）；电芯差异较大时还会指出电压最低和最高的模块与电芯。仅限主机测试。
* 通过 Wi-Fi 更新时按节奏写入：每写完一个块，循环会暂停一段时间把处理器让给其他任务，并喂看门狗（构建配置中的 `CONFIG_SOLAR_OTA_PAUSE_MS`，默认 20 毫秒，以及 `CONFIG_SOLAR_OTA_BLOCK_BYTES`，默认 4096），从网页上传映像时也一样；最后一步、字节数和块数保存在不掉电重启时不会被清除的内存中，重启后显示在“关于”页和网页状态中。仅限使用缓慢或中断传输的主机测试；未在电路板上试过，它所应对的复位原因是根据代码得出的最可能原因，并未得到证实。
* 电池页显示服务器列出的接口数量以及现在有多少在应答（“3”，有一个数据过旧时为“2 / 3”），与 ARMOR-STUDIO 电池菜单顶部一致。主机测试；未在电路板上试过。

## 🔒 安全与防护

| 威胁 | 防御 |
|---|---|
| 有人猜测 PIN | 锁定时间递增且重启后仍有效；会话很短，无触摸即结束 |
| 依据过旧数据操作 | 没有最新应答时屏幕只读，不提供任何操作 |
| 闪存被读取 | 短 PIN 无法抵御：电路板需要加密闪存；每条指令仍由服务器决定 |

## 🚀 快速开始

**要求：** CMake 3.16+、C++17 编译器和 Python 3.11+。

```powershell
python tools/armor_project_tool.py build-test .  # 主机测试（需要 CMake 和 C++17 编译器）
build/host/solar_sim cell-high                   # 模拟器的一条应答
```

## 🧪 测试

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| 文件 | 覆盖内容 |
|---|---|
| `test_solar_data.cpp` | 读取与忽略的内容 |
| `test_solar_view.cpp` | 旧数据、级别、闪烁 |
| `test_pin_gate.cpp` | PIN 哈希、锁定、会话 |
| `test_write_gate.cpp` | 阻止操作的每一种原因 |
| `test_battery_order.cpp` | 电池指令：两个步骤、拒绝、无应答、绝不重发 |
| `test_plant.cpp` | 六个场景 |
| `test_screen_text.cpp` | 每条文字的八种语言 |
| `test_server_link.cpp` | 读取服务器：中断与拒绝 |
| `test_panel.cpp` | 设置、串口控制台、会话、更新校验 |
| `test_screen_model.cpp` | 警报列表、数值、引脚 |
| `test_slot_trust.cpp` | 哪个固件槽位可以启动 |
| `test_flow_model.cpp` | 功率流动方向 |
| `test_battery_code.cpp` | 电池标签代码的写入与读取 |
| `test_scan_model.cpp` | 扫描视图对每个读到的代码的提示 |
| `test_radio_update.cpp` | 无线芯片警告、microSD 卡上已签名的更新记录、更新的提供、其映像的验证和更新的每一步 |
| `test_order_log.cpp` | 发送到服务器的指令记录、记入其中的指令以及来自设置文件的 PIN 会话数值 |
| `test_config_import.cpp` | 逐项导入导出到卡上的设置 |
| `test_labels.js` | 标签页：它绘制的二维码和页面 |
| `test_service_session.cpp` | 电池维护助手的阶段、提问和回答 |
| `test_remote_and_backup.cpp` | 备用 Wi-Fi、公网地址及其密码、向服务器查询的固件 |
| `test_board_extras.cpp` | 屏幕电池、声音和麦克风电平 |
| `test_push_gate.cpp` | 拒绝推送固件映像的每个原因 |
| `check_font_glyphs.py` | 字体包含全部字符 |
| `check_simulator.py` | 模拟器符合模式 |
| `check_base_copies.py` | 共享文件与来源一致 |
| `test_energy_data.cpp` | 能量页：合计、柱状图和缺口 |
| `test_cell_history.cpp` | 每个电芯的历史及其图表 |
| `test_notices_data.cpp` | 服务器的电池通知 |
| `test_wifi_prefer.cpp` | Wi-Fi 网络选择和刷新图标 |
| `test_service_delivery.cpp` | 交给服务器的服务模式指令 |
| `test_screen_extras.cpp` | 语音指令、静音通知、电池组图表和系统构成页 |
| `test_voice_orders.cpp` | 语音指令：语法、匹配和重复 |
| `test_ota_pacing.cpp` | 写入闪存的更新节奏及其最后一步的记录 |

## 🏗️ 构建与发布

发布版本为每个变体（屏幕版本、面板和 Wi-Fi）提供一个文件，在 GitHub Actions 中编译，附带哈希和签名，另有完整映像用 `esptool` 写入地址 0；仅写入应用映像时写到 0x20000，设置会保留。**已在 Guition JC1060P470C（芯片版本 3.2，新面板）上试验；其他变体已编译但未试验。** 工作流 `Screen pictures (simulator)` 绘制各个屏幕。

## 📂 仓库结构

<p align="center">
  <img src="images/repository-structure.svg" alt="ARMOR-NODE-SOLAR-HMI 的仓库结构" width="100%">
</p>

<details>
<summary>目录树的文本版本</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       从服务器读取的内容
│   ├── solar_view.hpp       旧数据、级别、闪烁
│   ├── pin_gate.hpp         屏幕的 PIN
│   ├── battery_order.hpp    电池指令
│   ├── write_gate.hpp       何时提供电池操作
│   ├── screen_text.hpp      八种语言文字
│   ├── screen_model.hpp     警报与数值
│   ├── server_link.hpp      读取服务器
│   ├── history_data.hpp     来自服务器的历史数据
│   ├── chart_model.hpp      图表：刻度、缩放、点
│   ├── web_config.hpp       浏览器中的修改
│   ├── panel_*.hpp          设置、控制台、会话
│   ├── update_policy.hpp    可安装哪个映像
│   ├── slot_trust.hpp       哪个槽位可启动
│   ├── flow_model.hpp       功率流向
│   ├── device_facts.hpp     设备自述信息
│   ├── crash_store.hpp      保存的崩溃报告
│   ├── board_p4_jc1060.h    电路板引脚
│   ├── json.hpp             来自共享固件基础
│   ├── hmac_sha256.hpp      来自共享固件基础
│   ├── tester_eval.hpp      阈值与结论
│   └── tester_drivers.hpp   协议读取器
├── main/
│   ├── ui.cpp               太阳能页面
│   ├── diag_ui.cpp          电路板检查
│   ├── board.c              屏幕、触摸、网络
│   ├── link.cpp             读取服务器
│   ├── store.cpp            闪存中的设置
│   ├── serial_console.cpp   串口控制台
│   ├── ota.cpp              签名更新
│   ├── web_panel.cpp        网页访问
│   ├── emblem.cpp           绘制的徽标
│   ├── motion.cpp           画面动效
│   ├── app_main.cpp         启动与日志
│   ├── fonts/               屏幕字体
│   └── tester_ui.cpp        检测器界面
├── components/
│   └── fatfs/               启用 exFAT 的 FAT
├── solar_wifi/
│   └── solar_wifi.c         经 ESP32-C6 的 Wi-Fi
├── simulator/
│   ├── plant.hpp            六个场景
│   ├── main.cpp             打印应答
│   ├── screens/             电脑上出图
│   └── tester_sim.hpp       模拟设备
├── tests/                   主机测试与契约检查
├── docs/                    设计与图片源文件
├── CMakeLists.txt           固件工程
├── sdkconfig.defaults       编译设置
├── partitions.csv           闪存分区
├── variants/                其他芯片或面板
├── panel/                   网页
├── tools/                   共享检查
├── images/                  横幅、图片、屏幕截图
├── .github/                 工作流与表单
├── armor.project.json       清单
├── CHANGELOG.md             变更记录
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          如何贡献
├── CODE_OF_CONDUCT.md       行为准则
├── SECURITY.md              漏洞报告
└── SUPPORT.md               获取帮助
```

</details>

## 🗺️ 路线图与已知限制

**当前已知限制**

* **它做什么**: 在电路板上按手机应用的外观显示 ARMOR-SERVER 的总量、带电芯的电池组和逆变器；把设置保存在闪存中，连接 Wi-Fi（搜索周围的网络），支持固定地址，按所选时区显示时间，一段时间后熄屏，要求输入 PIN，并每天检查一次签名更新，由人点按安装。电池与逆变器检测器（只读，读完警告前保持关闭）通过电路板的 RS485，以及配合转接板的 RS232、TTL UART 和 CAN，给出结论、原因和设备列出的故障；目前只用模拟设备测试过。
* **它不做什么**: 向电池发送清零计数器以外的指令（该指令也从未在真实设备上试过）、解决 Wi-Fi 无线问题，或自行安装更新。

**下一步**

* 在板上试验通过网络安装的更新。
* 在板上试验用屏幕键盘进行设置。
* 在电路板上配合服务器和电池试验清零计数器指令。
* 与 ARMOR-NODE-HMI 共享的板级层。
* 用转接板在真实的电池和逆变器上试用检测器。
* 在电路板上试验用前置摄像头扫描电池标签。
* 在标签打印机上打印电池标签并测量尺寸。
* 在电路板上试验设置的各个部分、设置导入和无线芯片更新。
* 在电路板上试验固件槽位和维护页面。
* 在电路板上试验用真实电池组的维护助手、打印出的槽位标签页，以及从电脑推送的映像。
* 在电路板上试验警报详情、能量页、电芯图表、Wi-Fi 网络选择和刷新图标，并在现在会说明失败原因的情况下再次试验通过网络更新。
* 在电路板上试验语音指令、重复播报、静音通知、电池组图表和系统构成页。

## 🌍 语言

README 和文本提供英语、西班牙语、法语、意大利语、德语、汉语、日语和欧洲葡萄牙语版本。

## 🔗 相关项目

**A.R.M.O.R.**（Autonomous Radar & Multimodal Observation Range）是一个由相互独立的仓库组成的周界安全系统。每个仓库都有自己的版本、自己的测试和自己的 README；这是整个系列：

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - 消息契约、验证器、一致性向量和生成的类型
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - 面向 ESP32-S3 的现场节点固件，配三个雷达和自带的网页面板
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - 太阳能逆变器和电池的协议，以及网关节点的消息
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - 电气节点：电表、电网读数的消息和切换规则
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - 报警节点与面板：防区、布防、延时、警笛和 PIN，可配合服务器也可独立使用
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - 触摸面板：壁挂屏幕上的系统状态、布防与确认，以及语音助手的所在
* **ARMOR-NODE-SOLAR-HMI**（本仓库） - 太阳能触摸屏：按 ARMOR-SERVER 掌握的情况显示电池和逆变器（可在真实电路板上运行；网络更新尚未在板上试过）
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - 本地网络：其设备、互联网以及变化
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - 中央协调器：遥测、报警、设备、太阳能读数和摄像头
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - 网页控制台：摄像头、雷达、报警、太阳能以及 2D/3D 场地设计器
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - 带实时 2D/3D 雷达的 Android 操作员客户端
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - iPhone 操作员客户端
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - 极简手表客户端：警报通知与警报确认
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - 视觉推理策略，会解释其决策且从不驱动设备
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - 面向 Jetson Orin NX 的摄像头区域、遮罩和检测规则
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - 离线语音意图，附带无法伪造的确认
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - 外壳、电子器件和台架验收矩阵
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - 部署、CM5 测试台、备份和 TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - 带可重复故障的离线遥测模拟器
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - 检测、安装和更新生态系统自身的仓库
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - 架构、安全基线和能力矩阵

## 📚 文档

* [设计](docs/DESIGN.md)：规则与计划
* [能力矩阵：哪些已被证明，哪些没有](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [项目目录：版本以及各仓库之间如何相互依赖](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [本仓库的更新日志](CHANGELOG.md)

## 🤝 参与贡献与社区

* 提交拉取请求前请运行 `python tools/armor_project_tool.py build-test .` 和 `python -I tools/armor_ci_validate.py`：两者都必须通过。参见 [CONTRIBUTING.md](CONTRIBUTING.md) 和[行为准则](CODE_OF_CONDUCT.md)。
* README 提供八种语言，由 ARMOR-DOCS 中的源文件生成：文本的修改在那里进行。
* 组件之间消息的变更从 ARMOR-COMMON 开始。
* 不要把仅仅构建过的东西描述为已在板子上运行。
* 请私下报告漏洞：[SECURITY.md](SECURITY.md)。问题、想法和报告：electrohobby3d@gmail.com（[SUPPORT.md](SUPPORT.md)）。

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 许可证

GPL-3.0-or-later - 见 [LICENSE](LICENSE)。
