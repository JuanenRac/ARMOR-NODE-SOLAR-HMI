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
  <a href="README_jpn.md">🇯🇵 日本語</a> |
  🇵🇹 <b>Português</b>
</p>

### O ecrã de energia da casa: um ecrã tátil de 7 polegadas que mostra as baterias, as suas células e os inversores tal como o ARMOR-SERVER os conhece

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Language">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-54%20host%20programs-2ea44f.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.3.5-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Maturity">
</p>

---

**Verificação de honestidade - o que funciona hoje:** O ecrã funciona na placa real (Guition JC1060P470C, ESP32-P4 com ESP32-C6): inicia sessão no ARMOR-SERVER pelo cabo ou por Wi-Fi e mostra os totais, as baterias com as suas células e os inversores, com as definições, o relógio, um PIN e a procura de atualizações configurados no vidro. A lógica e os ecrãs também são testados num computador (54 programas de host). **Limites conhecidos: a rádio Wi-Fi é irregular, ainda não foi instalada uma atualização na placa e a única ordem a uma bateria (apagar os contadores, desligada por omissão) só correu com duplos de teste, nunca com uma placa, um servidor ou uma bateria.**

---

## 📋 Num relance

| | |
|---|---|
| Versão | `0.3.5` |
| Maturidade | Funcional |
| Função | Ecrã tátil solar do A.R.M.O.R. (família: Clients, principal: ARMOR-SERVER) |
| Tecnologia | Núcleo e simulador em C++17, CMake; verificações em Python |
| Testes | 54 programas de host |
| Placa | Guition JC1060P470C (ESP32-P4 com ESP32-C6, 7 polegadas, 1024 x 600); funciona nela, Wi-Fi com limites conhecidos |
| Funciona em | Um computador com CMake, um compilador C++17 e Python 3.11+ |
| Em hardware real | Funciona: os ecrãs, a ligação ao servidor, as definições e a procura de atualizações |
| Licença | GPL-3.0-or-later |

**Ir para:** [Visão geral](#-visão-geral) · [Arquitetura](#-arquitetura) · [Funcionalidades](#-funcionalidades) · [Segurança](#-segurança-e-proteção) · [Início rápido](#-início-rápido) · [Testes](#-testes) · [Estrutura](#-estrutura-do-repositório) · [Relacionados](#-projetos-relacionados)

## 🚦 Estado do projeto

Cada linha é uma parte deste repositório e a luz diz até onde chega hoje. É escrita com o que o repositório consegue demonstrar (testes, compilações, execuções), não com o que está previsto.

🟢 Feito e verificado · 🟡 Funciona, com limites conhecidos · 🟠 Feito a meio ou ainda por verificar · 🔴 Por fazer ou a não funcionar

| Área | Estado | O que significa aqui |
|---|---|---|
| Software | 🟡 | Os ecrãs, a ligação ao servidor, as definições, o relógio, o PIN e a procura de atualizações funcionam na placa; o Wi-Fi tem limites conhecidos. |
| Testes | 🟡 | Programas de host e duas verificações face ao ARMOR-COMMON; a placa é experimentada à mão. |
| Interface | 🟡 | Os ecrãs são desenhados no painel e por um simulador no computador; o aspeto segue o da app do telemóvel. O detalhe dos alarmes, a página de energia e os gráficos das células são desenhados pelo simulador e testados num computador, não numa placa. |
| Hardware | 🟡 | Funciona na Guition JC1060P470C (chip revisão 3.2, painel novo); a rádio Wi-Fi é irregular. |
| Segurança | 🟠 | O PIN e as definições seladas são usados na placa; as atualizações assinadas só foram testadas no computador; sem revisão independente. |
| Atualizações | 🟠 | A procura diária de uma versão nova e a instalação com um toque estão escritas; há imagens assinadas publicadas, mas ainda não foi instalada uma atualização na placa. Uma transferência que falha diz porquê (sem ligação, sem resposta, redirecionamento recusado ou um estado HTTP); a primeira atualização pela rede na placa falhou e a causa não está confirmada. |
| Integração | 🟡 | Inicia sessão no ARMOR-SERVER a partir da placa e lê o equipamento solar, pelo cabo ou por Wi-Fi. |
| Documentação | 🟡 | README em oito línguas e a nota de conceção. |

## 🎯 Visão geral

* Mostra a parte de energia de uma instalação: totais, baterias, células e inversores.
* Lê tudo do servidor pela rede; não tem cabo série nem de bateria.
* Passa a só de leitura, e di-lo, quando os dados são antigos.

## 🧩 Papel no A.R.M.O.R.

O [ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) lê os equipamentos, o [ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) guarda o que eles dizem e decide cada ordem, e este ecrã mostra-o. O [ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) é o painel de todo o sistema; este é só de energia.

## 🏛️ Arquitetura

<p align="center">
  <img src="images/architecture.svg" alt="Arquitetura do ARMOR-NODE-SOLAR-HMI: o simulador, o núcleo testado e o servidor" width="100%">
</p>

## 🖼️ Capturas de ecrã

Capturadas numa bancada de testes com dados de exemplo inventados e sem qualquer instalação real por trás.

<p align="center">
  <img src="images/screenshots/summary.png" alt="Resumo" width="100%">
</p>

<p align="center"><em>Resumo: painéis, baterias e consumo unidos por linhas que seguem a potência real.</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="Fluxo de energia" width="100%">
</p>

<p align="center"><em>Fluxo de energia: painéis, rede, inversor, casa e baterias.</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="Baterias" width="100%">
</p>

<p align="center"><em>Baterias: o conjunto e cada uma das suas baterias.</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="Detalhe da bateria" width="100%">
</p>

<p align="center"><em>Detalhe de uma bateria: cada célula, temperaturas e avisos.</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="Inversores" width="100%">
</p>

<p align="center"><em>Inversores: rede, saída, painéis, bateria e carga.</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="Alarmes" width="100%">
</p>

<p align="center"><em>Alarmes: o que precisa de atenção, com ícone e palavra.</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="Definições" width="100%">
</p>

<p align="center"><em>Definições: o estado do ecrã e seis secções, cada uma a um toque.</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="Atualizações" width="100%">
</p>

<p align="center"><em>Atualizações: este ecrã, as duas ranhuras de firmware e o chip de rádio ESP32-C6.</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="Sistema" width="100%">
</p>

<p align="center"><em>Sistema: PIN, verificação da placa, relatório de falha, reinício, reposição de fábrica, registo e Sobre.</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="Acerca de" width="100%">
</p>

<p align="center"><em>Acerca de: o novo emblema da família.</em></p>

## ✨ Funcionalidades

* Um valor em falta ou impossível não é mostrado, nunca como zero.
* Células, módulos e baterias têm um nível com ícone e palavra; só um alarme pisca, no máximo duas vezes por segundo.
* PIN guardado como hash com sal, com bloqueios crescentes e sessão curta.
* Uma operação na bateria só é proposta se o servidor permitir, os dados forem recentes, o PIN estiver aberto e a pessoa tiver confirmado.
* Pode ser enviada uma ordem: apagar os contadores de uma bateria. Desligada por omissão e só se liga no ecrã com o PIN; o servidor mantém todas as proteções; porta, número de série e PIN da conta escrevem-se, em dois passos; o ecrã diz enviada, aceite, recusada, não enviada ou desconhecido, e nunca repete uma ordem.
* Quem fez o equipamento e o que a bateria diz em três níveis: aviso, proteção e falha da eletrónica, a vermelho fixo.
* Simulador com seis cenários, verificado face aos esquemas das mensagens.
* Ecrãs a 1024 x 600 em oito línguas, desenhados no computador com o mesmo código do firmware.
* Ecrã de verificação para o primeiro dia: chip, memória, painel, toque, I2C, rede por cabo, barras de cor e cantos.
* Uma página web do ecrã (desligada por omissão): mostra os mesmos valores e, com um segundo interruptor, configura o ecrã a partir do navegador; o ecrã mostra o endereço ou porque não responde.
* As duas ranhuras de firmware à mão (ecrã, acesso web e consola): a outra só arranca com uma imagem comprovada, e um arranque falhado é anulado. Testado num computador, não numa placa.
* Uma página de manutenção atrás do PIN: dados da placa, relatório de falha, registo com as palavras-passe ocultas e reposição de fábrica. Desenhada pelo simulador, não testada numa placa.
* A potência vê-se a mover no resumo e numa página de fluxo de energia; a definição `screen.animations` para todo o movimento.
* Um só emblema, desenhado com formas, na imagem de arranque, em Acerca de e no acesso web.
* Cada inversor mostra a tensão e a frequência da rede e de saída, cada entrada de painéis (uma ou duas) com o total e a energia do dia, se a casa é alimentada pela rede, pelo sol ou pela bateria, e a prioridade de saída configurada. Apenas mostra. Desenhado pelo simulador.
* Um modo de demonstração com leituras inventadas, marcado DEMO em todas as páginas.
* Um gestor de ficheiros do cartão microSD nas páginas web, desligado de origem. Não testado numa placa.
* O firmware de um equipamento pode ser preparado a partir de um ficheiro do cartão microSD (tamanho, SHA-256, descrição e verificações por bateria ou inversor), sem enviar nada a nenhum equipamento. Um inversor com duas entradas de painéis tem um gráfico de cada uma. Apenas simulador e testes em computador.
* Definições em seis secções (Rede, Ecrã, Equipamentos, microSD, Atualizações, Sistema), nenhuma a mais de dois toques, com um cartão do estado do ecrã no topo. Desenhado pelo simulador, não testado numa placa.
* O chip de rádio (ESP32-C6) é mostrado em Acerca de, no ecrã e no acesso web (chip, firmware, versão do `esp_hosted`, ligação, Wi-Fi) e pode ser atualizado a partir do ecrã ou do acesso web: uma imagem mais recente é posta no cartão microSD com uma ficha assinada com a chave do firmware, nada é oferecido se a assinatura não estiver certa ou a versão não for mais recente do que a do chip, e nada é enviado antes de comprovar o seu tamanho, hash, chip e versão. O chip de rádio da placa corre `esp_hosted` 3.1.0, como confirma Acerca de; a atualização a partir do ecrã só foi testada num computador.
* As definições exportadas para o cartão microSD podem ser recuperadas, a partir do ecrã ou do acesso web: cada definição é mostrada antes e depois, e tudo só é aplicado após um segundo toque. Testado num computador, não numa placa.
* Etiquetas de bateria a partir do acesso web: uma página Etiquetas lista as baterias que o ecrã conhece e imprime folhas de 150 x 100 mm com seis etiquetas de 50 x 50 mm para uma impressora térmica de etiquetas de 203 ppp, cada uma com um QR `ARMOR-BAT:<marca>:<série>` que a própria página desenha, sem nenhuma biblioteca. Testado num computador; ainda não impresso numa impressora de etiquetas.
* Uma bateria encontrada pelo QR da sua etiqueta: a câmara frontal (OV02C10) está desligada, salvo se uma compilação a pedir (`SOLAR_CAMERA`, desligada por omissão); onde é pedida e responde, um botão Ler abre a página da bateria cuja etiqueta é mostrada, ou diz que a etiqueta é de uma bateria que este ecrã não mostra, ou que não é uma etiqueta de bateria ARMOR. A câmara só funciona enquanto a vista está aberta e desliga-se aos 60 s. Não testado numa placa.
* A linha que diz que células um módulo equilibra tem uma fila própria por baixo dos valores das células, já não por cima da célula mais baixa e da mais alta.
* Um segundo tipo de etiqueta de bateria para as ranhuras: uma folha de seis etiquetas de 50 x 50 mm, cada uma com o QR `ARMOR-SLOT:<nó>:<dispositivo>:<direção>` e o nó, o grupo, a porta e o endereço escritos ao lado, feita pela página de etiquetas do acesso web. Testado num computador, ainda não impresso numa impressora de etiquetas.
* O assistente de manutenção das baterias (definição `service.local`, desligada por omissão): guia a pessoa passo a passo para retirar um módulo por um tempo ou para sempre, substituir um ou acrescentar um; conhece cada bateria pelo seu código, só avisa se uma tensão diferir mais de 500 mV, lembra no ecrã a cada hora e volta ao mesmo passo depois de um reinício. As suas ordens esperam num tabuleiro de até 32 pela rota `POST /api/v1/panel/solar/service` do ARMOR-SERVER, que já existe; o ecrã entrega-as uma a uma e por ordem, só a partir de casa ou da VPN; uma ordem espera se não houver servidor, sessão iniciada ou se a opção `solar.service` estiver desligada, e a que o servidor ainda recusar passados cinco minutos é largada. A entrega só está testada num computador. Desenhado pelo simulador e testado num computador, não numa placa.
* Uma rota protegida `POST /api/v1/update/push` recebe uma nova imagem de firmware enviada de um computador: desligada por omissão (definição `web.push`), pede a conta e a sua palavra-passe, só aceita uma imagem assinada com a chave das versões e mais recente do que a que está a correr, e arranca a outra ranhura, voltando atrás se não arrancar. Testado num computador, não numa placa.
* Uma rede Wi-Fi de reserva; um endereço público HTTPS opcional do servidor, usado só se o de casa não responder; atualizações do ecrã a partir do servidor ARMOR ou do cartão microSD com as mesmas verificações de assinatura; a bateria do ecrã lida pela tensão, sinais no altifalante e um teste de nível do microfone. Testado só num computador, não numa placa.
* Uma vista de relógio, um botão que procura uma versão mais recente, os dois verificadores na demonstração com aparelhos inventados e as definições guardadas na microSD (palavras-passe só quando ligado, e cifradas). O acesso web também desenha o fluxo de energia e mostra os gráficos do histórico. Testado num computador.
* Placa adaptadora do verificador no conector JP1: RS232 TX GPIO2 / RX GPIO3 (MAX3232), UART TTL TX GPIO4 / RX GPIO5, CAN TX GPIO32 / RX GPIO33 (TJA1057, 120 ohm fixos); RS485 em J4 (GPIO26 / GPIO27). O CAN só escuta, salvo se a confirmação de tramas for ligada; nunca é enviada nenhuma. Não experimentado na placa.
* O acesso web tem uma página de vista de relógio para ler do outro lado da sala: a hora do ecrã, a carga das baterias, o modo do inversor (diz bypass quando o inversor o diz) e a potência dos painéis e da casa. Testado num computador, não numa placa nem num navegador contra ela.
* As marcas das páginas Resumo, Baterias e Inversores do acesso web movem-se como no ecrã: dois pontos que giram enquanto um inversor alimenta a casa, um halo para uma falha ou um bypass, uma luz por cada entrada de painéis que dá corrente e uma barra que enche enquanto uma bateria carrega e esvazia enquanto descarrega. Uma marca fica parada com uma leitura antiga, com `screen.animations` desligado e quando o navegador pede menos movimento. Apenas simulador e testes de host, não experimentado numa placa.
* O acesso web pode preparar um firmware de equipamento a partir do cartão microSD: uma página (com sessão iniciada e alterações pela web ligadas) escolhe um ficheiro pasta a pasta, mostra o seu tamanho, SHA-256 e descrição e o que cada bateria ou inversor diz dele, e anota uma linha no cartão. Nenhuma ordem envia seja o que for a uma bateria, um inversor, um nó ou ao servidor, e na demonstração não se anota nada. Apenas simulador e testes de host, não experimentado numa placa.
* Alarmes contados por inteiro: cada linha da página de Alarmes diz o equipamento, a bateria, a célula, o que está mal com o seu valor e o limite que passou, o nó e há quanto tempo o ecrã a vê, e um toque abre uma página de detalhe com uma linha para cada coisa. Os níveis são definições (`alarm.cell_high`, `alarm.cell_low`, `alarm.spread`, `alarm.temp_high`, `alarm.temp_low`, `alarm.soc_low`; só consola e ficheiro de definições) com os valores de antes por omissão, e `alarm.forget` diz quanto tempo um alarme pode faltar antes de o seu tempo recomeçar. Desenhado pelo simulador e testado num computador, não testado numa placa.
* Avisos de bateria do servidor na página de Alarmes (só leitura, `GET /api/v1/panel/solar/notices`): um título com a contagem do próprio servidor e uma linha discreta para cada um (bateria e módulo, o que está mal, novo, conhecido ou silenciado). Um servidor sem a rota deixa-os desconhecidos e nada é dito; a partir do ecrã não se pode confirmar nada, e silenciar a partir dele é uma definição à parte (abaixo). Apenas simulador e testes de host.
* Uma página de energia e gráficos das células: a partir da página do fluxo de energia, Energia abre o que o servidor contou para os inversores num dia, numa semana ou num mês (seis totais e barras em kWh, com a importação da rede dita como estimativa); a página das células de uma bateria abre um gráfico por célula numa escala comum, com a tensão mínima, máxima e última, uma marca vermelha para uma célula fora dos limites e um último gráfico da temperatura, de 1 h a 30 d. Ambos leem o servidor pela mesma ligação e sessão e voltam a perguntar a cada 30 s enquanto estão abertos. Apenas simulador e testes de host.
* Wi-Fi: um ícone de cobertura no cabeçalho (quatro barras, uma cruz, um triângulo de aviso ou uma ficha de rede) que abre Acerca de; um ícone de atualização que volta a ler o servidor já; a definição `wifi.prefer` (`auto`, `main` ou `backup`) para escolher a rede à mão; uma ligação mais estável (sem sono da rádio, canal de 20 MHz, o ponto de acesso mais forte do nome, esperas crescentes após um corte e uma ligação aberta com keep-alive); e os valores da ligação em Acerca de e no acesso web. Testes de host; a rádio continua irregular na placa e estas alterações não estão lá verificadas.
* Uma transferência de atualização que falha diz porquê: quatro motivos da rede nas oito línguas (não conseguiu ligar, sem resposta, redirecionamento recusado, um estado HTTP) em vez de um, um servidor ocupado (5xx) é tentado de novo, e o registo tem uma linha por passo (`update: step N, host: ...`) que nunca leva o endereço assinado. Testes de host; a primeira atualização pela rede na placa falhou e a causa não está confirmada.
* O PIN pede-se uma vez, ao entrar nas Definições, e fica aberto 1, 5 (por omissão) ou 60 minutos; a exportação para o cartão microSD pode levar as palavras-passe, sempre cifradas com uma frase-passe (`sd.passwords`, desligado por omissão, com HTTPS no acesso web); uma definição Confirmar tramas CAN (desligada por omissão) deixa o controlador CAN confirmar o que ouve, e nunca é enviada nenhuma trama. Testes de host, não testado numa placa.
* Ordens faladas (`voice.orders`, desligado por omissão): um botão no cabeçalho grava uma ordem, o ARMOR-SERVER passa-a a escrito (precisa de `ARMOR_PANEL_VOICE=1`) e o ecrã só age perante uma frase exata de uma lista fechada de dez ordens nas oito línguas, guardada em `main/voice_config.json`. As ordens mostram páginas, leem os alarmes ou param o som; nenhuma altera nada. Não há palavra de ativação: o microfone só grava depois do toque. Apenas simulador e testes de host, não testado numa placa.
* Repetição dos alarmes falados (`sound.repeat`, desligada por omissão): enquanto dura um alarme de uma bateria ou de um inversor, volta a ser dito como `main/voice_config.json` define (`speak.repeat`, 2 por omissão e no máximo 5), e a ordem de se calar interrompe-o. As mensagens faladas estão desligadas por omissão. Não testado numa placa.
* Silenciar um aviso de bateria a partir do ecrã (`alerts.silence`, desligado por omissão): um botão em cada aviso, uma pergunta e depois o PIN da conta do painel. A ordem é enviada uma só vez, nunca pelo endereço público, e o servidor aplica o seu próprio interruptor (`ARMOR_PANEL_SILENCE=1`) e as verificações de conta, origem e PIN; o alarme continua a ser dado e guardado. Não testado numa placa.
* Gráficos de todo o banco (`view.bank`, desligado por omissão): os históricos das pilhas reunidos no ecrã com a regra do ARMOR-STUDIO. Não testado numa placa.
* Página da instalação (`view.topology`, desligada por omissão): o que pertence a quê na instalação de energia, só de leitura, a partir da página do fluxo de energia. Não testado numa placa.
* A leitura RS-485 do verificador diz quantas células tem a bateria (`cell_count`, 15 ou 16 por igual) e não inventa nada que a bateria não diga (modelo, fabricante, número de série, chip). Apenas testes de host com unidades simuladas.
* A página das baterias diz quanto falta a cada banco (até cheia ao carregar, até vazia ao descarregar, com a corrente de agora e a regra do ARMOR-STUDIO) e, quando as células estão muito afastadas, que módulo e célula são a mais baixa e a mais alta. Apenas testes de host.
* Uma atualização por Wi-Fi escreve a um ritmo: depois de cada bloco o ciclo cede o processador às outras tarefas com uma pausa e alimenta o cão de guarda (`CONFIG_SOLAR_OTA_PAUSE_MS`, 20 ms por omissão, e `CONFIG_SOLAR_OTA_BLOCK_BYTES`, 4096 por omissão, ambos na configuração de compilação), o mesmo para uma imagem enviada pela página web; e o último passo, os bytes e o número de blocos ficam guardados numa memória que um reinício sem corte de energia não apaga e aparecem em Acerca de e no estado web depois do reinício. Apenas testes de host com um transporte lento ou cortado; não testado numa placa, e a causa do reinício a que responde é a mais provável segundo o código, não uma causa comprovada.
* A página das baterias diz quantas tomadas o servidor lista e quantas respondem agora («3», ou «2 / 3» quando uma está desatualizada), como a parte de cima do menu Baterias do ARMOR-STUDIO. Testes de host; não testado numa placa.

## 🔒 Segurança e proteção

| Ameaça | Defesa |
|---|---|
| Alguém adivinha o PIN | Bloqueios crescentes que sobrevivem a um reinício; sessão curta que acaba sem toques |
| Agir sobre dados antigos | Sem uma resposta recente o ecrã só lê e não propõe operações |
| A flash é lida | Um PIN curto não resiste: a placa terá de cifrar a flash; o servidor continua a decidir cada ordem |

## 🚀 Início rápido

**Requisitos:** CMake 3.16+, um compilador C++17 e Python 3.11+.

```powershell
python tools/armor_project_tool.py build-test .  # os testes de host (precisa de CMake e de um compilador C++17)
build/host/solar_sim cell-high                   # uma resposta do simulador
```

## 🧪 Testes

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| Ficheiro | O que cobre |
|---|---|
| `test_solar_data.cpp` | o que se lê e o que se descarta |
| `test_solar_view.cpp` | dados antigos, níveis, intermitência |
| `test_pin_gate.cpp` | hash do PIN, bloqueios, sessão |
| `test_write_gate.cpp` | cada motivo que impede uma operação |
| `test_battery_order.cpp` | a ordem a uma bateria: dois passos, recusas, silêncios, nada enviado duas vezes |
| `test_plant.cpp` | os seis cenários |
| `test_screen_text.cpp` | cada texto nas oito línguas |
| `test_server_link.cpp` | a leitura do servidor: cortes, recusas |
| `test_panel.cpp` | definições, consola série, sessão, verificação de atualização |
| `test_screen_model.cpp` | alarmes listados, números, pinos |
| `test_slot_trust.cpp` | que ranhura de firmware pode arrancar |
| `test_flow_model.cpp` | para que lado se vê ir a potência |
| `test_battery_code.cpp` | o código de uma etiqueta de bateria, escrito e lido |
| `test_scan_model.cpp` | o que a vista de leitura diz para cada código lido |
| `test_radio_update.cpp` | o aviso do chip de rádio, a ficha assinada da atualização no cartão microSD, a oferta, a prova da sua imagem e cada passo da atualização |
| `test_order_log.cpp` | o histórico das ordens enviadas ao servidor, as ordens que nele terminam e os valores da sessão do PIN a partir do ficheiro de definições |
| `test_config_import.cpp` | a importação das definições exportadas para o cartão, uma a uma |
| `test_labels.js` | a página de etiquetas: o QR que desenha e a folha |
| `test_service_session.cpp` | as fases, perguntas e respostas do assistente de manutenção das baterias |
| `test_remote_and_backup.cpp` | a rede de reserva, o endereço público e a sua palavra-passe, o firmware pedido ao servidor |
| `test_board_extras.cpp` | a bateria do ecrã, os seus sons e o nível do microfone |
| `test_push_gate.cpp` | cada motivo que recusa uma imagem de firmware enviada |
| `check_font_glyphs.py` | os tipos de letra têm cada carácter |
| `check_simulator.py` | o simulador cumpre os esquemas |
| `check_base_copies.py` | os ficheiros partilhados coincidem com a origem |
| `test_energy_data.cpp` | a página de energia: totais, barras e falhas |
| `test_cell_history.cpp` | o histórico de cada célula e os seus gráficos |
| `test_notices_data.cpp` | os avisos de bateria do servidor |
| `test_wifi_prefer.cpp` | a escolha da rede Wi-Fi e o ícone de atualização |
| `test_service_delivery.cpp` | as ordens do modo de serviço entregues ao servidor |
| `test_screen_extras.cpp` | a ordem falada, silenciar um aviso, os gráficos do banco e a página da instalação |
| `test_voice_orders.cpp` | as ordens faladas: gramática, correspondência e repetições |
| `test_ota_pacing.cpp` | o ritmo de uma atualização escrita na flash e o rasto do seu último passo |

## 🏗️ Compilação e publicação

A release traz um ficheiro por variante (revisão do ecrã, painel e Wi-Fi), compilado no GitHub Actions, com o seu hash e a sua assinatura, e uma imagem completa gravada no endereço 0 com `esptool`; a imagem da aplicação sozinha grava-se em 0x20000 e conserva as definições. **Testada na Guition JC1060P470C com chip revisão 3.2 e painel novo; as outras variantes compilam mas não foram testadas.** O workflow `Screen pictures (simulator)` desenha os ecrãs.

## 📂 Estrutura do repositório

<p align="center">
  <img src="images/repository-structure.svg" alt="Estrutura do repositório de ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

<details>
<summary>Versão em texto da árvore</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       o que se lê do servidor
│   ├── solar_view.hpp       dados antigos, níveis, intermitência
│   ├── pin_gate.hpp         o PIN do ecrã
│   ├── battery_order.hpp    a ordem a uma bateria
│   ├── write_gate.hpp       quando propor uma operação
│   ├── screen_text.hpp      textos em 8 línguas
│   ├── screen_model.hpp     alarmes e números
│   ├── server_link.hpp      lê o servidor
│   ├── history_data.hpp     histórico de um conjunto do servidor
│   ├── chart_model.hpp      gráficos: escala, zoom, pontos
│   ├── web_config.hpp       alterações pelo navegador
│   ├── panel_*.hpp          definições, consola, sessão
│   ├── update_policy.hpp    que imagem se instala
│   ├── slot_trust.hpp       que ranhura pode arrancar
│   ├── flow_model.hpp       para onde vai a potência
│   ├── device_facts.hpp     o que o equipamento diz de si
│   ├── crash_store.hpp      o relatório de falha guardado
│   ├── board_p4_jc1060.h    pinos da placa
│   ├── json.hpp             da base de firmware comum
│   ├── hmac_sha256.hpp      da base de firmware comum
│   ├── tester_eval.hpp      limiares, veredicto
│   └── tester_drivers.hpp   leitores de protocolo
├── main/
│   ├── ui.cpp               as páginas solares
│   ├── diag_ui.cpp          verificação da placa
│   ├── board.c              ecrã, toque, rede
│   ├── link.cpp             lê o servidor
│   ├── store.cpp            definições na flash
│   ├── serial_console.cpp   a consola série
│   ├── ota.cpp              atualizações assinadas
│   ├── web_panel.cpp        o acesso web
│   ├── emblem.cpp           o emblema, desenhado
│   ├── motion.cpp           o movimento no ecrã
│   ├── app_main.cpp         arranque e registo
│   ├── fonts/               tipos de letra
│   └── tester_ui.cpp        ecrã do verificador
├── components/
│   └── fatfs/               FAT com exFAT ativo
├── solar_wifi/
│   └── solar_wifi.c         Wi-Fi pelo ESP32-C6
├── simulator/
│   ├── plant.hpp            seis cenários
│   ├── main.cpp             imprime as respostas
│   ├── screens/             imagens no PC
│   └── tester_sim.hpp       unidades simuladas
├── tests/                   testes de host e de contrato
├── docs/                    conceção e fontes das figuras
├── CMakeLists.txt           projeto do firmware
├── sdkconfig.defaults       definições de build
├── partitions.csv           mapa da flash
├── variants/                outro chip ou painel
├── panel/                   páginas web
├── tools/                   verificações comuns
├── images/                  faixa, imagens, capturas de ecrã
├── .github/                 workflows e formulários
├── armor.project.json       manifesto
├── CHANGELOG.md             alterações
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          como contribuir
├── CODE_OF_CONDUCT.md       código de conduta
├── SECURITY.md              comunicar vulnerabilidades
└── SUPPORT.md               obter ajuda
```

</details>

## 🗺️ Roteiro e limites conhecidos

**Limites conhecidos hoje**

* **O que faz**: Mostra os totais, as baterias com as suas células e os inversores do ARMOR-SERVER na placa, com o aspeto da app do telemóvel; guarda as definições na flash, liga-se ao Wi-Fi (procura as redes à volta), aceita um endereço fixo, mostra a hora no fuso escolhido, apaga-se passado um tempo, pede um PIN e procura uma vez por dia uma atualização assinada que uma pessoa instala com um toque. Um verificador de baterias e inversores (só leitura, desligado até ler o aviso) dá um veredicto com os motivos e as falhas que a unidade lista, pelo RS485 da placa e, com uma placa de adaptação, RS232, um UART TTL e CAN; até agora testado só com unidades simuladas.
* **O que não faz**: Enviar a uma bateria outra ordem que não seja apagar os contadores (e essa nunca foi testada com equipamento real), resolver já os problemas da rádio Wi-Fi nem instalar uma atualização sozinho.

**A seguir**

* Experimentar na placa uma atualização instalada pela rede.
* Experimentar na placa a configuração com o teclado no ecrã.
* Experimentar na placa a ordem de apagar contadores, com um servidor e uma bateria.
* A camada de placa partilhada com o ARMOR-NODE-HMI.
* Experimentar o verificador com baterias e inversores reais e a placa de adaptação.
* Testar na placa o leitor de etiquetas de bateria com a câmara frontal.
* Imprimir as etiquetas de bateria na impressora de etiquetas e medi-las.
* Testar na placa as secções das definições, a importação das definições e a atualização do chip de rádio.
* Experimentar na placa as ranhuras de firmware e a página de manutenção.
* Experimentar na placa o assistente de manutenção com um grupo de baterias real, a folha impressa das etiquetas das ranhuras e uma imagem enviada de um computador.
* Testar na placa o detalhe dos alarmes, a página de energia, os gráficos das células, a escolha da rede Wi-Fi e o ícone de atualização, e uma atualização pela rede outra vez, agora que as suas falhas são ditas.
* Testar na placa as ordens faladas, os alarmes repetidos, o silenciamento de um aviso, os gráficos do banco e a página da instalação.

## 🌍 Idiomas

O README e os textos existem em inglês, espanhol, francês, italiano, alemão, chinês, japonês e português europeu.

## 🔗 Projetos relacionados

O **A.R.M.O.R.** (Autonomous Radar & Multimodal Observation Range) é um sistema de segurança perimetral feito de repositórios independentes. Cada um tem a sua própria versão, os seus próprios testes e o seu próprio README; esta é a família:

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - Contratos de mensagens, validadores, vetores de conformidade e tipos gerados
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - Firmware de nó de campo para ESP32-S3 com três radares e o seu próprio painel web
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - Protocolos de inversores e baterias solares e as mensagens de um nó porta de ligação
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - Nó elétrico: contadores, a mensagem das leituras da rede e as regras de comutação
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - Nó e painel de alarme: zonas, armar, atrasos, sirene e PIN, com o servidor ou sem ele
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - Painel tátil: o estado do sistema num ecrã de parede, armar e reconhecer, e a casa do assistente de voz
* **ARMOR-NODE-SOLAR-HMI** (este repositório) - Ecrã tátil solar: as baterias e os inversores tal como o ARMOR-SERVER os conhece (funciona na sua placa real; a atualização pela rede ainda não foi experimentada nela)
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - A rede local: os seus dispositivos, a internet e o que muda
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - Coordenador central: telemetria, alarmes, dispositivos, leituras solares e câmaras
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - Consola web: câmaras, radar, alarmes, energia solar e o desenhador 2D/3D do local
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - Cliente de operador Android com radar 2D/3D em direto
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - Cliente de operador para iPhone
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - Cliente de relógio mínimo: avisos de alarme e confirmação de alarme
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - Política de inferência visual que explica as suas decisões e nunca atua
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - Zonas de câmara, máscaras e regras de deteção para o Jetson Orin NX
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - Intenções de voz offline com uma confirmação que não pode ser falsificada
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - Caixas, eletrónica e a matriz de aceitação em bancada
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - Implantação, a bancada de testes do CM5, cópias de segurança e TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - Simulador de telemetria offline com falhas repetíveis
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - Deteta, instala e atualiza os repositórios do próprio ecossistema
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - Arquitetura, base de segurança e a matriz de capacidades

## 📚 Documentação

* [Conceção](docs/DESIGN.md): as regras e o plano
* [Matriz de capacidades: o que está demonstrado e o que não está](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [Catálogo de projetos: versões e como os repositórios dependem uns dos outros](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [Registo de alterações deste repositório](CHANGELOG.md)

## 🤝 Contribuir e comunidade

* Antes de um pull request execute `python tools/armor_project_tool.py build-test .` e `python -I tools/armor_ci_validate.py`: ambos têm de passar. Consulte [CONTRIBUTING.md](CONTRIBUTING.md) e o [código de conduta](CODE_OF_CONDUCT.md).
* O README existe em oito idiomas e é gerado a partir das fontes do ARMOR-DOCS: uma alteração ao texto faz-se lá.
* Uma alteração a uma mensagem entre componentes começa no ARMOR-COMMON.
* Não descreva como a funcionar numa placa aquilo que só foi compilado.
* Comunique uma vulnerabilidade em privado: [SECURITY.md](SECURITY.md). Perguntas, ideias e relatórios: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTOR

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENÇA

GPL-3.0-or-later - consulte [LICENSE](LICENSE).
