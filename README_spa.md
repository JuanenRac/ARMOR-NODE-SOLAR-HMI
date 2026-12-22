<!-- =============================================================================
ARMOR-NODE-SOLAR-HMI
Copyright (C) JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/ARMOR_BANNER.svg" alt="Banner de ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

# 🔋 ARMOR-NODE-SOLAR-HMI

<p align="center">
  <a href="README.md">🇺🇸 English</a> |
  🇪🇸 <b>Español</b> |
  <a href="README_fra.md">🇫🇷 Français</a> |
  <a href="README_ita.md">🇮🇹 Italiano</a> |
  <a href="README_deu.md">🇩🇪 Deutsch</a> |
  <a href="README_zho.md">🇨🇳 简体中文</a> |
  <a href="README_jpn.md">🇯🇵 日本語</a> |
  <a href="README_por.md">🇵🇹 Português</a>
</p>

### La pantalla de energía de la casa: una pantalla táctil de 7 pulgadas que muestra las baterías, sus celdas y los inversores tal como los conoce ARMOR-SERVER

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 o posterior">
  <img src="https://img.shields.io/badge/Language-C%2B%2B17-00599c.svg" alt="Lenguaje">
  <img src="https://img.shields.io/badge/Board-ESP32--P4%207%20inch-e7352c.svg" alt="Board">
  <img src="https://img.shields.io/badge/Tests-54%20host%20programs-2ea44f.svg" alt="Pruebas">
  <img src="https://img.shields.io/badge/Version-0.3.4-0f6cbd.svg" alt="Versión">
  <img src="https://img.shields.io/badge/Maturity-functional-00E5FF.svg" alt="Madurez">
</p>

---

**Comprobación de honestidad - qué funciona hoy:** La pantalla funciona en la placa real (Guition JC1060P470C, ESP32-P4 con ESP32-C6): inicia sesión en ARMOR-SERVER por el cable o por Wi-Fi y muestra los totales, las baterías con sus celdas y los inversores, con los ajustes, el reloj, un PIN y la búsqueda de actualizaciones configurados en el cristal. La lógica y las pantallas también se prueban en un ordenador (54 programas de host). **Límites conocidos: la radio Wi-Fi es irregular, todavía no se ha instalado una actualización en la placa y la única orden a una batería (borrar sus contadores, apagada por defecto) solo se ha ejecutado con dobles de prueba, nunca con una placa, un servidor ni una batería.**

---

## 📋 De un vistazo

| | |
|---|---|
| Versión | `0.3.4` |
| Madurez | Funcional |
| Función | Pantalla táctil solar de A.R.M.O.R. (familia: Clients, padre: ARMOR-SERVER) |
| Tecnología | Núcleo y simulador en C++17, CMake; comprobaciones en Python |
| Pruebas | 54 programas de host |
| Placa | Guition JC1060P470C (ESP32-P4 con ESP32-C6, 7 pulgadas, 1024 x 600); funciona en ella, Wi-Fi con límites conocidos |
| Funciona en | Un ordenador con CMake, un compilador C++17 y Python 3.11+ |
| En hardware real | Funciona: las pantallas, el enlace con el servidor, los ajustes y la búsqueda de actualizaciones |
| Licencia | GPL-3.0-or-later |

**Ir a:** [Resumen](#-resumen) · [Arquitectura](#-arquitectura) · [Funciones](#-funciones) · [Seguridad](#-seguridad-y-protección) · [Inicio rápido](#-inicio-rápido) · [Pruebas](#-pruebas) · [Estructura](#-estructura-del-repositorio) · [Relacionados](#-proyectos-relacionados)

## 🚦 Estado del proyecto

Cada línea es una parte de este repositorio y la luz dice hasta dónde llega hoy. Está escrito con lo que el repositorio puede demostrar (pruebas, compilaciones, ejecuciones), no con lo que está planeado.

🟢 Hecho y verificado · 🟡 Funciona, con límites conocidos · 🟠 Parcial o sin verificar todavía · 🔴 No hecho o no funciona

| Área | Estado | Qué significa aquí |
|---|---|---|
| Software | 🟡 | Las pantallas, el enlace con el servidor, los ajustes, el reloj, el PIN y la búsqueda de actualizaciones funcionan en la placa; la Wi-Fi tiene límites conocidos. |
| Pruebas | 🟡 | Programas de host y dos comprobaciones contra ARMOR-COMMON; la placa se prueba a mano. |
| Interfaz | 🟡 | Las pantallas se dibujan en el panel y con un simulador en el ordenador; el aspecto sigue el de la app del móvil. El detalle de las alarmas, la página de energía y las gráficas de las celdas las dibuja el simulador y se prueban en un ordenador, no en una placa. |
| Hardware | 🟡 | Funciona en la Guition JC1060P470C (chip revisión 3.2, panel nuevo); la radio Wi-Fi es irregular. |
| Seguridad | 🟠 | El PIN y los ajustes sellados se usan en la placa; las actualizaciones firmadas solo se han probado en el ordenador; sin revisión independiente. |
| Actualizaciones | 🟠 | La búsqueda diaria de una versión nueva y la instalación con un toque están escritas; hay imágenes firmadas publicadas, pero todavía no se ha instalado una actualización en la placa. Una descarga fallida dice por qué (sin conexión, sin respuesta, redirección rechazada o un estado HTTP); la primera actualización por la red en la placa falló y su causa no está confirmada. |
| Integración | 🟡 | Inicia sesión en ARMOR-SERVER desde la placa y lee el equipo solar, por el cable o por Wi-Fi. |
| Documentación | 🟡 | README en ocho idiomas y la nota de diseño. |

## 🎯 Resumen

* Muestra la parte de energía de una instalación: totales, baterías, celdas e inversores.
* Lo lee todo del servidor por la red; no tiene cable serie ni de batería.
* Pasa a solo lectura, y lo dice, cuando los datos son antiguos.

## 🧩 Papel en A.R.M.O.R.

[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR) lee los equipos, [ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER) guarda lo que dicen y decide cada orden, y esta pantalla lo muestra. [ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI) es el panel de todo el sistema; este es solo de energía.

## 🏛️ Arquitectura

<p align="center">
  <img src="images/architecture.svg" alt="Arquitectura de ARMOR-NODE-SOLAR-HMI: el simulador, el núcleo probado y el servidor" width="100%">
</p>

## 🖼️ Capturas de pantalla

Capturadas en un banco de pruebas con datos de ejemplo inventados y sin ninguna instalación real detrás.

<p align="center">
  <img src="images/screenshots/summary.png" alt="Resumen" width="100%">
</p>

<p align="center"><em>Resumen: paneles, baterías y consumo unidos por líneas que siguen la potencia real.</em></p>

<p align="center">
  <img src="images/screenshots/flow.png" alt="Flujo de energía" width="100%">
</p>

<p align="center"><em>Flujo de energía: paneles, red, inversor, casa y baterías.</em></p>

<p align="center">
  <img src="images/screenshots/batteries.png" alt="Baterías" width="100%">
</p>

<p align="center"><em>Baterías: el conjunto y cada una de sus baterías.</em></p>

<p align="center">
  <img src="images/screenshots/detail.png" alt="Detalle de batería" width="100%">
</p>

<p align="center"><em>Detalle de una batería: cada celda, temperaturas y sus avisos.</em></p>

<p align="center">
  <img src="images/screenshots/inverters.png" alt="Inversores" width="100%">
</p>

<p align="center"><em>Inversores: red, salida, paneles, batería y carga.</em></p>

<p align="center">
  <img src="images/screenshots/alarms.png" alt="Alarmas" width="100%">
</p>

<p align="center"><em>Alarmas: lo que hay que mirar, con icono y palabra.</em></p>

<p align="center">
  <img src="images/screenshots/settings.png" alt="Ajustes" width="100%">
</p>

<p align="center"><em>Ajustes: el estado de la pantalla y seis secciones, cada una a un toque.</em></p>

<p align="center">
  <img src="images/screenshots/updates.png" alt="Actualizaciones" width="100%">
</p>

<p align="center"><em>Actualizaciones: esta pantalla, las dos ranuras de firmware y el chip de radio ESP32-C6.</em></p>

<p align="center">
  <img src="images/screenshots/system.png" alt="Sistema" width="100%">
</p>

<p align="center"><em>Sistema: PIN, comprobación de la placa, informe de fallo, reinicio, borrado de fábrica, registro y Acerca de.</em></p>

<p align="center">
  <img src="images/screenshots/about.png" alt="Acerca de" width="100%">
</p>

<p align="center"><em>Acerca de: el nuevo emblema de la familia.</em></p>

## ✨ Funciones

* Un valor que falta o es imposible no se muestra, nunca como cero.
* Celdas, módulos y baterías tienen un nivel con icono y palabra; solo parpadea una alarma, como mucho dos veces por segundo.
* PIN guardado como hash con sal, con bloqueos crecientes y sesión corta.
* Una operación de batería solo se ofrece si el servidor lo permite, los datos son recientes, el PIN está abierto y la persona ha confirmado.
* Se puede enviar una orden: borrar los contadores de una batería. Apagada por defecto y solo se activa en la pantalla con el PIN; el servidor conserva todas sus protecciones; puerto, número de serie y PIN de la cuenta se escriben, en dos pasos; la pantalla dice enviada, aceptada, rechazada, no enviada o desconocido, y nunca repite una orden.
* Quién fabricó el equipo y lo que dice la batería en tres niveles: aviso, protección y fallo de su electrónica, en rojo fijo.
* Simulador con seis escenarios, comprobado contra los esquemas de los mensajes.
* Pantallas a 1024 x 600 en ocho idiomas, dibujadas en el ordenador con el mismo código que el firmware.
* Pantalla de comprobación para el primer día: chip, memoria, panel, táctil, I2C, red por cable, barras de color y esquinas.
* Una web de la pantalla (apagada por defecto): muestra las mismas cifras y, con un segundo interruptor, configura la pantalla desde el navegador; la pantalla enseña la dirección o por qué no responde.
* Las dos ranuras de firmware a mano (pantalla, acceso web y consola): la otra solo se arranca con una imagen probada, y un arranque fallido se deshace. Probado en un ordenador, no en una placa.
* Una página de mantenimiento tras el PIN: datos de la placa, informe de fallo, registro con las contraseñas ocultas y borrado de fábrica. Dibujada por el simulador, no probada en una placa.
* La potencia se ve moverse en el resumen y en una página de flujo de energía; el ajuste `screen.animations` detiene todo el movimiento.
* Un solo emblema, dibujado con formas, en la imagen de arranque, en Acerca de y en el acceso web.
* Cada inversor muestra la tensión y la frecuencia de red y de salida, cada entrada de paneles (una o dos) con el total y la energía del día, si la casa se alimenta de la red, del sol o de la batería, y la prioridad de salida configurada. Solo se muestra. Dibujado por el simulador.
* Un modo de demostración con lecturas inventadas, marcado DEMO en todas las páginas.
* Un administrador de ficheros de la tarjeta microSD en las páginas web, apagado por defecto. No probado en una placa.
* Se puede preparar el firmware de un equipo desde un fichero de la microSD (tamaño, SHA-256, descripción y comprobaciones por batería o inversor), sin enviar nada a ningún equipo. Un inversor con dos entradas de paneles tiene una gráfica de cada una. Solo simulador y pruebas en ordenador.
* Ajustes en seis secciones (Red, Pantalla, Equipos, microSD, Actualizaciones, Sistema), ninguna a más de dos toques, con una tarjeta del estado de la pantalla arriba. Dibujado por el simulador, no probado en una placa.
* El chip de radio (ESP32-C6) se muestra en Acerca de, en la pantalla y en el acceso web (chip, firmware, versión de `esp_hosted`, enlace, Wi-Fi) y se puede actualizar desde la pantalla o el acceso web: una imagen más nueva se pone en la tarjeta microSD con una ficha firmada con la clave del firmware, no se ofrece nada si la firma no es correcta o su versión no es más nueva que la del chip, y no se envía nada antes de comprobar su tamaño, hash, chip y versión. El chip de radio de la placa ejecuta `esp_hosted` 3.1.0, como confirma Acerca de; la actualización desde la pantalla solo está probada en un ordenador.
* Los ajustes exportados a la tarjeta microSD se pueden recuperar, desde la pantalla o desde el acceso web: cada ajuste se muestra antes y después, y todo se aplica solo tras un segundo toque. Probado en un ordenador, no en una placa.
* Etiquetas de batería desde el acceso web: una página Etiquetas lista las baterías que conoce la pantalla e imprime hojas de 150 x 100 mm con seis etiquetas de 50 x 50 mm para una impresora térmica de etiquetas de 203 ppp, cada una con un QR `ARMOR-BAT:<marca>:<serie>` que dibuja la propia página, sin ninguna biblioteca. Probado en un ordenador; todavía no impreso en una impresora de etiquetas.
* Una batería encontrada por el QR de su etiqueta: la cámara frontal (OV02C10) está apagada salvo que una compilación la pida (`SOLAR_CAMERA`, apagada por defecto); donde se pide y responde, un botón Escanear abre la página de la batería cuya etiqueta se muestra, o dice que la etiqueta es de una batería que esta pantalla no muestra, o que no es una etiqueta de batería ARMOR. La cámara funciona solo mientras la vista está abierta y se apaga a los 60 s. No probado en una placa.
* La línea que dice qué celdas equilibra un módulo tiene su propia fila bajo las cifras de las celdas, ya no sobre la celda más baja y la más alta.
* Un segundo tipo de etiqueta de batería para los huecos: una hoja de seis etiquetas de 50 x 50 mm, cada una con el QR `ARMOR-SLOT:<nodo>:<dispositivo>:<dirección>` y el nodo, el grupo, el puerto y la dirección escritos al lado, hecha por la página de etiquetas del acceso web. Probado en un ordenador, aún no impreso en una impresora de etiquetas.
* El asistente de mantenimiento de baterías (ajuste `service.local`, apagado por defecto): guía a la persona paso a paso para retirar un módulo un tiempo o para siempre, sustituir uno o añadir uno; conoce cada batería por su código, solo avisa si una tensión difiere en más de 500 mV, recuerda en pantalla cada hora y vuelve al mismo paso tras un reinicio. Sus órdenes esperan en una bandeja de hasta 32 para la ruta `POST /api/v1/panel/solar/service` de ARMOR-SERVER, que ya existe; la pantalla las entrega de una en una y en orden, solo desde la casa o la VPN; una orden espera si no hay servidor, no hay sesión iniciada o la opción `solar.service` está apagada, y la que el servidor sigue rechazando pasados cinco minutos se suelta. La entrega solo está probada en un ordenador. Dibujado por el simulador y probado en un ordenador, no en una placa.
* Una ruta protegida `POST /api/v1/update/push` recibe una imagen de firmware enviada desde un ordenador: apagada por defecto (ajuste `web.push`), pide la cuenta y su contraseña, solo admite una imagen firmada con la clave de las versiones y más nueva que la que corre, y arranca la otra ranura, volviendo atrás si no arranca. Probado en un ordenador, no en una placa.
* Una red Wi-Fi de respaldo; una dirección pública HTTPS opcional del servidor, usada solo si la de casa no responde; actualizaciones de la pantalla desde el servidor ARMOR o la tarjeta microSD con las mismas comprobaciones de firma; la batería de la pantalla leída por su tensión, pitidos por el altavoz y una prueba de nivel del micrófono. Probado solo en un ordenador, no en una placa.
* Una vista de reloj, un botón que busca una versión nueva, los dos comprobadores en la demostración con equipos inventados y los ajustes guardados en la microSD (contraseñas solo si se activan, y cifradas). El acceso web también dibuja el flujo de energía y muestra las gráficas del historial. Probado en un ordenador.
* Placa adaptadora para el comprobador, en la cabecera JP1: RS232 TX GPIO2 / RX GPIO3 (MAX3232), UART TTL TX GPIO4 / RX GPIO5, CAN TX GPIO32 / RX GPIO33 (TJA1057, 120 ohm fijos); RS485 por J4 (GPIO26 / GPIO27). CAN solo escucha salvo que se active la confirmación de tramas; nunca se envía ninguna. Sin probar en la placa.
* El acceso web tiene una página de vista de reloj para leer desde el otro lado de la sala: la hora de la pantalla, la carga de las baterías, el modo del inversor (dice bypass cuando el inversor lo dice) y la potencia de los paneles y de la casa. Probado en un ordenador, no en una placa ni en un navegador contra ella.
* Las marcas de las páginas Resumen, Baterías e Inversores del acceso web se mueven como en la pantalla: dos puntos que giran mientras un inversor alimenta la casa, un halo para un fallo o un bypass, una luz por cada entrada de paneles que da corriente y una barra que se llena mientras una batería carga y se vacía mientras descarga. Una marca queda quieta con una lectura antigua, con `screen.animations` apagado y cuando el navegador pide menos movimiento. Solo simulador y pruebas de host, no probado en una placa.
* El acceso web puede preparar un firmware de equipo desde la tarjeta microSD: una página (con sesión iniciada y cambios desde la web activados) elige un archivo carpeta a carpeta, muestra su tamaño, SHA-256 y descripción y lo que dice de él cada batería o inversor, y anota una línea en la tarjeta. Ninguna orden envía nada a una batería, un inversor, un nodo ni al servidor, y en la demostración no se anota nada. Solo simulador y pruebas de host, no probado en una placa.
* Alarmas contadas por completo: cada línea de la página de Alarmas dice el equipo, la batería, la celda, qué le pasa a su valor y el límite que pasó, el nodo y desde cuándo la ve la pantalla, y un toque abre una página de detalle con una línea para cada cosa. Los niveles son ajustes (`alarm.cell_high`, `alarm.cell_low`, `alarm.spread`, `alarm.temp_high`, `alarm.temp_low`, `alarm.soc_low`; solo consola y fichero de ajustes) con los valores de antes por defecto, y `alarm.forget` dice cuánto puede faltar una alarma antes de que su tiempo empiece de nuevo. Dibujado por el simulador y probado en un ordenador, no probado en una placa.
* Avisos de batería del servidor en la página de Alarmas (solo lectura, `GET /api/v1/panel/solar/notices`): un título con la cuenta del propio servidor y una línea discreta para cada uno (batería y módulo, qué le pasa, nuevo, conocido o silenciado). Un servidor sin la ruta los deja como desconocidos y no se dice nada; desde la pantalla no se puede confirmar nada, y silenciar desde ella es un ajuste aparte (abajo). Solo simulador y pruebas de host.
* Una página de energía y gráficas de las celdas: desde la página de flujo de energía, Energía abre lo que el servidor contó para los inversores en un día, una semana o un mes (seis totales y barras en kWh, con la importación de red dicha como estimación); la página de celdas de una batería abre una gráfica por celda en una escala común, con su tensión mínima, máxima y última, una marca roja para una celda fuera de los límites y una última gráfica de la temperatura, de 1 h a 30 d. Ambas leen el servidor por el mismo enlace y sesión y vuelven a preguntar cada 30 s mientras están abiertas. Solo simulador y pruebas de host.
* Wi-Fi: un icono de cobertura en la cabecera (cuatro barras, una cruz, un triángulo de aviso o un enchufe de red) que abre Acerca de; un icono de refresco que vuelve a leer el servidor ahora; el ajuste `wifi.prefer` (`auto`, `main` o `backup`) para elegir la red a mano; un enlace más estable (sin sueño de la radio, canal de 20 MHz, el punto de acceso más fuerte del nombre, esperas crecientes tras un corte y una conexión abierta con keep-alive); y las cifras del enlace en Acerca de y en el acceso web. Pruebas de host; la radio sigue siendo irregular en la placa y estos cambios no están verificados allí.
* Una descarga de actualización fallida dice por qué: cuatro motivos de la red en los ocho idiomas (no pudo conectar, sin respuesta, redirección rechazada, un estado HTTP) en vez de uno, un servidor ocupado (5xx) se reintenta, y el registro tiene una línea por paso (`update: step N, host: ...`) que nunca lleva la dirección firmada. Pruebas de host; la primera actualización por la red en la placa falló y su causa no está confirmada.
* El PIN se pide una vez, al entrar en Ajustes, y queda abierto 1, 5 (por defecto) o 60 minutos; la exportación a la tarjeta microSD puede llevar las contraseñas, siempre cifradas con una frase (`sd.passwords`, apagado por defecto, con HTTPS en el acceso web); un ajuste Confirmar tramas CAN (apagado por defecto) deja que el controlador CAN confirme lo que oye, y nunca se envía ninguna trama. Pruebas de host, no probado en una placa.
* Órdenes habladas (`voice.orders`, apagado por defecto): un botón de la cabecera graba una orden, ARMOR-SERVER la pone por escrito (necesita `ARMOR_PANEL_VOICE=1`) y la pantalla solo actúa ante una frase exacta de una lista cerrada de diez órdenes en los ocho idiomas, guardada en `main/voice_config.json`. Las órdenes muestran páginas, leen las alarmas o paran el sonido; ninguna cambia nada. No hay palabra de activación: el micrófono solo graba tras el toque. Solo simulador y pruebas de host, sin probar en una placa.
* Repetición de las alarmas habladas (`sound.repeat`, apagado por defecto): mientras dura una alarma de una batería o de un inversor se vuelve a decir como fija `main/voice_config.json` (`speak.repeat`, 2 por defecto y como mucho 5), y la orden de callar la detiene. Los mensajes hablados están apagados por defecto. Sin probar en una placa.
* Silenciar un aviso de batería desde la pantalla (`alerts.silence`, apagado por defecto): un botón en cada aviso, una pregunta y después el PIN de la cuenta del panel. La orden se envía una sola vez, nunca por la dirección pública, y el servidor aplica su propio interruptor (`ARMOR_PANEL_SILENCE=1`) y sus comprobaciones de cuenta, origen y PIN; la alarma se sigue dando y guardando. Sin probar en una placa.
* Gráficas del banco entero (`view.bank`, apagado por defecto): los historiales de las pilas unidos en la pantalla con la regla de ARMOR-STUDIO. Sin probar en una placa.
* Página de la instalación (`view.topology`, apagado por defecto): qué pertenece a qué en la instalación de energía, solo lectura, desde la página del flujo de energía. Sin probar en una placa.
* La lectura RS-485 del comprobador dice cuántas celdas tiene la batería (`cell_count`, 15 o 16 por igual) y no inventa nada que la batería no diga (modelo, fabricante, número de serie, chip). Solo pruebas de host con unidades simuladas.
* La página de baterías dice cuánto le queda a cada banco (hasta lleno al cargar, hasta vacío al descargar, con la corriente de ahora y la regla de ARMOR-STUDIO) y, cuando las celdas están muy separadas, qué módulo y celda son la más baja y la más alta. Solo pruebas de host.
* Una actualización por Wi-Fi escribe con ritmo: tras cada bloque el bucle cede el procesador a las otras tareas con una pausa y alimenta el perro guardián (`CONFIG_SOLAR_OTA_PAUSE_MS`, 20 ms por defecto, y `CONFIG_SOLAR_OTA_BLOCK_BYTES`, 4096 por defecto, ambos en la configuración de compilación), igual para una imagen subida desde la página web; y el último paso, los bytes y el número de bloques se guardan en una memoria que un reinicio sin corte de corriente no borra y se muestran en Acerca de y en el estado web tras el reinicio. Solo pruebas de host con un transporte lento o cortado; no probado en una placa, y la causa del reinicio que atiende es la más probable según el código, no una demostrada.
* La página de baterías dice cuántas tomas lista el servidor y cuántas responden ahora («3», o «2 / 3» cuando una está desactualizada), como la parte superior del menú Baterías de ARMOR-STUDIO. Pruebas de host; no probado en una placa.

## 🔒 Seguridad y protección

| Amenaza | Defensa |
|---|---|
| Alguien adivina el PIN | Bloqueos crecientes que sobreviven a un reinicio; sesión corta que acaba sin toques |
| Se actúa con datos antiguos | Sin respuesta reciente la pantalla solo lee y no ofrece operaciones |
| Alguien lee la flash | Un PIN corto no resiste eso: la placa tendrá que cifrar su flash; el servidor sigue decidiendo cada orden |

## 🚀 Inicio rápido

**Requisitos:** CMake 3.16+, un compilador C++17 y Python 3.11+.

```powershell
python tools/armor_project_tool.py build-test .  # las pruebas de host (necesita CMake y un compilador C++17)
build/host/solar_sim cell-high                   # una respuesta del simulador
```

## 🧪 Pruebas

```powershell
python tools/armor_project_tool.py build-test .
python -I tools/armor_ci_validate.py
```

| Fichero | Qué cubre |
|---|---|
| `test_solar_data.cpp` | qué se lee y qué se descarta |
| `test_solar_view.cpp` | datos antiguos, niveles, parpadeo |
| `test_pin_gate.cpp` | hash del PIN, bloqueos, sesión |
| `test_write_gate.cpp` | cada motivo que impide una operación |
| `test_battery_order.cpp` | la orden a una batería: dos pasos, rechazos, silencios, nada enviado dos veces |
| `test_plant.cpp` | los seis escenarios |
| `test_screen_text.cpp` | cada texto en los ocho idiomas |
| `test_server_link.cpp` | la lectura del servidor: cortes, rechazos |
| `test_panel.cpp` | ajustes, consola serie, sesión, comprobación de actualización |
| `test_screen_model.cpp` | las alarmas listadas, cifras, pines |
| `test_slot_trust.cpp` | qué ranura de firmware se puede arrancar |
| `test_flow_model.cpp` | hacia dónde se ve ir la potencia |
| `test_battery_code.cpp` | el código de una etiqueta de batería, escrito y leído |
| `test_scan_model.cpp` | lo que dice la vista de escaneo con cada código leído |
| `test_radio_update.cpp` | el aviso del chip de radio, la ficha firmada de la actualización en la tarjeta microSD, la oferta, la prueba de su imagen y cada paso de la actualización |
| `test_order_log.cpp` | el historial de las órdenes enviadas al servidor, las órdenes que terminan en él y las cifras de la sesión del PIN desde el fichero de ajustes |
| `test_config_import.cpp` | importar los ajustes exportados a la tarjeta, ajuste a ajuste |
| `test_labels.js` | la página de etiquetas: el QR que dibuja y la hoja |
| `test_service_session.cpp` | las fases, preguntas y respuestas del asistente de mantenimiento de baterías |
| `test_remote_and_backup.cpp` | la red Wi-Fi de respaldo, la dirección pública y su contraseña, el firmware pedido al servidor |
| `test_board_extras.cpp` | la batería de la pantalla, sus sonidos y el nivel del micrófono |
| `test_push_gate.cpp` | cada motivo que rechaza una imagen de firmware empujada |
| `check_font_glyphs.py` | las fuentes tienen cada carácter |
| `check_simulator.py` | el simulador cumple los esquemas |
| `check_base_copies.py` | los ficheros compartidos coinciden con su origen |
| `test_energy_data.cpp` | la página de energía: totales, barras y huecos |
| `test_cell_history.cpp` | el historial de cada celda y sus gráficas |
| `test_notices_data.cpp` | los avisos de batería del servidor |
| `test_wifi_prefer.cpp` | la elección de la red Wi-Fi y el icono de refresco |
| `test_service_delivery.cpp` | las órdenes del modo de servicio entregadas al servidor |
| `test_screen_extras.cpp` | la orden hablada, silenciar un aviso, las gráficas del banco y la página de la instalación |
| `test_voice_orders.cpp` | las órdenes habladas: gramática, coincidencia y repeticiones |
| `test_ota_pacing.cpp` | el ritmo de una actualización escrita en la flash y la miga de pan de su último paso |

## 🏗️ Compilación y publicación

La release lleva un fichero por variante (revisión de pantalla, panel y Wi-Fi), compilado en GitHub Actions, con su hash y su firma, y una imagen completa grabada en la dirección 0 con `esptool`; la imagen de la aplicación sola se graba en 0x20000 y conserva los ajustes. **Probada en la Guition JC1060P470C con chip revisión 3.2 y panel nuevo; las demás variantes se compilan pero no se han probado.** El flujo `Screen pictures (simulator)` dibuja las pantallas.

## 📂 Estructura del repositorio

<p align="center">
  <img src="images/repository-structure.svg" alt="Estructura del repositorio de ARMOR-NODE-SOLAR-HMI" width="100%">
</p>

<details>
<summary>Versión en texto del árbol</summary>

```text
ARMOR-NODE-SOLAR-HMI/
├── core/
│   ├── solar_data.hpp       lo que se lee del servidor
│   ├── solar_view.hpp       datos antiguos, niveles, parpadeo
│   ├── pin_gate.hpp         el PIN de la pantalla
│   ├── battery_order.hpp    la orden a una batería
│   ├── write_gate.hpp       cuándo se ofrece operar una batería
│   ├── screen_text.hpp      textos en 8 idiomas
│   ├── screen_model.hpp     alarmas y cifras
│   ├── server_link.hpp      lee el servidor
│   ├── history_data.hpp     histórico de un conjunto del servidor
│   ├── chart_model.hpp      gráficas: escala, zoom, puntos
│   ├── web_config.hpp       cambios desde el navegador
│   ├── panel_*.hpp          ajustes, consola, sesión
│   ├── update_policy.hpp    qué imagen se instala
│   ├── slot_trust.hpp       qué ranura puede arrancar
│   ├── flow_model.hpp       hacia dónde va la potencia
│   ├── device_facts.hpp     lo que el equipo dice de sí
│   ├── crash_store.hpp      el informe de fallo guardado
│   ├── board_p4_jc1060.h    pines de la placa
│   ├── json.hpp             de la base de firmware común
│   ├── hmac_sha256.hpp      de la base de firmware común
│   ├── tester_eval.hpp      límites y veredicto
│   └── tester_drivers.hpp   lectores de protocolo
├── main/
│   ├── ui.cpp               las páginas solares
│   ├── diag_ui.cpp          comprobación de placa
│   ├── board.c              pantalla, táctil, red
│   ├── link.cpp             lee el servidor
│   ├── store.cpp            ajustes en flash
│   ├── serial_console.cpp   la consola serie
│   ├── ota.cpp              actualizaciones firmadas
│   ├── web_panel.cpp        el acceso web
│   ├── emblem.cpp           el emblema, dibujado
│   ├── motion.cpp           el movimiento en pantalla
│   ├── app_main.cpp         arranque y registro
│   ├── fonts/               fuentes de pantalla
│   └── tester_ui.cpp        pantalla del comprobador
├── components/
│   └── fatfs/               FAT con exFAT activo
├── solar_wifi/
│   └── solar_wifi.c         Wi-Fi por el ESP32-C6
├── simulator/
│   ├── plant.hpp            seis escenarios
│   ├── main.cpp             imprime las respuestas
│   ├── screens/             capturas en el PC
│   └── tester_sim.hpp       unidades simuladas
├── tests/                   pruebas de host y de contrato
├── docs/                    diseño y fuentes de figuras
├── CMakeLists.txt           proyecto del firmware
├── sdkconfig.defaults       ajustes de compilación
├── partitions.csv           reparto de la flash
├── variants/                otro chip o panel
├── panel/                   páginas web
├── tools/                   comprobaciones comunes
├── images/                  banner, figuras, capturas
├── .github/                 flujos y formularios
├── armor.project.json       manifiesto
├── CHANGELOG.md             cambios
├── LICENSE                  GPL-3.0-or-later
├── CONTRIBUTING.md          cómo contribuir
├── CODE_OF_CONDUCT.md       código de conducta
├── SECURITY.md              informar de fallos de seguridad
└── SUPPORT.md               pedir ayuda
```

</details>

## 🗺️ Hoja de ruta y límites conocidos

**Límites conocidos hoy**

* **Qué hace**: Muestra los totales, las baterías con sus celdas y los inversores de ARMOR-SERVER en la placa, con el aspecto de la app del móvil; guarda sus ajustes en flash, se une a la Wi-Fi (busca las redes de alrededor), admite una dirección fija, muestra la hora en la zona elegida, se apaga tras un tiempo, pide un PIN y busca una vez al día una actualización firmada que una persona instala con un toque. Un comprobador de baterías e inversores (solo lectura, apagado hasta leer su aviso) da un veredicto con los motivos y los fallos que lista la unidad, por el RS485 de la placa y, con una placa de adaptación, RS232, un UART TTL y CAN; hasta ahora probado solo con unidades simuladas.
* **Qué no hace**: Enviar a una batería otra orden que no sea borrar sus contadores (y esa nunca se ha probado con equipos reales), resolver aún los problemas de la radio Wi-Fi ni instalar una actualización por sí sola.

**Lo siguiente**

* Probar en la placa una actualización instalada por la red.
* Probar en la placa la configuración con el teclado en pantalla.
* Probar en la placa la orden de borrar contadores, con un servidor y una batería.
* La capa de placa compartida con ARMOR-NODE-HMI.
* Probar el comprobador con baterías e inversores reales y la placa de adaptación.
* Probar en la placa el lector de etiquetas de batería con la cámara frontal.
* Imprimir las etiquetas de batería en la impresora de etiquetas y medirlas.
* Probar en la placa las secciones de los ajustes, la importación de ajustes y la actualización del chip de radio.
* Probar en la placa las ranuras de firmware y la página de mantenimiento.
* Probar en la placa el asistente de mantenimiento con un grupo de baterías real, la hoja impresa de etiquetas de los huecos y una imagen empujada desde un ordenador.
* Probar en la placa el detalle de las alarmas, la página de energía, las gráficas de las celdas, la elección de la red Wi-Fi y el icono de refresco, y una actualización por la red otra vez, ahora que se dicen sus fallos.
* Probar en la placa las órdenes habladas, la repetición de alarmas, el silenciado de un aviso, las gráficas del banco y la página de la instalación.

## 🌍 Idiomas

El README y los textos existen en inglés, español, francés, italiano, alemán, chino, japonés y portugués de Portugal.

## 🔗 Proyectos relacionados

**A.R.M.O.R.** (Autonomous Radar & Multimodal Observation Range) es un sistema de seguridad perimetral hecho de repositorios independientes. Cada uno tiene su propia versión, sus propias pruebas y su propio README; esta es la familia:

* **[ARMOR-COMMON](https://github.com/JuanenRac/ARMOR-COMMON)** - Contratos de mensajes, validadores, vectores de conformidad y tipos generados
* **[ARMOR-NODE-RADAR](https://github.com/JuanenRac/ARMOR-NODE-RADAR)** - Firmware de nodo de campo para ESP32-S3 con tres radares y su propio panel web
* **[ARMOR-NODE-SOLAR](https://github.com/JuanenRac/ARMOR-NODE-SOLAR)** - Protocolos de inversores y baterías solares y los mensajes de un nodo pasarela
* **[ARMOR-NODE-ELECTRICAL](https://github.com/JuanenRac/ARMOR-NODE-ELECTRICAL)** - Nodo eléctrico: medidores, el mensaje de las lecturas de la red y las reglas de maniobra
* **[ARMOR-NODE-ALARM](https://github.com/JuanenRac/ARMOR-NODE-ALARM)** - Nodo y panel de alarma: zonas, armado, retardos, sirena y PIN, con el servidor o sin él
* **[ARMOR-NODE-HMI](https://github.com/JuanenRac/ARMOR-NODE-HMI)** - Panel táctil: el estado del sistema en una pantalla de pared, armar y reconocer, y el hogar del asistente de voz
* **ARMOR-NODE-SOLAR-HMI** (este repositorio) - Pantalla táctil solar: las baterías y los inversores tal como los conoce ARMOR-SERVER (funciona en su placa real; la actualización por red no se ha probado en ella)
* **[ARMOR-NETWORK](https://github.com/JuanenRac/ARMOR-NETWORK)** - La red local: sus dispositivos, internet y lo que cambia
* **[ARMOR-SERVER](https://github.com/JuanenRac/ARMOR-SERVER)** - Coordinador central: telemetría, alarmas, dispositivos, lecturas solares y cámaras
* **[ARMOR-STUDIO](https://github.com/JuanenRac/ARMOR-STUDIO)** - Consola web: cámaras, radar, alarmas, energía solar y el diseñador 2D/3D del emplazamiento
* **[ARMOR-ANDROID-CONTROL](https://github.com/JuanenRac/ARMOR-ANDROID-CONTROL)** - Cliente de operador Android con radar 2D/3D en vivo
* **[ARMOR-IOS-CONTROL](https://github.com/JuanenRac/ARMOR-IOS-CONTROL)** - Cliente de operador para iPhone
* **[ARMOR-WATCH](https://github.com/JuanenRac/ARMOR-WATCH)** - Cliente de reloj mínimo: avisos de alarma y confirmación de alarma
* **[ARMOR-SERVER-AI](https://github.com/JuanenRac/ARMOR-SERVER-AI)** - Política de inferencia visual que explica sus decisiones y nunca actúa
* **[ARMOR-VISION](https://github.com/JuanenRac/ARMOR-VISION)** - Zonas de cámara, máscaras y reglas de detección para la Jetson Orin NX
* **[ARMOR-VOICE-AI](https://github.com/JuanenRac/ARMOR-VOICE-AI)** - Intenciones de voz sin conexión con una confirmación que no se puede falsificar
* **[ARMOR-HARDWARE](https://github.com/JuanenRac/ARMOR-HARDWARE)** - Cajas, electrónica y la matriz de aceptación en banco
* **[ARMOR-DEVOPS](https://github.com/JuanenRac/ARMOR-DEVOPS)** - Despliegue, el banco de pruebas de la CM5, copias de seguridad y TLS
* **[ARMOR-SIMULATOR](https://github.com/JuanenRac/ARMOR-SIMULATOR)** - Simulador de telemetría sin conexión con fallos repetibles
* **[ARMOR-UPDATER](https://github.com/JuanenRac/ARMOR-UPDATER)** - Detecta, instala y actualiza los repositorios del propio ecosistema
* **[ARMOR-DOCS](https://github.com/JuanenRac/ARMOR-DOCS)** - Arquitectura, base de seguridad y la matriz de capacidades

## 📚 Documentación

* [Diseño](docs/DESIGN.md): las reglas y el plan
* [Matriz de capacidades: qué está demostrado y qué no](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/CAPABILITY_MATRIX.md)
* [Catálogo de proyectos: versiones y cómo dependen unos repositorios de otros](https://github.com/JuanenRac/ARMOR-DOCS/blob/main/docs/PROJECT_CATALOG.md)
* [Registro de cambios de este repositorio](CHANGELOG.md)

## 🤝 Contribuir y comunidad

* Antes de un pull request ejecuta `python tools/armor_project_tool.py build-test .` y `python -I tools/armor_ci_validate.py`: ambos deben pasar. Consulta [CONTRIBUTING.md](CONTRIBUTING.md) y el [código de conducta](CODE_OF_CONDUCT.md).
* El README existe en ocho idiomas y se genera desde las fuentes de ARMOR-DOCS: un cambio de texto se hace allí.
* Un cambio en un mensaje entre componentes empieza en ARMOR-COMMON.
* No describas como funcionando en una placa lo que solo se ha compilado.
* Informa de una vulnerabilidad en privado: [SECURITY.md](SECURITY.md). Preguntas, ideas e informes: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTOR

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENCIA

GPL-3.0-or-later - véase [LICENSE](LICENSE).
