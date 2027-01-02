// ARMOR-NODE-SOLAR-HMI - the pages of the web access: the same menu as the field nodes (Summary, Network, Configuration, Update, Checker, System, Diagnostics, About) and the battery
// labels (drawn by labels.js, which the build joins in front of this file). Changes are sent only
// while the screen allows them (the board checks it, not this page); everything is written with textContent, so that no name sent by an equipment can become part of the page. The words are in text.js.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
'use strict';

const PAGES = ['summary', 'clock', 'batteries', 'inverters', 'files', 'checker', 'firmware', 'labels', 'network', 'config', 'system', 'update', 'diagnostics', 'help', 'about'];
const ICONS = { summary: '◎', clock: '◷', batteries: '▮', inverters: '⚡', files: '▤', checker: '☀', firmware: '▣', labels: '▦', network: '⇄', config: '⚙', system: '☺', update: '⟳', diagnostics: '♥', help: '?', about: 'ⓘ' };
// The groups of the menu, as in the field nodes.
const GROUP_OF = { summary: 'grp_screen', clock: 'grp_screen', batteries: 'grp_solar', inverters: 'grp_solar', files: 'grp_screen', checker: 'grp_solar', firmware: 'grp_solar', labels: 'grp_solar', network: 'network', config: 'config', system: 'system', update: 'system', diagnostics: 'system', help: 'system', about: 'system' };
const LANGUAGE_NAMES = { en: 'English', es: 'Español', de: 'Deutsch', fr: 'Français', it: 'Italiano', ja: '日本語', zh: '中文', pt: 'Português' };

// DEMO, fixed over every page (also the sign-in) while the screen shows made-up readings. The word is the same in the eight languages.
function demoBadge(on) {
  const there = document.getElementById('demo-badge');
  if (on && !there) {
    const badge = el('div', { id: 'demo-badge', role: 'status' }, 'DEMO');
    Object.assign(badge.style, { position: 'fixed', top: '.4rem', left: '50%', transform: 'translateX(-50%)', zIndex: '99', background: '#ef4444', color: '#fff', fontWeight: '700', letterSpacing: '.15em', padding: '.3rem 1.4rem', borderRadius: '.5rem', pointerEvents: 'none' });
    document.body.append(badge);
  } else if (!on && there) there.remove();
}

// The page written in the address (#/network), so that a reload stays where it was.
function pageOfAddress() {
  const asked = window.location.hash.replace(/^#\//, '');
  return PAGES.includes(asked) ? asked : 'summary';
}

const state = { language: 'en', session: null, page: pageOfAddress(), timer: 0, following: false, uploading: false, link: '', topic: 'summary', log: { next: 0, text: '' } };

function t(key) {
  const row = TEXT[key];
  if (!row) return key;
  return row[LANGUAGES.indexOf(state.language)] || row[0];
}

function el(tag, attributes, ...children) {
  const node = document.createElement(tag);
  for (const [name, value] of Object.entries(attributes || {})) {
    if (name === 'class') node.className = value;
    else if (name.startsWith('on')) node.addEventListener(name.slice(2), value);
    else node.setAttribute(name, value);
  }
  for (const child of children) if (child !== null && child !== undefined && child !== false) node.append(child);
  return node;
}

async function api(path, body) {   // `path` may carry a query
  const options = { credentials: 'same-origin', headers: { 'X-Requested-With': 'armor' } };
  if (body !== undefined) {
    options.method = 'POST';
    options.headers['Content-Type'] = 'application/json';
    options.body = JSON.stringify(body);
  }
  const answer = await fetch('/api/v1/' + path, options);
  const data = await answer.json().catch(() => ({}));
  return { status: answer.status, data };
}

function figure(value, unit, decimals = 0) {
  return value === null || value === undefined ? '-' : Number(value).toFixed(decimals) + ' ' + unit;
}

function list(pairs) {
  const dl = el('dl', { class: 'kv' });
  for (const [name, value] of pairs) dl.append(el('dt', {}, name), el('dd', {}, value === '' || value === undefined ? '-' : String(value)));
  return dl;
}

function card(title, ...children) {
  return el('section', { class: 'card' }, el('h2', {}, title), ...children);
}

const actions = (...buttons) => el('div', { class: 'actions' }, ...buttons);
const wide = (...cards) => el('div', { class: 'grid wide' }, ...cards);

const yes = (on) => (on ? t('on') : t('off'));
const held = (set) => (set ? t('set') : t('not_set'));

// ---- the pages -----------------------------------------------------------------------------------------------------------------

const size = (bytes) => (bytes >= 1048576 ? (bytes / 1048576).toFixed(1) + ' MB' : Math.round(bytes / 1024) + ' kB');

function uptime(seconds) {
  const d = Math.floor(seconds / 86400);
  const h = Math.floor((seconds % 86400) / 3600);
  const m = Math.floor((seconds % 3600) / 60);
  return (d ? d + ' d ' : '') + (d || h ? h + ' h ' : '') + m + ' min';
}

// The radio chip: its firmware beside the library of this image, and a clear warning when they differ. When this build can update it, the way to the update page.
// The demonstration adds a radio of its own, marked as made up and never offered.
function radioCard(radio) {
  if (radio.state === 'none') return card(t('radio_chip'), el('p', { class: 'muted' }, t('radio_none')));
  const bad = radio.state === 'major' || radio.state === 'minor';
  const offer = radio.offer && !radio.demo ? [el('p', { class: 'muted' }, t('radio_offer')), actions(el('button', { type: 'button', class: 'b', onclick: () => go('update') }, t('radio_update')))] : [];
  return card((radio.demo ? 'DEMO · ' : '') + t('radio_chip'), radio.demo ? el('div', { class: 'note' }, t('radio_demo')) : null,
    bad ? el('div', { class: radio.state === 'major' ? 'note bad' : 'note' }, t('radio_' + radio.state)) : null,
    list([[t('radio_host'), radio.host], [t('radio_coprocessor'), radio.coprocessor], [t('state'), bad ? t('radio_differs') : t('radio_' + radio.state)]]), ...offer);
}

// Where an update of the radio chip is, as one line; '' when none ran.
function radioStep(radio) {
  const sending = ['asking', 'begin', 'writing'].includes(radio.update);
  if (sending) return t('radio_step_sending') + ' ' + (radio.total ? Math.floor((radio.sent * 100) / radio.total) : 0) + ' %';
  if (['ending', 'activating'].includes(radio.update)) return t('radio_step_ending');
  if (['reading', 'checking', 'done'].includes(radio.update)) return t('radio_step_' + radio.update);
  return '';
}

// What the microSD card holds for the radio chip, as one line: the signed update found there, or why nothing is offered. '' while the card has not been looked at.
function radioCardLine(radio) {
  return radio.card ? t('rc_' + radio.card).replace('{}', radio.image || '') : '';
}

// The update of the radio chip from the signed image on the microSD card (newer than the firmware of the chip, signature proved by the screen): the word RADIO and the current
// password, then a last question. It never starts by itself, and the screen restarts at the end.
function radioUpdateCard(radio, edit) {
  if (radio.state === 'none') return null;
  const running = !['idle', 'failed'].includes(radio.update);
  const parts = [list([[t('radio_coprocessor'), radio.coprocessor || t('not_read')], [t('radio_image'), radio.image || t('not_read')]])];
  if (radioCardLine(radio)) parts.push(el('div', { class: radio.card === 'ready' ? 'note info' : 'note' }, radioCardLine(radio)));
  if (running) parts.push(el('div', { class: 'note info' }, radioStep(radio)));
  else if (radio.update === 'failed') parts.push(el('div', { class: 'note bad' }, t(radio.reason) || radio.reason));
  if (!radio.offer || running) {
    if (!running) parts.push(el('p', { class: 'muted' }, t('radio_not_offered')));
    return card(t('radio_update'), ...parts);
  }
  const said = el('div', {});
  const word = el('input', { maxlength: '5', placeholder: 'RADIO', autocapitalize: 'characters' });
  const current = passwordBox({ autocomplete: 'current-password', maxlength: '64' });
  const button = el('button', { type: 'button', class: 'b danger', onclick: async () => {
    if (!window.confirm(t('radio_confirm'))) return;
    await send(said, 'radio/update', { confirm: word.value, current: current.input.value });
    state.following = true;
    window.setTimeout(draw, 1500);
  } }, t('radio_update'));
  word.disabled = !edit;
  current.input.disabled = !edit;
  button.disabled = !edit;
  return card(t('radio_update'), ...parts, el('p', { class: 'muted' }, t('radio_update_help').replace('{}', radio.image)), field(t('radio_word'), word), field(t('current_password'), current.view), actions(button), said);
}

function boardCards(b) {
  const m = b.memory;
  const parts = (free, least, largest) => [[t('mem_free'), size(free)], [t('mem_least'), size(least)], [t('mem_largest'), size(largest)]];
  const cards = [
    card(t('board_title'), list([[t('chip'), b.chip], [t('cores'), b.cores], [t('cpu_clock'), b.cpu_mhz + ' MHz'], [t('version'), b.version], ['ESP-IDF', b.idf], [t('variant'), b.variant],
      [t('uptime'), uptime(b.uptime_s)], [t('last_reset'), t('reset_' + b.reset.replaceAll(' ', '_'))], [t('temperature'), b.temperature_c === null ? t('not_read') : b.temperature_c.toFixed(1) + ' °C']])),
    radioCard(b.radio),
    ...(b.battery && b.battery !== '--' ? [card(t('own_battery'), list([[t('own_battery'), b.battery]]), el('p', { class: 'muted' }, t('own_battery_help')))] : []),
    ...(b.demo_radio ? [radioCard(b.demo_radio)] : []),
    card(t('internal_memory'), list(parts(m.internal_free, m.internal_min, m.internal_largest))),
    card('PSRAM', list([[t('mem_total'), size(m.psram_total)], ...parts(m.psram_free, m.psram_min, m.psram_largest)])),
    card('Flash', list([[t('mem_total'), size(b.flash_bytes)], ...b.slots.filter((s) => s.running).map((s) => [t('running_from'), s.name])]))];
  for (const i of b.interfaces) {
    const rows = [[t('address'), i.address], [t('mask'), i.mask], [t('gateway'), i.gateway], ['MAC', i.mac]];
    if (i.rssi !== undefined) rows.push([t('signal'), i.rssi + ' dBm'], [t('channel'), i.channel]);
    cards.push(card(i.name, list(rows)));
  }
  cards.push(card(t('server'), list([[t('address'), b.server || t('not_set')], [t('tls'), yes(b.server_tls)], [t('state'), b.link]])));
  cards.push(card(t('time_title'), list([[t('time_now'), b.local_time], [t('time_zone'), b.time_zone]])));
  return cards;
}

// ---- the equipment: everything the screen holds, already named by the board in the language asked (data.view) -----------------
const opened = new Set();   // what a person unfolded stays unfolded when the page is read again

const pill = (level, text) => el('span', { class: 'pill ' + level }, text);
const rowsOf = (rows) => list(rows.map(([name, value]) => [name, value]));

function fold(key, title, ...children) {
  const node = el('details', {}, el('summary', {}, title), ...children);
  node.open = opened.has(key);
  node.addEventListener('toggle', () => { if (node.open) opened.add(key); else opened.delete(key); });
  return node;
}

function factsOf(facts) {
  const parts = [];
  let rows = [];
  const flush = () => { if (rows.length) parts.push(list(rows)); rows = []; };
  for (const [name, value] of facts) {
    if (value === '') { flush(); parts.push(el('h3', {}, name)); } else rows.push([name, value]);
  }
  flush();
  return parts;
}

function headOf(item) {
  return [el('div', { class: 'pills' }, pill(item.level, item.mark)), item.note ? el('div', { class: item.level === 'bad' ? 'note bad' : 'note' }, item.note) : null];
}

function cellsOf(cells) {
  const colour = { ok: 'var(--line)', warn: 'var(--warn)', bad: 'var(--bad)' };
  const grid = el('div', {});
  Object.assign(grid.style, { display: 'grid', gap: '.35rem', gridTemplateColumns: 'repeat(auto-fill, minmax(82px, 1fr))' });
  for (const cell of cells) {
    const box = el('div', {}, el('div', { class: 'hint' }, cell.n + (cell.balancing ? ' *' : '') + (cell.poor ? ' !' : '')), el('div', { class: 'mono' }, cell.v));
    Object.assign(box.style, { border: '1px solid ' + colour[cell.level], borderRadius: '8px', padding: '.3rem .45rem', fontSize: '.78rem' });
    grid.append(box);
  }
  return grid;
}

function moduleView(view, battery, module) {
  const key = battery.title + '/' + module.title;
  return card(module.title, ...headOf(module), rowsOf(module.rows),
    module.cells.length ? el('div', {}, el('h3', {}, view.cells), cellsOf(module.cells)) : null,
    module.facts.length ? fold(key + '/facts', view.details, ...factsOf(module.facts)) : null,
    module.counters.length ? fold(key + '/counters', view.counters, rowsOf(module.counters.map((c) => [(c.raised ? '⚠ ' : '') + c.name, c.value]))) : null);
}

function linkNotes(data) {
  return data.link === 'online' ? [] : [above(el('div', { class: 'note' }, t(data.link === 'stale' ? 'old_data' : 'waiting')))];
}

// ---- charts and the flow of energy ------------------------------------------------------------------------------------------------
// The history comes from the server through the screen (GET /api/v1/history), the same the chart page of the screen draws. The pages are drawn again every few
// seconds, so what was read is kept here and a chart asks again only after a minute; a gap in the readings stays a gap in the line.
const charts = {};   // by node/device: { minutes, metric, data, asked, open }
// The look of the charts, the flow of energy, the moving marks and the clock view: style.css is the copy shared by every panel, so the rules only this page needs are added here.
// The page's policy (Content-Security-Policy: default-src 'self') refuses a <style> element made by a script, which left the charts black and without lines: the rules go
// in a style sheet built by the script, which the policy allows; a browser without them gets the element (and the plain look).
(function addChartStyle() {
  const rules = [
  ".chart { display: block; width: 100%; height: auto; margin-top: .6rem; }",
  ".chart .grid-line { stroke: var(--line-soft); stroke-width: 1; }",
  ".chart .axis { fill: var(--muted); font: 11px var(--mono); }",
  ".chart .line { fill: none; stroke: var(--accent); stroke-width: 2; stroke-linejoin: round; }",
  ".flow { display: block; width: 100%; max-width: 420px; height: auto; margin: .4rem auto 0; }",
  ".flow .hub { fill: var(--button); stroke: var(--accent-2); stroke-width: 2; }",
  ".flow .wire { stroke: var(--line); stroke-width: 3; }",
  ".flow .wire.live { stroke: var(--accent); stroke-dasharray: 8 6; animation: flow-in 1.2s linear infinite; }",
  ".flow .wire.live.out { animation-name: flow-out; }",
  ".flow .flow-name { fill: var(--muted); font: 11px var(--mono); }",
  ".flow .flow-value { fill: var(--strong); font: 600 13px var(--sans); }",
  "@keyframes flow-in { to { stroke-dashoffset: -14; } }",
  "@keyframes flow-out { to { stroke-dashoffset: 14; } }",
  "@media (prefers-reduced-motion: reduce) { .flow .wire.live { animation: none; } }",
  ".marks { display: flex; align-items: center; gap: .6rem; margin: .3rem 0; }",
  ".act { position: relative; width: 20px; height: 20px; border-radius: 50%; }",
  ".act i { position: absolute; top: 7px; width: 7px; height: 7px; border-radius: 50%; background: currentColor; }",
  ".act i:first-child { left: 0; }",
  ".act i:last-child { right: 0; }",
  ".act.still i:first-child { left: 6px; }",
  ".act.still i:last-child { display: none; }",
  ".light { display: inline-block; width: 12px; height: 12px; border-radius: 50%; background: #FFB020; }",
  ".cellbar { display: inline-block; width: 64px; height: 14px; border: 1px solid var(--line); border-radius: 4px; overflow: hidden; }",
  ".cellbar.wide { width: 60%; }",
  ".cellbar i { display: block; height: 100%; background: var(--ok); }",
  ".face { margin: 0 auto; width: min(460px, 100%); aspect-ratio: 1; border-radius: 50%; background: var(--button); border: 1px solid var(--line); display: flex; flex-direction: column; align-items: center; justify-content: center; gap: .4rem; text-align: center; }",
  ".face-time { font-size: 3.4rem; font-weight: 600; }",
  ".face-soc { font-size: 2.4rem; }",
  ".face-mode { font-size: 1.2rem; }",
  ".face-sides { display: flex; gap: 2.4rem; }",
  ".face-value { font-size: 1.15rem; }",
  "@keyframes turn { to { transform: rotate(360deg); } }",
  "@keyframes halo { 50% { box-shadow: 0 0 0 6px currentColor; opacity: .55; } }",
  "@keyframes breathe { 50% { opacity: .35; } }",
  "@keyframes fill { from { width: 8%; } }",
  "@keyframes drain { to { width: 8%; } }",
  "@media (prefers-reduced-motion: reduce) { .marks *, .face * { animation: none !important; } }",
  ".label-preview svg { display: block; width: 100%; max-width: 640px; height: auto; margin: .6rem 0; background: #fff; border: 1px solid var(--line); }",
  ".label-pick { display: flex; gap: .5rem; align-items: center; margin: .4rem 0; }"
  ].join("\n");
  try {
    const sheet = new CSSStyleSheet();
    sheet.replaceSync(rules);
    document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
    return;
  } catch (error) { /* an older browser */ }
  const style = document.createElement("style");
  style.textContent = rules;
  document.head.appendChild(style);
})();

const RANGES = [[60, 'range_hour'], [360, 'range_6h'], [1440, 'range_day'], [10080, 'range_week'], [43200, 'range_month']];
const SVG = 'http://www.w3.org/2000/svg';
function svgEl(tag, attributes, ...children) {
  const node = document.createElementNS(SVG, tag);
  for (const [name, value] of Object.entries(attributes || {})) node.setAttribute(name, value);
  for (const child of children) if (child) node.append(child);
  return node;
}

function chartState(item, kind) {
  const key = item.node + '/' + item.device;
  if (!charts[key]) charts[key] = { node: item.node, device: item.device, minutes: 1440, metric: kind === 'inverter' ? 'pv' : 'soc', data: null, asked: 0, open: false };
  return charts[key];
}

async function readChart(c, redraw) {
  c.asked = Date.now();
  const mine = c.turn = (c.turn || 0) + 1;
  for (let tries = 0; tries < 15; tries++) {
    const answer = await api('history?node=' + encodeURIComponent(c.node) + '&device=' + encodeURIComponent(c.device) + '&minutes=' + c.minutes).catch(() => null);
    if (mine !== c.turn) return;   // another range was asked meanwhile
    if (!answer || answer.status !== 200) { c.data = { state: 'failed', points: [], present: [] }; break; }
    if (answer.data.state !== 'loading') { c.data = answer.data; break; }
    await new Promise((resolve) => window.setTimeout(resolve, 2000));
  }
  redraw();
}

function plot(data, metric) {
  const index = data.metrics.indexOf(metric);
  const points = data.points.filter((p) => p.v[index] !== null);
  if (!points.length) return el('p', { class: 'muted' }, t('chart_empty'));
  const width = 640, height = 220, left = 56, bottom = 24, top = 8;
  const t0 = data.points[0].t, t1 = data.points[data.points.length - 1].t || t0 + 1;
  let low = Math.min(...points.map((p) => p.v[index])), high = Math.max(...points.map((p) => p.v[index]));
  if (high === low) { high += 1; low -= 1; }
  const x = (t) => left + ((t - t0) / Math.max(1, t1 - t0)) * (width - left - 8);
  const y = (v) => top + (1 - (v - low) / (high - low)) * (height - top - bottom);
  let path = '', pen = false;
  for (const p of data.points) {   // a missing value lifts the pen: the line is never joined over a gap
    const v = p.v[index];
    if (v === null) { pen = false; continue; }
    path += (pen ? 'L' : 'M') + x(p.t).toFixed(1) + ',' + y(v).toFixed(1);
    pen = true;
  }
  const svg = svgEl('svg', { viewBox: '0 0 ' + width + ' ' + height, class: 'chart', role: 'img', 'aria-label': t('m_' + metric) });
  for (const v of [low, (low + high) / 2, high]) {
    svg.append(svgEl('line', { x1: left, x2: width - 8, y1: y(v), y2: y(v), class: 'grid-line' }),
      svgEl('text', { x: left - 6, y: y(v) + 4, 'text-anchor': 'end', class: 'axis' }, document.createTextNode(Number(v.toFixed(2)).toString())));
  }
  const when = (t) => new Date(t).toLocaleString(state.language, data.minutes > 1440 ? { day: 'numeric', month: 'short' } : { hour: '2-digit', minute: '2-digit' });
  svg.append(svgEl('text', { x: left, y: height - 6, class: 'axis' }, document.createTextNode(when(t0))),
    svgEl('text', { x: width - 8, y: height - 6, 'text-anchor': 'end', class: 'axis' }, document.createTextNode(when(t1))),
    svgEl('path', { d: path, class: 'line' }));
  return svg;
}

function chartCard(item, kind) {
  const c = chartState(item, kind);
  const box = el('div', {});
  const redraw = () => box.replaceChildren(...chartBody(c, kind, redraw));
  redraw();
  if (c.open && Date.now() - c.asked > 60000) readChart(c, redraw);   // asked again once a minute, never on every redraw of the page
  return box;
}

function chartBody(c, kind, redraw) {
  const toggle = el('button', { type: 'button', class: 'b' }, c.open ? t('chart_hide') : t('chart_show'));
  toggle.onclick = () => { c.open = !c.open; if (c.open && !c.data) readChart(c, redraw); redraw(); };
  if (!c.open) return [actions(toggle)];
  const ranges = el('select', {});
  for (const [minutes, word] of RANGES) ranges.append(el('option', { value: String(minutes) }, t(word)));
  ranges.value = String(c.minutes);
  ranges.onchange = () => { c.minutes = Number(ranges.value); c.data = null; redraw(); readChart(c, redraw); };
  const offered = c.data && c.data.present && c.data.present.length ? c.data.present : (kind === 'inverter' ? ['pv', 'load', 'soc'] : ['soc', 'voltage', 'current', 'power', 'temperature', 'spread']);
  if (!offered.includes(c.metric)) c.metric = offered[0];
  const metrics = el('select', {});
  for (const name of offered) metrics.append(el('option', { value: name }, t('m_' + name)));
  metrics.value = c.metric;
  metrics.onchange = () => { c.metric = metrics.value; redraw(); };
  const body = !c.data ? el('p', { class: 'muted' }, t('chart_loading'))
    : c.data.state === 'failed' ? el('div', { class: 'note bad' }, t('chart_failed'))
      : plot(c.data, c.metric);
  return [actions(toggle, ranges, metrics), body];
}

// The flow of energy of the installation: the panels, the batteries, the grid and the house around the inverters, an arrow only where the server gives a figure.
function flowCard(flow) {
  if (!flow) return null;
  const width = 360, height = 220;
  const svg = svgEl('svg', { viewBox: '0 0 ' + width + ' ' + height, class: 'flow', role: 'img', 'aria-label': t('flow') });
  const centre = [180, 110];
  const ends = [['pv_w', [180, 24], t('flow_pv')], ['grid_w', [40, 110], t('flow_grid')], ['load_w', [320, 110], t('flow_load')], ['battery_w', [180, 196], t('flow_battery')]];
  svg.append(svgEl('circle', { cx: centre[0], cy: centre[1], r: 22, class: 'hub' }));
  for (const [key, [px, py], name] of ends) {
    const value = flow[key];
    const known = value !== null && value !== undefined;
    // towards the inverters: the panels, the grid while it is taken from (positive) and the batteries while they discharge (their figure is positive while charging)
    const toward = known && (key === 'battery_w' ? value < 0 : key === 'load_w' ? false : value > 0);
    const moving = known && Math.abs(value) >= 1;
    svg.append(svgEl('line', { x1: px, y1: py, x2: centre[0], y2: centre[1], class: moving ? 'wire live' + (toward ? ' in' : ' out') : 'wire' }));
    const text = known ? Math.round(Math.abs(value)) + ' W' + (key === 'battery_w' && flow.soc !== null ? ' · ' + Math.round(flow.soc) + ' %' : '') : '-';
    svg.append(svgEl('text', { x: px, y: py + (py < 60 ? -6 : py > 160 ? 18 : -12), 'text-anchor': 'middle', class: 'flow-name' }, document.createTextNode(name)),
      svgEl('text', { x: px, y: py + (py < 60 ? 10 : py > 160 ? 2 : 6), 'text-anchor': 'middle', class: 'flow-value' }, document.createTextNode(text)));
  }
  return card(t('flow'), svg);
}

function batteriesPage(data) {
  const view = data.view;
  const out = linkNotes(data);
  if (!view.batteries.length) out.push(el('p', { class: 'muted' }, view.empty));
  for (const [n, battery] of view.batteries.entries()) {
    out.push(above(card(battery.title, batteryMark(data.energy, n), ...headOf(battery), rowsOf(battery.rows), battery.facts.length ? fold(battery.title + '/facts', view.details, ...factsOf(battery.facts)) : null,
      chartCard(battery, 'battery'))));
    out.push(above(el('div', { class: 'grid' }, ...battery.modules.map((module) => moduleView(view, battery, module)))));
  }
  return out;
}

function invertersPage(data) {
  const view = data.view;
  const cards = view.inverters.map((inverter, n) => card(inverter.title, activity(data.energy, n), ...headOf(inverter), rowsOf(inverter.rows),
    inverter.facts.length ? fold(inverter.title + '/facts', view.details, ...factsOf(inverter.facts)) : null, chartCard(inverter, 'inverter')));
  return [...linkNotes(data), cards.length ? el('div', { class: 'grid' }, ...cards) : el('p', { class: 'muted' }, view.empty)];
}

// ---- what moves: the rules are the board's (data.energy, core/web_energy.hpp); a period of 0, or the animations off, is the same mark standing still ---------
const TINTS = { bad: 'var(--bad)', warn: 'var(--warn)', ok: 'var(--ok)', accent: 'var(--accent)', soft: 'var(--muted)' };

function moving(node, name, ms, on) {
  if (on && ms) node.style.animation = name + ' ' + ms + 'ms linear infinite';
  return node;
}

// Two dots that go round while an inverter feeds the house, a halo for a fault or a bypass, and a light for each panel input that gives current.
function activity(energy, n) {
  const i = energy.inverters[n];
  if (!i) return null;
  const mark = el('span', { class: i.working ? 'act' : 'act still' }, el('i', {}), el('i', {}));
  mark.style.color = TINTS[i.tint];
  if (i.halo) moving(mark, 'halo', i.halo === 'fault' ? 1000 : 1800, energy.animate);
  else if (i.working) moving(mark, 'turn', 1600, energy.animate);
  const lights = [i.pv1_ms, i.pv2_ms].filter(Boolean).map((ms) => moving(el('span', { class: 'light' }), 'breathe', ms, energy.animate));
  return el('div', { class: 'marks' }, mark, ...lights);
}

// A battery that fills while it charges and empties while it discharges.
function levelBar(percent, dir, ms, animate, wider) {
  const level = el('i', {});
  level.style.width = Math.max(0, percent) + '%';
  if (dir) moving(level, dir === 'forward' ? 'fill' : 'drain', ms, animate);
  return el('span', { class: wider ? 'cellbar wide' : 'cellbar' }, level);
}

function batteryMark(energy, n) {
  const b = energy.batteries[n];
  return b ? el('div', { class: 'marks' }, levelBar(b.soc_percent, b.dir, b.ms, energy.animate)) : null;
}

// The clock view of the screen, to be read from across a room: the time is the one of the screen.
function clockPage(data, board) {
  const e = data.energy;
  const mode = el('div', { class: 'face-mode' }, e.mode);
  mode.style.color = TINTS[e.mode_tint];
  const side = (name, move) => el('div', {}, el('div', { class: 'hint' }, name), moving(el('div', { class: 'face-value' }, move.value), 'breathe', move.ms, e.animate));
  return [...linkNotes(data), el('div', { class: 'face' }, el('div', { class: 'face-time' }, board.local_time || '--:--'), el('div', { class: 'hint' }, e.words.batteries), el('div', { class: 'face-soc' }, e.soc),
    levelBar(e.soc_percent, e.battery.dir, e.battery.ms, e.animate, true), mode, el('div', { class: 'face-sides' }, side(e.words.panels, e.panels), side(e.words.home, e.home)))];
}

// ---- preparing an equipment firmware from the card: one folder at a time, nothing is sent and there is no order that does ---------------------------------
const prepare = { folder: null, step: -1, said: '' };   // folder: null is the starting folder of the screen, "/" the card itself

function firmwarePage(data) {
  const order = async (action, file) => {
    const answer = await api('firmware', { action, file });
    if (answer.status !== 200) prepare.said = answer.data.error || 'failed';
    else prepare.said = action === 'record' ? 'fw_recorded' : '';
    draw();
  };
  const enter = (folder) => { prepare.folder = folder; prepare.step = -1; prepare.said = ''; draw(); };
  const warning = above(el('div', { class: 'note' }, data.nothing_sent));
  state.following = data.reading;
  if (data.note) return [warning, el('p', { class: 'muted' }, data.note), actions(el('button', { type: 'button', class: 'b', onclick: () => draw() }, t('sd_look')))];
  const folders = data.folders.map((one) => el('button', { type: 'button', class: 'b', onclick: () => enter(one.path) }, '[' + one.name + ']'));
  const files = data.files.map((one) => el('button', { type: 'button', class: one.path === data.chosen ? 'b primary' : 'b', onclick: () => { prepare.step = -1; prepare.said = ''; order('choose', one.path); } }, one.name));
  const up = data.up === null ? null : el('button', { type: 'button', class: 'b', onclick: () => enter(data.up) }, '< ' + data.words.up);
  const parts = [el('p', { class: 'mono' }, data.folder), actions(...[up, ...folders, ...files].filter(Boolean)), data.chosen ? el('h3', {}, data.chosen) : el('p', { class: 'muted' }, data.words.pick)];
  if (data.state) parts.push(el('p', { class: 'muted' }, data.state));
  for (const line of data.lines) parts.push(el('p', { class: 'mono' }, line));
  if (data.lines.length) {
    parts.push(actions(el('button', { type: 'button', class: 'b', onclick: () => order('record', data.chosen) }, data.words.record),
      el('button', { type: 'button', class: 'b', onclick: () => { prepare.step = (prepare.step + 1) % data.steps.length; draw(); } }, data.words.simulate)));
    if (prepare.step >= 0) parts.push(el('div', { class: 'note' }, data.words.banner + ' · ' + data.steps[prepare.step]));
  }
  if (prepare.said) parts.push(el('div', { class: prepare.said === 'fw_recorded' ? 'note info' : 'err' }, t(prepare.said)));
  for (const row of data.equipment) parts.push(el('p', {}, row.title), el('div', { class: row.prepared ? 'note info' : 'note' }, row.verdict));
  if (data.empty) parts.push(el('p', { class: 'muted' }, data.empty));
  return [warning, card(t('firmware'), ...parts)];
}

// ---- the battery labels --------------------------------------------------------------------------------------------------------
// Labels of 50 x 50 mm, six on a sheet of 150 x 100 mm, for a 203 dpi thermal printer (labels.js draws them in whole printer dots). Anybody signed in may print: a label only shows
// what this page already reads. What was ticked is kept while the page is drawn again.
// The page has two modes: the labels of the batteries and, on sheets of their own, the stickers of the slots (the second code of the service mode, ARMOR-SLOT).
const labelChoice = { chosen: new Set(), slotChosen: new Set(), copies: 1, start: 1, mode: 'batteries' };

// One entry for each module of each battery, or one for a battery that says no module; each with the label the board made of it (core/web_solar.hpp).
function labelEntries(view) {
  const out = [];
  for (const battery of view.batteries) {
    const place = { node: battery.node, device: battery.device };
    const modules = battery.modules.filter((module) => module.label);
    if (!modules.length && battery.label) out.push(Object.assign({ key: battery.node + '/' + battery.device }, place, battery.label));
    for (const module of modules) out.push(Object.assign({ key: battery.node + '/' + battery.device + '/' + module.label.address }, place, module.label));
  }
  return out;
}

// One entry for each module that says its address on the bus: the slot it sits in (node, battery port of the node, console port and address). A battery that says no module has no slot.
function slotEntries(view) {
  return labelEntries(view).filter((entry) => entry.address).map((entry) => ({ key: entry.node + '/' + entry.device + '/' + entry.address, node: entry.node, device: entry.device,
    port: entry.port, address: entry.address }));
}

function labelSheets(entries, slots) {
  const words = { port: t('port'), address: t('lbl_address'), slot: t('lbl_slot'), group: t('lbl_group') };
  const sheetsOf = slots ? LABELS.slotSheets : LABELS.sheets;
  return sheetsOf(entries, labelChoice.copies, labelChoice.start, words).map((sheet) => {
    const svg = svgEl('svg', { viewBox: '0 0 ' + LABELS.SHEET_W + ' ' + LABELS.SHEET_H, width: '150mm', height: '100mm', role: 'img', 'aria-label': t('labels') },
      svgEl('rect', { width: LABELS.SHEET_W, height: LABELS.SHEET_H, fill: '#fff' }));
    for (const item of sheet.items) svg.append(svgEl(item.tag, item.attributes, item.text ? document.createTextNode(item.text) : null));
    return svg;
  });
}

// The rules of the printed page: exactly one sheet of 150 x 100 mm with no margin, and nothing of the panel on it. They are added only while printing, in a style sheet built by
// the script (the page's policy refuses a <style> element), and taken away afterwards.
const PRINT_RULES = [
  '@page { size: 150mm 100mm; margin: 0; }',
  '#label-print { display: none; }',
  '@media print {',
  '  html, body { height: auto !important; min-width: 0 !important; margin: 0 !important; padding: 0 !important; background: #fff !important; }',
  '  body > :not(#label-print) { display: none !important; }',
  '  #label-print { display: block; }',
  '  #label-print svg { display: block; width: 150mm; height: 100mm; break-after: page; }',
  '  #label-print svg:last-child { break-after: auto; }',
  '}'].join('\n');

function printLabels(svgs, said) {
  let sheet;
  try {
    sheet = new CSSStyleSheet();
    sheet.replaceSync(PRINT_RULES);
  } catch (error) {
    said.className = 'err';
    said.textContent = t('lbl_old_browser');
    return;
  }
  const holder = el('div', { id: 'label-print' }, ...svgs);
  document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
  document.body.append(holder);
  const done = () => {
    window.removeEventListener('afterprint', done);
    holder.remove();
    document.adoptedStyleSheets = document.adoptedStyleSheets.filter((s) => s !== sheet);
  };
  window.addEventListener('afterprint', done);
  window.print();
}

function labelsPage(data) {
  const slots = labelChoice.mode === 'slots';
  const entries = slots ? slotEntries(data.view) : labelEntries(data.view);
  const mode = choice([['batteries', t('lbl_mode_batteries')], ['slots', t('lbl_mode_slots')]], labelChoice.mode);
  mode.addEventListener('change', () => { labelChoice.mode = mode.value; draw(); });
  const modeField = field(t('lbl_mode'), mode);
  if (!entries.length) return [...linkNotes(data), card(t('labels'), modeField, el('p', { class: 'muted' }, t(slots ? 'lbl_slot_none' : 'lbl_none')))];
  const picked = slots ? labelChoice.slotChosen : labelChoice.chosen;
  const usable = slots ? entries.filter((entry) => LABELS.slotFits(entry.node, entry.device, entry.address)) : entries.filter((entry) => entry.serial);
  const chosen = () => usable.filter((entry) => picked.has(entry.key));
  const said = el('div', {});
  const preview = el('div', { class: 'label-preview' });
  const count = el('p', { class: 'muted' });
  const printButton = el('button', { type: 'button', class: 'b primary' }, t('lbl_print'));
  const all = el('input', { type: 'checkbox' });
  const boxes = [];
  const refresh = () => {
    const list = chosen();
    const sheets = labelSheets(list, slots);
    preview.replaceChildren(...sheets);
    count.textContent = t('lbl_count') + ': ' + list.length * labelChoice.copies + ' · ' + t('lbl_sheets') + ': ' + sheets.length;
    printButton.disabled = !list.length;
    all.checked = usable.length > 0 && list.length === usable.length;
  };
  all.disabled = !usable.length;
  all.addEventListener('change', () => {
    for (const entry of usable) if (all.checked) picked.add(entry.key); else picked.delete(entry.key);
    for (const box of boxes) if (!box.disabled) box.checked = all.checked;
    refresh();
  });
  const body = el('tbody', {});
  for (const entry of entries) {
    const box = el('input', { type: 'checkbox', 'aria-label': entry.key });
    const usableEntry = usable.includes(entry);
    box.checked = picked.has(entry.key) && usableEntry;
    box.disabled = !usableEntry;
    box.addEventListener('change', () => {
      if (box.checked) picked.add(entry.key); else picked.delete(entry.key);
      refresh();
    });
    boxes.push(box);
    if (slots) body.append(el('tr', {}, el('td', {}, box), el('td', {}, entry.node), el('td', {}, entry.device), el('td', {}, entry.port ? String(entry.port) : '-'), el('td', {}, String(entry.address)),
      el('td', { class: 'mono' }, usableEntry ? LABELS.slotCode(entry.node, entry.device, entry.address) : '-')));
    else body.append(el('tr', {}, el('td', {}, box), el('td', {}, entry.node + ' / ' + entry.device + (entry.address ? ' · ' + entry.address : '')), el('td', {}, entry.model || '-'),
      entry.serial ? el('td', { class: 'mono' }, entry.serial) : el('td', { class: 'muted' }, t('lbl_no_serial')), el('td', {}, entry.firmware || '-'), el('td', {}, entry.chip || '-')));
  }
  const head = el('thead', {}, slots
    ? el('tr', {}, el('th', {}, ''), el('th', {}, t('lbl_node')), el('th', {}, t('lbl_group')), el('th', {}, t('port')), el('th', {}, t('lbl_address')), el('th', {}, t('lbl_slot_code')))
    : el('tr', {}, el('th', {}, ''), el('th', {}, t('lbl_battery')), el('th', {}, t('model')), el('th', {}, t('lbl_serial')), el('th', {}, t('lbl_firmware')), el('th', {}, t('chip'))));
  const counts = [];
  for (let n = 1; n <= 12; n++) counts.push([String(n), String(n)]);
  const copies = choice(counts, String(labelChoice.copies));
  copies.addEventListener('change', () => { labelChoice.copies = Number(copies.value); refresh(); });
  const start = choice(counts.slice(0, LABELS.PER_SHEET), String(labelChoice.start));
  start.addEventListener('change', () => { labelChoice.start = Number(start.value); refresh(); });
  printButton.addEventListener('click', () => {
    const list = chosen();
    if (!list.length) {
      said.className = 'err';
      said.textContent = t(slots ? 'lbl_slot_pick' : 'lbl_pick');
      return;
    }
    said.textContent = '';
    printLabels(labelSheets(list, slots), said);
  });
  refresh();
  return [...linkNotes(data), wide(
    card(t('labels'), modeField, el('p', { class: 'muted' }, t(slots ? 'lbl_slot_help' : 'lbl_help')), el('label', { class: 'label-pick' }, all, t('lbl_select_all')),
      el('div', { class: 'scroll' }, el('table', {}, head, body)), field(t('lbl_copies'), copies), field(t('lbl_start'), start), el('p', { class: 'muted' }, t('lbl_start_help')),
      actions(printButton), said),
    card(t('lbl_preview'), count, preview))];
}

// ---- the files of the microSD card -----------------------------------------------------------------------------------------------
// Everything goes through the screen: signed in, with changes from the web switched on. A file is only ever downloaded, never opened as a page.
const files = { path: '/' };
const PIECE = 256 * 1024;
const joined = (folder, name) => (folder === '/' ? '' : folder) + '/' + name;
const fileQuery = (path) => 'path=' + encodeURIComponent(path);

function filesPage() {
  const said = el('div', {});
  const where = el('div', { class: 'mono' }, files.path);
  const room = el('p', { class: 'muted' });
  const body = el('tbody', {});
  const tell = (code, bad) => { said.className = bad ? 'err' : 'note info'; said.textContent = t(code); };

  async function read() {
    const answer = await api('sd/list?' + fileQuery(files.path));
    body.replaceChildren();
    where.textContent = files.path;
    if (answer.status !== 200) {
      room.textContent = '';
      if (answer.status === 404 && files.path !== '/') { files.path = '/'; return read(); }
      return tell(answer.data.error || 'failed', true);
    }
    room.textContent = t('sd_free') + ': ' + size(answer.data.free) + ' / ' + size(answer.data.total) + (answer.data.more ? ' · ' + t('sd_more') : '');
    const entries = answer.data.entries.sort((a, b) => (a.folder === b.folder ? a.name.localeCompare(b.name) : a.folder ? -1 : 1));
    const names = new Set(entries.map((entry) => entry.name));
    for (const entry of entries) body.append(row(entry, names));
    return undefined;
  }

  async function order(path, data) {
    const answer = await api('sd/' + path, data);
    if (answer.status !== 200) tell(answer.data.error || 'failed', true);
    else tell('sd_done', false);
    await read();
  }

  function row(entry, names) {
    const path = joined(files.path, entry.name);
    const button = (label, action, kind) => el('button', { type: 'button', class: 'b ' + (kind || ''), onclick: action }, t(label));
    const name = entry.folder
      ? el('button', { type: 'button', class: 'b', onclick: () => { files.path = path; read(); } }, '▸ ' + entry.name)
      : el('a', { href: '/api/v1/sd/file?' + fileQuery(path), download: entry.name }, entry.name);
    return el('tr', {}, el('td', {}, name), el('td', {}, entry.folder ? '' : size(entry.size)), el('td', {}, actions(
      button('sd_rename', () => {
        const to = window.prompt(t('sd_new_path'), path);
        if (to !== null && to !== path) order('rename', { path, to });
      }),
      // an image of this screen with its signature next to it can be installed from the card, with the same checks as an update from GitHub
      !entry.folder && /\.bin$/i.test(entry.name) && names.has(entry.name + '.sig2')
        ? button('sd_install', () => { if (window.confirm(t('sd_confirm_install') + '\n' + path)) install(path); }) : null,
      button('sd_delete', () => {
        if (window.confirm(t(entry.folder ? 'sd_confirm_delete_folder' : 'sd_confirm_delete') + '\n' + path)) order('delete', { path, confirm: entry.folder ? 'DELETE_ALL' : 'DELETE' });
      }, 'danger'))));
  }

  async function install(path) {
    const answer = await api('sd/install', { path, confirm: 'INSTALL' });
    if (answer.status !== 200) tell(answer.data.error || 'failed', true);
    else tell('sd_install_started', false);
  }

  async function exported(secret) {
    const answer = await api('sd/export', secret || {});
    if (answer.status !== 200) return tell(answer.data.error || 'failed', true);
    said.className = 'note info';
    said.textContent = t(secret ? 'sd_exported_secret' : 'sd_exported') + ' ' + answer.data.folder;
    return read();
  }

  // the export that carries the passwords, encrypted: a passphrase typed twice and the current password; the boxes are emptied as soon as they are read
  const phrase = passwordBox({ autocomplete: 'off' });
  const again = passwordBox({ autocomplete: 'off' });
  const own = passwordBox({ autocomplete: 'current-password', maxlength: '64' });
  async function exportedSecret() {
    const body = { passphrase: phrase.input.value, current: own.input.value };
    const same = phrase.input.value === again.input.value;
    for (const box of [phrase, again, own]) box.input.value = '';
    if (!same) return tell('export_mismatch', true);
    if (body.passphrase.length < 10) return tell('short_passphrase', true);
    return exported(body);
  }
  const secretForm = el('form', { onsubmit: (event) => { event.preventDefault(); exportedSecret().catch(() => tell('no_answer', true)); } },
    el('p', { class: 'muted' }, t('export_secret_help')), field(t('export_passphrase'), phrase.view), field(t('export_again'), again.view), field(t('current_password'), own.view),
    actions(el('button', { type: 'submit', class: 'b' }, t('export_secret'))));

  async function send(file) {
    const path = joined(files.path, file.name);
    state.uploading = true;
    try {
      let at = 0;
      do {
        const piece = file.slice(at, at + PIECE);
        const last = at + piece.size >= file.size ? 1 : 0;
        const answer = await fetch('/api/v1/sd/upload?' + fileQuery(path) + '&at=' + at + '&last=' + last,
          { method: 'POST', credentials: 'same-origin', headers: { 'X-Requested-With': 'armor', 'Content-Type': 'application/octet-stream' }, body: piece });
        if (answer.status !== 200) {
          const data = await answer.json().catch(() => ({}));
          tell(data.error || 'failed', true);
          return;
        }
        at += piece.size;
        said.className = 'note info';
        said.textContent = file.name + ' ' + (file.size ? Math.round((at * 100) / file.size) : 100) + ' %';
      } while (at < file.size);
      tell('sd_done', false);
    } catch (error) {
      tell('no_answer', true);
    } finally {
      state.uploading = false;
      await read();
    }
  }

  const input = el('input', { type: 'file', onchange: (event) => { const file = event.target.files[0]; event.target.value = ''; if (file) send(file); } });
  const up = el('button', { type: 'button', class: 'b', onclick: () => { files.path = files.path.slice(0, files.path.lastIndexOf('/')) || '/'; read(); } }, t('sd_up'));
  const folder = el('button', { type: 'button', class: 'b', onclick: () => {
    const name = window.prompt(t('sd_folder_name'), '');
    if (name) order('mkdir', { path: joined(files.path, name) });
  } }, t('sd_new_folder'));
  // with no card the screen looks for it once when the list is asked for; the list is asked again a few seconds later to see what it found
  const look = el('button', { type: 'button', class: 'b', onclick: () => { read().catch(() => tell('no_answer', true)); setTimeout(() => read().catch(() => tell('no_answer', true)), 4000); } }, t('sd_look'));
  const exportButton = el('button', { type: 'button', class: 'b', onclick: () => { exported().catch(() => tell('no_answer', true)); } }, t('sd_export'));
  read().catch(() => tell('no_answer', true));
  return [card(t('files'), el('p', { class: 'muted' }, t('sd_help')), where, room, actions(up, folder, el('label', { class: 'b' }, t('sd_upload'), input), look, exportButton), secretForm, said,
    el('div', { class: 'scroll' }, el('table', {}, body)))];
}

function summaryPage(data, board) {
  const view = data.view;
  const alarms = view.alarms.length
    ? view.alarms.map((a) => el('div', { class: a.level === 'bad' ? 'note bad' : 'note' }, a.text + ' · ' + a.where + (a.detail ? ' · ' + a.detail : '')))
    : [el('p', { class: 'muted' }, view.quiet)];
  const brief = (item, page, rows, mark) => card(item.title, mark, ...headOf(item), rowsOf(rows),
    actions(el('button', { type: 'button', class: 'b', onclick: () => go(page) }, t(page))));
  const cards = [card(t('totals'), rowsOf(view.totals)), flowCard(view.flow), card(t('alarms_list'), ...alarms),
    ...view.batteries.map((b, n) => brief(b, 'batteries', b.rows.slice(0, 6), batteryMark(data.energy, n))), ...view.inverters.map((i, n) => card(i.title, activity(data.energy, n), ...headOf(i), ...(i.bypass ? [el('div', { class: 'note' }, i.bypass)] : []), rowsOf(i.brief),
      actions(el('button', { type: 'button', class: 'b', onclick: () => go('inverters') }, t('inverters')))))];
  return [...linkNotes(data), above(el('div', { class: 'grid' }, ...cards)), el('div', { class: 'grid' }, ...boardCards(board))];
}

// ---- changing settings ---------------------------------------------------------------------------------------------------------
// A password box with its eye: every password of the settings goes through here.
function passwordBox(attributes) {
  const input = el('input', Object.assign({ type: 'password', maxlength: '128' }, attributes));
  return { input, view: eyeRow(input) };
}

function field(label, control) {
  return el('label', { class: 'field' }, el('span', {}, label), control);
}

function choice(options, value) {
  const select = el('select', {});
  for (const [code, name] of options) select.append(el('option', { value: code }, name));
  select.value = value;
  return select;
}

function duration(seconds) {
  if (seconds >= 3600 && seconds % 3600 === 0) return seconds / 3600 + ' h';
  if (seconds >= 60 && seconds % 60 === 0) return seconds / 60 + ' min';
  return seconds + ' s';
}

// The values offered for the settings that are a number: the one the screen holds is always among them, so that a drop-down never changes it by itself.
const NUMBERS = {
  brightness: { list: [10, 20, 30, 40, 50, 60, 70, 80, 90, 100], say: (n) => n + ' %' },
  screenoff: { list: [0, 30, 60, 120, 300, 600, 900, 1800, 3600], say: (n) => (n === 0 ? t('never') : duration(n)) },
  watchdog: { list: [10, 15, 20, 30, 45, 60, 90, 120], say: duration },
  rescue: { list: [120, 180, 300, 600, 900, 1800, 3600], say: duration },
};

function numberChoice(kind, before) {
  const { list: offered, say } = NUMBERS[kind];
  const all = [...offered];
  const held = Number(before);
  if (before !== '' && Number.isFinite(held) && !all.includes(held)) all.push(held);
  all.sort((a, b) => a - b);
  return choice(all.map((n) => [String(n), say(n)]), before);
}

// What the board answers to a change, said under the button that made it.
function outcome(where, answer) {
  if (answer.status === 200) {
    where.className = 'note info';
    where.textContent = t(answer.data.restart ? 'saved_restart' : 'saved');
  } else {
    where.className = 'err';
    where.textContent = t(answer.data.error || 'failed') + (answer.data.key ? ': ' + answer.data.key : '') + (answer.data.wait_s ? ' (' + answer.data.wait_s + ' s)' : '');
  }
}

async function send(where, path, body) {
  try {
    outcome(where, await api(path, body));
  } catch (error) {
    where.className = 'err';
    where.textContent = t('no_answer');
  }
}

// One card of settings: [key, word, kind]. Only what was changed is sent, and the board takes it as a whole or not at all.
function settingsForm(title, data, fields) {
  const controls = [];
  const rows = fields.map(([key, word, kind]) => {
    const before = data.values[key] || '';
    let control;
    let view;
    if (kind === 'switch') control = choice([['on', t('on')], ['off', t('off')]], before);
    else if (kind === 'language') control = choice(LANGUAGES.map((code) => [code, LANGUAGE_NAMES[code]]), before);
    else if (kind === 'prefer') control = choice([['auto', t('wifi_prefer_auto')], ['main', t('wifi_prefer_main')], ['backup', t('wifi_prefer_backup')]], before);
    else if (kind === 'zone') control = choice(data.zones.map((z) => [z.id, z.label]), before);
    else if (NUMBERS[kind]) control = numberChoice(kind, before);
    else if (kind === 'secret') {
      const box = passwordBox({ autocomplete: 'new-password', placeholder: data.secrets[key] ? t('secret_kept') : t('not_set') });
      control = box.input;
      view = box.view;
    } else {
      control = el('input', key.endsWith('.port') ? { maxlength: '5', inputmode: 'numeric' } : { maxlength: '200' });
      control.value = before;
    }
    control.disabled = !data.edit;
    controls.push([key, control, kind === 'secret' ? '' : before]);
    return field(t(word), view || control);
  });
  const said = el('div', {});
  const button = el('button', { class: 'b primary', type: 'submit' }, t('save'));
  button.disabled = !data.edit;
  return card(title, el('form', {
    onsubmit: (event) => {
      event.preventDefault();
      const values = {};
      for (const [key, control, before] of controls) if (control.value !== before) values[key] = control.value;
      send(said, 'config', { values });
    },
  }, ...rows, actions(button), said));
}

// A note above the cards, with the room under it that the shared sheet gives between cards.
function above(node) {
  node.style.marginBottom = '.9rem';
  return node;
}
const editNote = (data) => above(data.edit ? el('div', { class: 'note info' }, t('secret_help')) : el('div', { class: 'note' }, t('edit_off')));

const addressFields = (side) => [[side + '.dhcp', 'dhcp', 'switch'], [side + '.ip', 'fixed_ip'], [side + '.mask', 'mask'], [side + '.gw', 'gateway'], [side + '.dns', 'dns']];

function networkPage(data, addresses) {
  return [editNote(data), el('div', { class: 'grid' },
    card(t('address'), list([['Ethernet', addresses.ethernet.address], ['Wi-Fi', addresses.wifi.address],
      ...(addresses.wifi_using ? [[t('backup_wifi'), t(addresses.wifi_using === 'backup' ? 'wifi_on_backup' : 'wifi_on_main')]] : [])])),
    settingsForm('Wi-Fi', data, [['wifi', 'enabled', 'switch'], ['wifi.ssid', 'network_name'], ['wifi.password', 'password', 'secret']]),
    settingsForm(t('backup_wifi'), data, [['wifi2.ssid', 'network_name'], ['wifi2.password', 'password', 'secret'], ['wifi.prefer', 'wifi_prefer', 'prefer']]),
    settingsForm('Ethernet', data, addressFields('eth')),
    settingsForm('Wi-Fi IP', data, addressFields('wifi')),
    settingsForm(t('rescue_network'), data, [['rescue', 'enabled', 'switch'], ['rescue.seconds', 'seconds', 'rescue']]),
    settingsForm(t('web_access'), data, [['web', 'enabled', 'switch'], ['web.http', 'web_http', 'switch'], ['web.sources', 'allowed']]))];
}

// The connectors and pins of the ports of the checker (the adapter board is on the JP1 header of the screen); the same as core/tester_choice.hpp.
const CHECKER_PORTS = [['RS485', 'J4: GPIO26 / GPIO27'], ['RS232 (MAX3232)', 'JP1: TX GPIO2, RX GPIO3'], ['TTL UART', 'JP1: TX GPIO4, RX GPIO5'], ['CAN (TJA1057)', 'JP1: TX GPIO32, RX GPIO33, 120 ohm']];

function configPage(data) {
  return [editNote(data), el('div', { class: 'grid' },
    settingsForm(t('server'), data, [['server.host', 'address'], ['server.port', 'port'], ['server.tls', 'tls', 'switch'], ['server.fingerprint', 'fingerprint'], ['server.user', 'user'],
      ['server.password', 'password', 'secret'], ['link', 'read_server', 'switch']]),
    settingsForm(t('public_server'), data, [['server.public', 'enabled', 'switch'], ['server.public.host', 'address'], ['server.public.port', 'port'], ['server.public.fingerprint', 'fingerprint'],
      ['server.public.password', 'password', 'secret']]),
    settingsForm(t('screen'), data, [['language', 'language', 'language'], ['screen.brightness', 'brightness', 'brightness'], ['screen.animations', 'animations', 'switch'], ['screen.off', 'screen_off', 'screenoff'], ['time.zone', 'time_zone', 'zone'],
      ['time.ntp', 'time_server'], ['update.check', 'update_check', 'switch'], ['watchdog', 'watchdog_guard', 'switch'], ['watchdog.seconds', 'seconds', 'watchdog']]),
    settingsForm(t('own_battery'), data, [['battery', 'enabled', 'switch'], ['battery.capacity', 'battery_capacity'], ['battery.low', 'battery_low'], ['battery.calibration', 'battery_calibration'], ['battery.curve', 'battery_curve']]),
    settingsForm(t('sound_title'), data, [['sound', 'enabled', 'switch'], ['sound.voice', 'voice_switch', 'switch'], ['sound.volume', 'sound_volume']]),
    settingsForm(t('checker_title'), data, [['can.ack', 'can_ack', 'switch']]),
    card(t('checker_ports'), el('p', { class: 'muted' }, t('can_ack_help')), list(CHECKER_PORTS)))];
}

// A copy of the settings (no password is in it) and its way back; the password of the web access; a restart.
function systemPage(data) {
  const said = el('div', {});
  const current = passwordBox({ autocomplete: 'current-password', maxlength: '64' });
  const next = passwordBox({ autocomplete: 'new-password', maxlength: '64' });
  const passwordSaid = el('div', {});
  const copy = el('a', { download: 'solar-hmi-settings.json', href: URL.createObjectURL(new Blob([JSON.stringify({ values: data.values }, null, 2)], { type: 'application/json' })) }, t('backup'));
  const file = el('input', { type: 'file', accept: 'application/json' });
  file.addEventListener('change', async () => {
    let body;
    try {
      body = JSON.parse(await file.files[0].text());
    } catch (error) {
      body = {};
    }
    send(said, 'config', { values: body.values });
  });
  const restart = el('button', { type: 'button', class: 'b', onclick: () => { if (window.confirm(t('restart_confirm'))) send(said, 'restart', { restart: true }); } }, t('restart'));
  file.disabled = !data.edit;
  restart.disabled = !data.edit;
  const change = el('button', { class: 'b primary', type: 'submit' }, t('save'));
  change.disabled = !data.edit;
  return [editNote(data), el('div', { class: 'grid' },
    card(t('web_password'), el('form', {
      onsubmit: (event) => { event.preventDefault(); send(passwordSaid, 'password', { current: current.input.value, password: next.input.value }); },
    }, field(t('current_password'), current.view), field(t('new_password'), next.view), actions(change), passwordSaid)),
    card(t('backup_title'), el('p', {}, copy), field(t('restore'), file), actions(restart), said),
    importCard(data))];
}

// Settings exported to the microSD card taken back: an export of the card or a settings file of this computer, its passphrase when it holds passwords, what it would change,
// and only then the apply, with the current password and a last question. The board reads the file again and takes it as a whole, or not at all if anything changed meanwhile.
function importCard(data) {
  const said = el('div', {});
  const changes = el('div', {});
  const folder = choice([['', t('import_pick')]], '');
  const file = el('input', { type: 'file', accept: 'application/json,.json' });
  const passphrase = passwordBox({ autocomplete: 'off', maxlength: '128' });
  const current = passwordBox({ autocomplete: 'current-password', maxlength: '64' });
  const pick = { text: '', token: '' };   // the file of this computer, and the token of the last preview
  const tell = (text, bad) => { said.className = bad ? 'err' : 'note info'; said.textContent = text; };
  // why not, in the words of an import when it has them (needs_passphrase, wrong_passphrase, unchanged...), else as every other answer of the board
  const reason = (answer) => {
    const code = answer.data.error || 'failed';
    return (TEXT['import_' + code] ? t('import_' + code) : t(code)) + (answer.data.key ? ': ' + answer.data.key : '') + (answer.data.wait_s ? ' (' + answer.data.wait_s + ' s)' : '');
  };
  const asked = () => (folder.value ? { folder: folder.value } : { text: pick.text });
  const forget = () => { pick.token = ''; changes.replaceChildren(); apply.disabled = true; };

  // the card is read once each time this button is pressed, never by itself
  async function listed() {
    forget();
    const answer = await api('sd/imports');
    if (answer.status !== 200) return tell(reason(answer), true);
    folder.replaceChildren(el('option', { value: '' }, t('import_pick')), ...answer.data.folders.map((name) => el('option', { value: name }, name)));
    return tell(answer.data.folders.length ? t('import_listed') + ' ' + answer.data.folders.length : t('import_none'), !answer.data.folders.length);
  }

  async function looked() {
    forget();
    if (!folder.value && !pick.text) return tell(t('import_pick'), true);
    const answer = await api('config/import/preview', Object.assign(asked(), { passphrase: passphrase.input.value }));
    // what the file leaves out keeps the value of now: settings this screen does not know (an older or newer version), values it refuses, settings the file does not have
    const notes = [['unknown', 'import_unknown'], ['refused', 'import_refused_values'], ['missing', 'import_missing']]
      .filter(([name]) => (answer.data[name] || []).length).map(([name, word]) => el('p', { class: 'muted' }, t(word) + ' ' + answer.data[name].join(', ')));
    if (answer.status !== 200) {
      changes.replaceChildren(...notes);
      return tell(reason(answer), answer.data.error !== 'unchanged');
    }
    const rows = answer.data.changes.map((line) => el('tr', {}, el('td', { class: 'mono' }, line.key), el('td', {}, line.before === '' ? '-' : line.before), el('td', {}, line.after === '' ? '-' : line.after)));
    for (const name of answer.data.secrets) rows.push(el('tr', {}, el('td', { class: 'mono' }, name), el('td', {}, '-'), el('td', {}, t('import_secret_replaced'))));
    changes.replaceChildren(el('div', { class: 'scroll' }, el('table', {}, el('thead', {}, el('tr', {}, el('th', {}, t('import_setting')), el('th', {}, t('import_before')), el('th', {}, t('import_after')))),
      el('tbody', {}, ...rows))),
      answer.data.orders_off ? el('div', { class: 'note' }, t('import_orders_off')) : null, ...notes,
      el('p', { class: 'muted' }, t(answer.data.restart ? 'import_restart' : 'import_at_once')));
    pick.token = answer.data.token;
    apply.disabled = !data.edit;
    return tell(t('import_review'), false);
  }

  async function applied() {
    if (!pick.token || !window.confirm(t('import_confirm'))) return undefined;
    const answer = await api('config/import', Object.assign(asked(), { passphrase: passphrase.input.value, token: pick.token, current: current.input.value, confirm: 'IMPORT' }));
    if (answer.status !== 200) return tell(reason(answer), true);
    forget();
    passphrase.input.value = '';
    current.input.value = '';
    return tell(t(answer.data.restart ? 'import_restarting' : 'import_applied'), false);
  }

  file.addEventListener('change', async () => {
    const chosen = file.files[0];
    pick.text = chosen ? await chosen.text().catch(() => '') : '';
    if (pick.text) folder.value = '';
    forget();
  });
  folder.addEventListener('change', () => { if (folder.value) { file.value = ''; pick.text = ''; } forget(); });
  const list = el('button', { type: 'button', class: 'b', onclick: () => { listed().catch(() => tell(t('no_answer'), true)); } }, t('import_list'));
  const look = el('button', { type: 'button', class: 'b', onclick: () => { looked().catch(() => tell(t('no_answer'), true)); } }, t('import_preview'));
  const apply = el('button', { type: 'button', class: 'b primary', onclick: () => { applied().catch(() => tell(t('no_answer'), true)); } }, t('import_apply'));
  apply.disabled = true;
  for (const control of [list, look, folder, file]) control.disabled = !data.edit;
  return card(t('import_title'), el('p', { class: 'muted' }, t('import_help')), actions(list), field(t('import_folder'), folder), field(t('import_file'), file),
    field(t('import_passphrase'), passphrase.view), actions(look), changes, field(t('current_password'), current.view), actions(apply), said);
}

function diagnosticsPage(data) {
  const m = data.memory;
  return [wide(card(t('diagnostics'), list([[t('version'), data.version], [t('uptime'), data.uptime_s + ' s'], [t('reset_reason'), data.reset], [t('state'), data.link],
    [t('internal_free'), m.internal_free], [t('internal_min'), m.internal_min], [t('internal_largest'), m.internal_largest], ['PSRAM', m.psram_free], [t('memory'), data.memory_line]])))];
}

// The bar of an install: the percentage only when the board knows the size, otherwise the kilobytes and a piece that moves.
function progressView(data) {
  const p = data.progress;
  state.following = p.active || ['installing', 'restarting'].includes(data.update_state);
  if (!state.following) return null;
  const fill = el('i', {});
  let said = p.stalled ? t('stalled') : data.update_state === 'restarting' ? t('restarting') : p.phase === 'verify' ? t('verifying') : t('downloading');
  if (p.phase === 'download' && p.percent >= 0) {
    fill.style.width = p.percent + '%';
    said += ' ' + p.percent + ' %';
  } else if (!p.stalled) {
    fill.style.width = '20%';
    fill.animate([{ marginLeft: '0%' }, { marginLeft: '80%' }], { duration: 1000, iterations: Infinity });
    if (p.phase === 'download' && p.kb) said += ' ' + p.kb + ' KB';
  }
  return el('div', {}, el('p', {}, said), el('div', { class: 'progress' }, fill));
}

// How long ago GitHub was last asked and, if that failed, why (the code the console prints too): "12 min ago: low_memory".
function lookText(data) {
  const s = data.look_age_s;
  if (s === undefined || s < 0) return t('none');
  const age = s < 60 ? s + ' s' : s < 3600 ? Math.floor(s / 60) + ' min' : s < 86400 ? Math.floor(s / 3600) + ' h' : Math.floor(s / 86400) + ' d';
  const reason = data.look_reason && /404/.test(data.look_reason) ? t('look_404') : data.look_reason;   // a suspended account or a missing repository answers 404: said plainly
  return age + (reason ? ' · ' + reason : '');
}

// "failed:bad_signature" and the like, in words.
function updateStateText(value) {
  if (!value) return t('none');
  if (value.startsWith('failed:')) return t('failed') + ': ' + t(value.slice(7));
  return value === 'installing' || value === 'restarting' ? t(value) : value;
}

// Sends an image and its signature; the bar follows what has left the browser. The screen answers once it has checked the whole image.
function uploadImage(image, signature, bar, said) {
  const request = new XMLHttpRequest();
  request.open('POST', '/api/v1/update/image');
  request.setRequestHeader('X-Requested-With', 'armor');
  request.setRequestHeader('X-Armor-Signature', signature);
  request.upload.onprogress = (event) => {
    if (!event.lengthComputable) return;
    const percent = Math.round((event.loaded * 100) / event.total);
    bar.style.width = percent + '%';
    said.textContent = percent < 100 ? t('uploading') + ' ' + percent + ' %' : t('verifying');
  };
  const refused = (code) => {
    state.uploading = false;
    said.className = 'err';
    said.textContent = t(code);
  };
  request.onload = () => {
    let data = {};
    try { data = JSON.parse(request.responseText); } catch (error) { /* no body */ }
    if (request.status !== 200) { refused(data.error || 'failed'); return; }
    said.className = 'note info';
    said.textContent = t('restarting');
    state.uploading = false;
    state.following = true;
    state.timer = window.setTimeout(draw, 8000);
  };
  request.onerror = () => refused('no_answer');
  state.uploading = true;
  window.clearTimeout(state.timer);
  said.className = 'muted';
  said.textContent = t('uploading');
  request.send(image);
}

function uploadCard(data, edit) {
  const image = el('input', { type: 'file', accept: '.bin' });
  const signature = el('input', { type: 'file', accept: '.sig2' });
  const bar = el('i', {});
  const said = el('p', { class: 'muted' });
  const button = el('button', { type: 'button', class: 'b primary', onclick: async () => {
    if (!image.files[0] || !signature.files[0]) {
      said.className = 'err';
      said.textContent = t('choose_both');
      return;
    }
    const text = (await signature.files[0].text()).trim();
    if (!/^[0-9a-fA-F]{128}$/.test(text)) {
      said.className = 'err';
      said.textContent = t('bad_signature');
      return;
    }
    if (window.confirm(t('restart_confirm'))) uploadImage(image.files[0], text, bar, said);
  } }, t('upload'));
  image.disabled = !edit;
  signature.disabled = !edit;
  button.disabled = !edit;
  return card(t('upload_title'), list([[t('version'), data.version], [t('variant'), data.board]]), el('p', { class: 'muted' }, t('upload_help')),
    field(t('image_file') + ' (armor_solar_hmi-' + data.board + '.bin)', image), field(t('signature_file') + ' (.sig2)', signature),
    el('div', { class: 'progress' }, bar), said, actions(button));
}

// The two application slots. The other one is only started after the screen has proved what it holds; both orders are asked again before they are sent.
function slotsCard(slots, edit) {
  const said = el('div', {});
  const order = (word, key, path, confirm) => {
    const button = el('button', { type: 'button', class: 'b danger', onclick: async () => {
      if (!window.confirm(t(key))) return;
      await send(said, path, { confirm });
      state.following = true;
      window.setTimeout(draw, 1500);
    } }, t(word));
    button.disabled = !edit;
    return button;
  };
  const states = { valid: 'slot_valid', pending: 'slot_pending', new: 'slot_pending', invalid: 'slot_failed', aborted: 'slot_failed' };
  const say = (s) => [s.version ? 'v' + s.version : t('slot_empty'), s.running ? t('slot_running') : s.next_boot ? t('slot_next') : '', states[s.state] ? t(states[s.state]) : ''].filter(Boolean).join(' · ');
  return card(t('slots_title'), list(slots.map((s) => [s.name, say(s)])), el('p', { class: 'muted' }, t('slots_help')),
    actions(order('slot_switch', 'slot_switch_confirm', 'slots/switch', 'SWITCH'), order('slot_copy', 'slot_copy_confirm', 'slots/copy', 'COPY')), said);
}

function resetCard(edit) {
  const said = el('div', {});
  const word = el('input', { maxlength: '5', placeholder: 'RESET', autocapitalize: 'characters' });
  const current = passwordBox({ autocomplete: 'current-password', maxlength: '64' });
  const button = el('button', { type: 'button', class: 'b danger', onclick: () => {
    if (window.confirm(t('reset_confirm'))) send(said, 'factory-reset', { confirm: word.value, current: current.input.value });
  } }, t('reset_title'));
  word.disabled = !edit;
  current.input.disabled = !edit;
  button.disabled = !edit;
  return card(t('reset_title'), el('p', { class: 'muted' }, t('reset_help')), field(t('reset_word'), word), field(t('current_password'), current.view), actions(button), said);
}

function dumpCard(dump) {
  const said = el('div', {});
  const parts = [el('p', { class: 'muted' }, t('dump_help')), el('p', {}, dump.size ? t('dump_found') + ' ' + size(dump.size) : t('dump_none'))];
  if (dump.size && !dump.allowed) parts.push(el('div', { class: 'note' }, t('https_only')));
  if (dump.size && dump.allowed) {
    parts.push(actions(el('a', { class: 'b', href: '/api/v1/coredump', download: 'coredump.bin' }, t('dump_download')),
      el('button', { type: 'button', class: 'b danger', onclick: async () => {
        if (!window.confirm(t('dump_confirm'))) return;
        await send(said, 'coredump/erase', { erase: true });
        draw();
      } }, t('dump_erase'))));
  }
  return card(t('dump_title'), ...parts, said);
}

function logCard() {
  const box = el('pre', { class: 'log' }, state.log.text);
  const more = async () => {
    const answer = await api('log?from=' + state.log.next);
    if (answer.status !== 200) return;
    state.log = { next: answer.data.next, text: (state.log.text + answer.data.text).slice(-24000) };
    box.textContent = state.log.text;
    box.scrollTop = box.scrollHeight;
  };
  if (!state.log.next) more();
  return card(t('log_title'), box, actions(el('button', { type: 'button', class: 'b', onclick: more }, t('refresh'))));
}

// The newer firmware of the ARMOR server and the images kept on the microSD card. Both are installed only by a person and after the screen has checked the signature.
function serverFirmwareCard(data, edit) {
  const said = el('div', {});
  const state_of = data.server_state || '';
  const order = async (body) => {
    await send(said, 'update/server', body);
    state.following = true;
    window.setTimeout(draw, 1500);
  };
  const look = el('button', { type: 'button', class: 'b', onclick: () => order({ look: true }) }, t('server_look'));
  look.disabled = !edit || state_of === 'looking';
  let line = '';
  if (state_of === 'looking') line = t('server_looking');
  else if (state_of === 'none') line = t('server_none');
  else if (state_of === 'found') line = t('server_found') + ' ' + data.server_version;
  else if (state_of.startsWith('failed:')) line = t('failed') + ': ' + t(state_of.slice(7));
  const buttons = [look];
  if (state_of === 'found') {
    const install = el('button', { type: 'button', class: 'b danger', onclick: () => { if (window.confirm(t('restart_confirm'))) order({ install: true, confirm: 'INSTALL' }); } }, t('install'));
    install.disabled = !edit;
    buttons.push(install);
  }
  return card(t('server_title'), el('p', {}, line), actions(...buttons), said, el('p', { class: 'muted' }, t('server_help')));
}

function cardImagesCard(edit) {
  const said = el('div', {});
  const found = el('div', {});
  const look = el('button', { type: 'button', class: 'b', onclick: async () => {
    const answer = await api('update/card');
    if (answer.status !== 200) { outcome(said, answer); return; }
    said.textContent = answer.data.images.length ? '' : t('card_images_none');
    found.textContent = '';
    for (const path of answer.data.images) {
      found.append(actions(el('button', { type: 'button', class: 'b danger', onclick: async () => {
        if (!window.confirm(t('sd_confirm_install') + '\n' + path)) return;
        await send(said, 'sd/install', { path, confirm: 'INSTALL' });
        state.following = true;
        window.setTimeout(draw, 1500);
      } }, t('install') + ' ' + path)));
    }
  } }, t('card_look'));
  look.disabled = !edit;
  return card(t('card_images_title'), el('p', { class: 'muted' }, t('card_images_help')), actions(look), found, said);
}

function updatePage(data, config, board, dump) {
  const said = el('div', {});
  const checkSaid = el('div', {});
  const busy = data.progress.active || ['installing', 'restarting'].includes(data.update_state);
  const check = el('button', { type: 'button', class: 'b', onclick: async () => {
    const answer = await api('update/check', { check: true });
    if (answer.status !== 200) { outcome(checkSaid, answer); return; }
    draw();
  } }, data.checking ? t('checking') : t('check_now'));
  check.disabled = !config.edit || data.checking || busy;
  // why the button is grey, said under it instead of leaving the person to guess
  const why = !config.edit ? 'check_why_edit' : busy ? 'check_why_busy' : data.checking ? 'check_why_checking' : '';
  if (why) checkSaid.appendChild(el('p', { class: 'muted' }, t(why)));
  let found = null;
  if (!data.checking && data.look_age_s >= 0 && !data.look_reason && !data.update_available) found = el('p', { class: 'muted' }, t('up_to_date'));
  const install = data.update_available ? el('button', { type: 'button', class: 'b danger', onclick: async () => {
    if (!window.confirm(t('restart_confirm'))) return;
    await send(said, 'update', { install: true });
    state.following = true;
    window.setTimeout(draw, 1000);
  } }, t('install')) : null;
  if (install) install.disabled = !config.edit || busy;
  const progress = progressView(data);
  state.following = state.following || data.checking || data.server_state === 'looking' || data.server_state === 'installing' || !['idle', 'failed'].includes(board.radio.update);
  return [...(config.edit ? [] : [editNote(config)]), wide(
    uploadCard(data, config.edit && !busy),
    card(t('github_title'), list([[t('version'), data.version], [t('newer'), data.update_available || t('none')], [t('last_look'), lookText(data)], [t('state'), updateStateText(data.update_state)]]),
      found, actions(check, install), checkSaid, progress, said, el('div', { class: 'note info' }, t('install_signed'))),
    serverFirmwareCard(data, config.edit && !busy), cardImagesCard(config.edit && !busy),
    slotsCard(board.slots, config.edit && !busy), radioUpdateCard(board.radio, config.edit && !busy), resetCard(config.edit && !busy), dumpCard(dump), logCard())];
}

// The last report of the checker of batteries and inverters, as text and as a JSON file to keep. Read only: a check is started at the screen.
function reportCard(title, report, file) {
  if (!report || !report.text) return card(title, el('p', { class: 'muted' }, t('no_report')));
  const parts = [el('pre', { class: 'log' }, report.text)];
  if (report.report) {
    const link = el('a', { download: file, href: URL.createObjectURL(new Blob([JSON.stringify(report.report, null, 2)], { type: 'application/json' })) }, t('download_json'));
    parts.push(el('p', {}, link));
  }
  return card(title, ...parts);
}

function checkerPage(data, thresholds) {
  const text = el('textarea', { rows: '16', maxlength: '5800' });
  text.value = thresholds.text;
  const said = el('div', {});
  return [wide(reportCard(t('checker_battery'), data.battery, 'battery-report.json'), reportCard(t('checker_inverter'), data.inverter, 'inverter-report.json'),
    card(t('thresholds'), text, actions(el('button', { type: 'button', class: 'b primary', onclick: () => send(said, 'thresholds', { text: text.value }) }, t('save'))), said))];
}

function aboutPage(data) {
  return [wide(card('A.R.M.O.R. Solar HMI', emblem(160), el('p', { class: 'eyebrow' }, 'AUTONOMOUS RADAR & MULTIMODAL OBSERVATION RANGE'), el('p', { class: 'muted' }, 'JuanenRac (Electro Hobby 3D) · GPL-3.0-or-later'),
    list(data.facts.map((f) => [t(f.name), f.value])), el('p', { class: 'muted mono' }, 'github.com/JuanenRac/ARMOR-NODE-SOLAR-HMI')),
    // the radio chip as the screen last read it (core/radio_about.hpp): a value that is a word is translated, one not known is a dash
    (data.radio || []).length ? card(t('about_radio'), list(data.radio.map((f) => [t(f.name), f.word ? t(f.value) : f.value]))) : null)];
}

const HELP_TOPICS = ['summary', 'clock', 'batteries', 'inverters', 'files', 'checker', 'firmware', 'labels', 'network', 'config', 'system', 'update', 'diagnostics'];   // one for every page but help and about (tests/check_panel.py)

function helpPage() {
  const topic = state.topic;
  return [el('div', { class: 'help' },
    el('div', { class: 'help-nav' }, ...HELP_TOPICS.map((name) => el('button', { type: 'button', class: name === topic ? 'active' : '', onclick: () => { state.topic = name; draw(); } }, t(name)))),
    card(t(topic), ...t('help_' + topic).split('\n\n').map((paragraph) => el('p', {}, paragraph))))];
}

// What each page asks the board for, and how it is drawn from the answers.
const SOURCES = { clock: [['solar', 'board'], clockPage], firmware: [['firmware'], firmwarePage], help: [[], helpPage], summary: [['solar', 'board'], summaryPage], batteries: [['solar'], batteriesPage], inverters: [['solar'], invertersPage], files: [[], filesPage], network: [['config', 'network'], networkPage], config: [['config'], configPage], update: [['about', 'config', 'board', 'coredump/info'], updatePage],
  checker: [['checker', 'thresholds'], checkerPage], labels: [['solar'], labelsPage], system: [['config'], systemPage], diagnostics: [['status'], diagnosticsPage], about: [['about'], aboutPage] };

// ---- the frame -----------------------------------------------------------------------------------------------------------------

// The emblem of the family, as on the screen and on the banners: built node by node, with no text turned into a page.
function emblem(size) {
  const make = (tag, attributes) => {
    const node = document.createElementNS('http://www.w3.org/2000/svg', tag);
    for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);
    return node;
  };
  const green = '#00FF88';
  const svg = make('svg', { viewBox: '-96 -96 192 192', width: String(size), height: String(size), role: 'img', 'aria-label': 'A.R.M.O.R.' });
  svg.append(make('circle', { r: '92', fill: 'none', stroke: green, 'stroke-opacity': '.4', 'stroke-width': '3', 'stroke-dasharray': '14,9' }),
    make('circle', { r: '82', fill: 'none', stroke: '#00E5FF', 'stroke-opacity': '.45', 'stroke-width': '2', 'stroke-dasharray': '6,8' }),
    make('circle', { r: '70', fill: '#141A22', stroke: green, 'stroke-width': '3' }),
    make('polygon', { points: '0,-58 50,-29 50,29 0,58 -50,29 -50,-29', fill: 'none', stroke: '#00E5FF', 'stroke-opacity': '.6', 'stroke-width': '2', 'stroke-dasharray': '12,6' }),
    make('path', { d: 'M0,-48 L38,-30 V10 L33,24 L22,36 L0,48 L-22,36 L-33,24 L-38,10 V-30 Z', fill: '#07090C', stroke: green, 'stroke-width': '4', 'stroke-linejoin': 'round' }),
    make('path', { d: 'M0,0 L0,-30 A30,30 0 0 1 23.6,-18.5 Z', fill: green, 'fill-opacity': '.4' }),
    make('path', { d: 'M-50,0 H-26 M26,0 H50 M0,-50 V-26 M0,26 V50', stroke: green, 'stroke-width': '3' }),
    make('circle', { r: '8', fill: '#FFB020' }),
    make('path', { d: 'M12,0 H17 M8.5,8.5 L12,12 M0,12 V17 M-8.5,8.5 L-12,12 M-12,0 H-17 M-8.5,-8.5 L-12,-12 M0,-12 V-17 M8.5,-8.5 L12,-12', stroke: '#FFB020', 'stroke-width': '3.5', 'stroke-linecap': 'round' }));
  return svg;
}

function brand() {
  return el('div', { class: 'brand' }, emblem(40), el('div', {}, el('strong', {}, 'A.R.M.O.R.'), el('small', {}, 'SOLAR HMI')));
}

function languageSelect() {
  const select = el('select', { 'aria-label': t('language'), onchange: (event) => {
    state.language = event.target.value;
    try { window.localStorage.setItem('armor_lang', state.language); } catch (error) { /* a browser that keeps nothing */ }
    draw();
  } });
  for (const code of LANGUAGES) select.append(el('option', { value: code }, LANGUAGE_NAMES[code]));
  select.value = state.language;
  return select;
}

// An eye beside a password input: shows what was typed and hides it again; its label says what the next press does.
function eyeRow(input) {
  const toggle = el('button', { type: 'button', class: 'eye-toggle', 'aria-label': t('show_password'), title: t('show_password'), 'aria-pressed': 'false' }, '\u{1F441}');
  toggle.addEventListener('click', () => {
    const shown = input.type === 'password';
    const label = shown ? t('hide_password') : t('show_password');
    input.type = shown ? 'text' : 'password';
    toggle.textContent = shown ? '\u{1F648}' : '\u{1F441}';
    toggle.setAttribute('aria-label', label);
    toggle.setAttribute('title', label);
    toggle.setAttribute('aria-pressed', shown ? 'true' : 'false');
  });
  return el('div', { class: 'password-row' }, input, toggle);
}

function loginView(message) {
  const user = el('input', { name: 'username', autocomplete: 'username', autocapitalize: 'none', spellcheck: 'false', maxlength: '32', required: 'required' });
  const password = el('input', { type: 'password', autocomplete: 'current-password', maxlength: '64' });
  const error = el('div', { class: 'err' }, message || '');
  const form = el('form', {
    class: 'login', onsubmit: async (event) => {
      event.preventDefault();
      const answer = await api('login', { user: user.value, password: password.value });
      if (answer.status === 200) return start();
      error.textContent = t(answer.data.error || 'failed') + (answer.data.wait_s ? ' (' + answer.data.wait_s + ' s)' : '');
      return undefined;
    },
  }, brand(), el('h1', {}, t('sign_in')),
  state.session && state.session.setup ? el('div', { class: 'note' }, t('no_account')) : null,
  el('label', { class: 'field' }, el('span', {}, t('user')), user), el('label', { class: 'field' }, el('span', {}, t('password')), eyeRow(password)), error,
  el('button', { class: 'b primary', type: 'submit' }, t('sign_in')), languageSelect());
  return el('div', { class: 'center' }, form);
}

// The small marks at the top: the reading of the server (as the summary last said) and the version that runs.
function pills() {
  const link = state.link === 'online' ? el('span', { class: 'pill ok' }, t('link_online')) : state.link ? el('span', { class: 'pill warn' }, t(state.link === 'stale' ? 'old_data' : 'waiting')) : null;
  return el('div', { class: 'pills' }, link, el('span', { class: 'pill' }, 'v' + state.session.version));
}

function go(page) {
  state.page = page;
  state.following = false;
  window.location.hash = '#/' + page;
  draw();
}

function shell(content) {
  const nav = el('nav', { class: 'nav' });
  let group = '';
  for (const page of PAGES) {
    if (GROUP_OF[page] !== group) {
      group = GROUP_OF[page];
      nav.append(el('div', { class: 'nav-title' }, t(group)));
    }
    nav.append(el('button', { type: 'button', class: page === state.page ? 'active' : '', onclick: () => go(page) }, el('span', { class: 'ico' }, ICONS[page]), t(page)));
  }
  const out = el('button', { type: 'button', class: 'b', onclick: async () => { await api('logout', {}); start(); } }, t('sign_out'));
  return el('div', { class: 'shell' }, el('aside', { class: 'side' }, brand(), nav,
    el('div', { class: 'side-foot' }, el('div', {}, el('span', { class: 'dot ok' }), state.session.user), languageSelect(), out)),
    el('main', {}, el('header', { class: 'top' }, el('div', {}, el('p', { class: 'eyebrow' }, t(GROUP_OF[state.page])), el('h1', {}, t(state.page))), pills()), ...content));
}

async function draw() {
  const root = document.getElementById('app');
  window.clearTimeout(state.timer);
  if (state.uploading) return;   // the page that sends an image is left as it is until the screen answers
  document.documentElement.lang = state.language;
  if (!state.session || !state.session.authenticated) {
    root.replaceChildren(loginView());
    return;
  }
  const page = state.page;
  const [paths, build] = SOURCES[page];
  let content;
  try {
    const answers = [];
    for (const path of paths) {   // one after the other: the board serves two connections
      const folder = path === 'firmware' && prepare.folder !== null ? '&folder=' + encodeURIComponent(prepare.folder) : '';
      answers.push(await api(['solar', 'firmware'].includes(path) ? path + '?lang=' + state.language + folder : path));
    }
    if (answers.some((a) => a.status === 401)) { start(); return; }
    const refused = answers.find((a) => a.status !== 200);
    if (!refused && paths[0] === 'solar') state.link = answers[0].data.link;
    content = refused ? [el('div', { class: 'note bad' }, t(refused.data.error || 'failed'))] : build(...answers.map((a) => a.data));
  } catch (error) {
    content = [el('div', { class: 'note bad' }, t('no_answer'))];
  }
  if (page !== state.page) return;   // another page was chosen while this one was asked for
  root.replaceChildren(shell(content));
  // the summary follows the installation; the other pages are read when they are opened
  if (page === 'summary' || page === 'clock' || page === 'batteries' || page === 'inverters') state.timer = window.setTimeout(draw, 5000);
  else if (page === 'update' && state.following) state.timer = window.setTimeout(draw, 1000);   // also while the screen restarts
  else if (page === 'firmware' && state.following) state.timer = window.setTimeout(draw, 2000);   // while the card is being read
}

async function start() {
  window.clearTimeout(state.timer);
  try {
    const answer = await api('session');
    if (answer.status !== 200) throw new Error(answer.data.error || 'failed');
    const first = state.session === null;
    state.session = answer.data;
    demoBadge(answer.data.demo === true);
    let kept = '';
    try { kept = window.localStorage.getItem('armor_lang') || ''; } catch (error) { /* a browser that keeps nothing */ }
    if (first) state.language = LANGUAGES.includes(kept) ? kept : LANGUAGES.includes(answer.data.language) ? answer.data.language : state.language;
  } catch (error) {
    document.getElementById('app').replaceChildren(el('div', { class: 'center' }, el('div', { class: 'login' }, brand(), el('div', { class: 'note bad' }, t('no_answer')))));
    return;
  }
  draw();
}

window.addEventListener('hashchange', () => {
  const page = pageOfAddress();
  if (page === state.page) return;
  state.page = page;
  state.following = false;
  draw();
});

start();
