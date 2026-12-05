// ARMOR-NODE-SOLAR-HMI - the pages of the web access: the same menu as the field nodes (Summary, Network, Configuration, Update, Checker, System, Diagnostics, About). Changes are sent only
// while the screen allows them (the board checks it, not this page); everything is written with textContent, so that no name sent by an equipment can become part of the page. The words are in text.js.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
'use strict';

const PAGES = ['summary', 'flow', 'clock', 'batteries', 'inverters', 'charts', 'firmware', 'files', 'checker', 'network', 'config', 'system', 'update', 'diagnostics', 'help', 'about'];
const ICONS = { summary: '◎', flow: '⇆', clock: '◷', charts: '⌇', firmware: '▣', batteries: '▮', inverters: '⚡', files: '▤', checker: '☀', network: '⇄', config: '⚙', system: '☺', update: '⟳', diagnostics: '♥', help: '?', about: 'ⓘ' };
// The groups of the menu, as in the field nodes.
const GROUP_OF = { summary: 'grp_screen', flow: 'grp_solar', clock: 'grp_screen', charts: 'grp_solar', firmware: 'grp_solar', batteries: 'grp_solar', inverters: 'grp_solar', files: 'grp_screen', checker: 'grp_solar', network: 'network', config: 'config', system: 'system', update: 'system', diagnostics: 'system', help: 'system', about: 'system' };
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

// The radio chip: its firmware beside the library of this image, and a clear warning when they differ.
function radioCard(radio) {
  if (radio.state === 'none') return card(t('radio_chip'), el('p', { class: 'muted' }, t('radio_none')));
  const bad = radio.state === 'major' || radio.state === 'minor';
  return card(t('radio_chip'), bad ? el('div', { class: radio.state === 'major' ? 'note bad' : 'note' }, t('radio_' + radio.state)) : null,
    list([[t('radio_host'), radio.host], [t('radio_coprocessor'), radio.coprocessor], [t('state'), bad ? t('radio_differs') : t('radio_' + radio.state)]]));
}

function boardCards(b) {
  const m = b.memory;
  const parts = (free, least, largest) => [[t('mem_free'), size(free)], [t('mem_least'), size(least)], [t('mem_largest'), size(largest)]];
  const cards = [
    card(t('board_title'), list([[t('chip'), b.chip], [t('cores'), b.cores], [t('cpu_clock'), b.cpu_mhz + ' MHz'], [t('version'), b.version], ['ESP-IDF', b.idf], [t('variant'), b.variant],
      [t('uptime'), uptime(b.uptime_s)], [t('last_reset'), t('reset_' + b.reset.replaceAll(' ', '_'))], [t('temperature'), b.temperature_c === null ? t('not_read') : b.temperature_c.toFixed(1) + ' °C']])),
    radioCard(b.radio),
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

function batteriesPage(data) {
  const view = data.view;
  const out = linkNotes(data);
  if (!view.batteries.length) out.push(el('p', { class: 'muted' }, view.empty));
  for (const [n, battery] of view.batteries.entries()) {
    out.push(above(card(battery.title, batteryMark(data.energy, n), ...headOf(battery), rowsOf(battery.rows), battery.facts.length ? fold(battery.title + '/facts', view.details, ...factsOf(battery.facts)) : null)));
    out.push(above(el('div', { class: 'grid' }, ...battery.modules.map((module) => moduleView(view, battery, module)))));
  }
  return out;
}

function invertersPage(data) {
  const view = data.view;
  const cards = view.inverters.map((inverter, n) => card(inverter.title, activity(data.energy, n), ...headOf(inverter), rowsOf(inverter.rows),
    inverter.facts.length ? fold(inverter.title + '/facts', view.details, ...factsOf(inverter.facts)) : null));
  return [...linkNotes(data), cards.length ? el('div', { class: 'grid' }, ...cards) : el('p', { class: 'muted' }, view.empty)];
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
    for (const entry of entries) body.append(row(entry));
    return undefined;
  }

  async function order(path, data) {
    const answer = await api('sd/' + path, data);
    if (answer.status !== 200) tell(answer.data.error || 'failed', true);
    else tell('sd_done', false);
    await read();
  }

  function row(entry) {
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
      button('sd_delete', () => { if (window.confirm(t('sd_confirm_delete') + '\n' + path)) order('delete', { path, confirm: 'DELETE' }); }, 'danger'))));
  }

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
  read().catch(() => tell('no_answer', true));
  return [card(t('files'), el('p', { class: 'muted' }, t('sd_help')), where, room, actions(up, folder, el('label', { class: 'b' }, t('sd_upload'), input)), said,
    el('div', { class: 'scroll' }, el('table', {}, body)))];
}

function summaryPage(data, board) {
  const view = data.view;
  const alarms = view.alarms.length
    ? view.alarms.map((a) => el('div', { class: a.level === 'bad' ? 'note bad' : 'note' }, a.text + ' · ' + a.where + (a.detail ? ' · ' + a.detail : '')))
    : [el('p', { class: 'muted' }, view.quiet)];
  const brief = (item, page, rows, mark) => card(item.title, mark, ...headOf(item), rowsOf(rows),
    actions(el('button', { type: 'button', class: 'b', onclick: () => go(page) }, t(page))));
  const cards = [card(t('totals'), rowsOf(view.totals)), card(t('alarms_list'), ...alarms),
    ...view.batteries.map((b, n) => brief(b, 'batteries', b.rows.slice(0, 6), batteryMark(data.energy, n))), ...view.inverters.map((i, n) => card(i.title, activity(data.energy, n), ...headOf(i), ...(i.bypass ? [el('div', { class: 'note' }, i.bypass)] : []), rowsOf(i.brief),
      actions(el('button', { type: 'button', class: 'b', onclick: () => go('inverters') }, t('inverters')))))];
  return [...linkNotes(data), above(el('div', { class: 'grid' }, ...cards)), el('div', { class: 'grid' }, ...boardCards(board))];
}

// ---- what moves: the rules are the board's (data.energy); a period of 0, or animations off, is the same mark standing still ---------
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

function svg(tag, attributes, ...children) {
  const node = document.createElementNS('http://www.w3.org/2000/svg', tag);
  for (const [name, value] of Object.entries(attributes || {})) node.setAttribute(name, value);
  for (const child of children) if (child !== null && child !== undefined) node.append(child);
  return node;
}

const svgText = (x, y, content, size, colour, anchor) => svg('text', { x, y, 'font-size': size, fill: colour || 'var(--text)', 'text-anchor': anchor || 'middle' }, String(content));

// The energy flow of the screen: panels, inverter, batteries, house and grid. In bypass the grid is joined straight to the house.
function flowPage(data) {
  const e = data.energy;
  const w = e.words;
  const box = (x, y, name, value, colour, extra) => svg('g', {}, svg('rect', { x, y, width: 270, height: extra ? 120 : 96, rx: 12, class: 'node' }), svgText(x + 135, y + 34, name, 18, 'var(--muted)'),
    svgText(x + 135, y + 70, value, 24, colour), extra ? svgText(x + 135, y + 102, extra, 16, 'var(--muted)') : null);
  const line = (path, move, colour) => {
    const base = svg('path', { d: path, class: 'wire' });
    if (!move || !move.dir) return svg('g', {}, base);
    const dots = svg('path', { d: path, class: 'dots' });
    dots.style.stroke = colour;
    moving(dots, move.dir === 'forward' ? 'run' : 'back', move.ms, e.animate);
    return svg('g', {}, base, dots);
  };
  const hub = box(377, 110, w.inverters, e.mode, TINTS[e.mode_tint], e.supply || ' ');
  if (e.bypass) hub.firstChild.style.stroke = 'var(--warn)';
  const picture = svg('svg', { viewBox: '0 0 1024 470', class: 'flow', role: 'img', 'aria-label': t('flow') },
    line('M284 72H330V150H375', e.panels, '#FFB020'),
    e.bypass ? line('M284 298H877V224', e.home, 'var(--warn)') : line('M284 298H330V200H375', null),
    line('M649 174H740', e.home, '#00E5FF'), line('M512 232V320', e.battery, e.battery.dir === 'backward' ? '#FFB020' : '#5DF0C4'),
    e.bypass ? svgText(630, 285, e.bypass_word, 22, 'var(--warn)') : null,
    box(12, 24, w.panels, e.panels.value, '#FFB020'), box(12, 250, w.grid, e.grid, e.grid_present ? 'var(--text)' : 'var(--muted)'), hub,
    box(742, 126, w.home, e.home.value), box(377, 322, w.batteries + '  ' + e.soc, e.battery.value, e.soc_low ? 'var(--warn)' : 'var(--ok)', e.battery_word));
  return [...linkNotes(data), card(t('flow'), el('div', { class: 'scroll' }, picture))];
}

// The clock view of the screen, to be read from across a room: the time is the one of the screen.
function clockPage(data, board) {
  const e = data.energy;
  const mode = el('div', { class: 'face-mode' }, e.mode);
  mode.style.color = TINTS[e.mode_tint];
  const side = (name, move) => el('div', {}, el('div', { class: 'hint' }, name), moving(el('div', { class: 'face-value' }, move.value), 'breathe', move.ms, e.animate));
  return [...linkNotes(data), el('div', { class: 'face' }, el('div', { class: 'face-time' }, board.local_time), el('div', { class: 'hint' }, e.words.batteries), el('div', { class: 'face-soc' }, e.soc),
    levelBar(e.soc_percent, e.battery.dir, e.battery.ms, e.animate, true), mode, el('div', { class: 'face-sides' }, side(e.words.panels, e.panels), side(e.words.home, e.home)))];
}

// ---- the charts: the board works out the plot (as for its own screen), the browser draws it ---------------------------------------
const chart = { kind: 0, i: 0, chart: 0, range: 0, zoom: 0, pan: 0 };
const chartQuery = () => Object.entries(chart).map(([name, value]) => name + '=' + value).join('&');

function plotView(data) {
  const p = data.plot;
  const low = Number(p.low);
  const high = Number(p.high);
  const step = Number(p.step);
  const last = p.series[0].points.length - 1;
  const across = (bin) => 60 + (bin * 940) / Math.max(1, last);
  const up = (value) => 270 - ((value - low) * 250) / (high - low || 1);
  const picture = svg('svg', { viewBox: '0 0 1010 300', class: 'plot' });
  for (let n = 0; n <= 20 && low + n * step <= high + step / 2; n += 1) {
    const value = low + n * step;
    picture.append(svg('path', { d: 'M60 ' + up(value) + 'H1000', class: 'grid-line' }), svgText(52, up(value) + 5, Number(value.toFixed(3)), 14, 'var(--muted)', 'end'));
  }
  for (const level of p.lines) {
    const mark = svg('path', { d: 'M60 ' + up(Number(level.value)) + 'H1000', class: 'level' });
    mark.style.stroke = level.bad ? 'var(--bad)' : 'var(--warn)';
    picture.append(mark);
  }
  for (const series of p.series) {
    let path = '';
    let open = false;
    series.points.forEach((value, bin) => {
      if (value === '') { open = false; return; }
      path += (open ? 'L' : 'M') + across(bin).toFixed(1) + ' ' + up(Number(value)).toFixed(1) + (open ? '' : 'h0.1');
      open = true;
    });
    picture.append(svg('path', { d: path, fill: 'none', stroke: series.colour, 'stroke-width': '2.5', 'stroke-linecap': 'round' }));
  }
  picture.append(svgText(60, 292, '-' + p.minutes + ' min', 14, 'var(--muted)', 'start'), svgText(1000, 292, data.pan ? ' ' : data.now, 14, 'var(--muted)', 'end'));
  const read = el('p', { class: 'muted' }, ' ');
  picture.addEventListener('pointermove', (event) => {
    const frame = picture.getBoundingClientRect();
    const share = (((event.clientX - frame.left) / frame.width) * 1010 - 60) / 940;
    const bin = Math.round(Math.min(1, Math.max(0, share)) * last);
    read.textContent = p.series.map((s) => s.name + ': ' + (s.points[bin] === '' ? '--' : s.points[bin] + ' ' + p.unit)).join(' · ');
  });
  const legend = p.series.map((s) => {
    const dot = el('span', { class: 'light' });
    dot.style.background = s.colour;
    return el('p', {}, dot, ' ' + s.name + '   ' + data.last + ' ' + s.last + '   ' + data.min + ' ' + s.min + '   ' + data.max + ' ' + s.max + ' ' + p.unit);
  });
  return [el('div', { class: 'scroll' }, picture), read, ...legend];
}

function chartsPage(data) {
  const button = (content, here, change, off) => {
    const node = el('button', { type: 'button', class: here ? 'b primary' : 'b', onclick: () => { Object.assign(chart, change); draw(); } }, content);
    node.disabled = off === true;
    return node;
  };
  const subject = choice(data.subjects.map((s) => [s.kind + ':' + s.i, s.name]), chart.kind + ':' + chart.i);
  subject.addEventListener('change', () => {
    const [kind, i] = subject.value.split(':').map(Number);
    Object.assign(chart, { kind, i, chart: 0, zoom: 0, pan: 0 });
    draw();
  });
  state.following = data.loading;
  return [card(t('charts'), subject, actions(...data.ranges.map((name, range) => button(name, range === chart.range, { range, zoom: 0, pan: 0 }))),
    actions(...data.charts.map((name, n) => button(name, n === data.chart, { chart: n }))),
    data.note ? el('p', { class: 'muted' }, data.note) : null, ...(data.plot.series ? plotView(data) : []),
    actions(button('+', false, { zoom: data.zoom + 1 }, data.zoom >= data.max_zoom), button('−', false, { zoom: data.zoom - 1, pan: Math.floor(data.pan / 2) }, data.zoom <= 0),
      button('◀', false, { pan: data.pan + 1 }, data.pan >= data.max_pan), button('▶', false, { pan: data.pan - 1 }, data.pan <= 0)))];
}

// ---- preparing a firmware update from the card: nothing is sent, there is no order that does -----------------------------------------
const prepare = { step: -1, said: '' };

function firmwarePage(data) {
  const order = async (action, file) => {
    const answer = await api('firmware', { action, file });
    if (answer.status !== 200) prepare.said = answer.data.error || 'failed';
    else prepare.said = action === 'record' ? 'fw_recorded' : '';
    draw();
  };
  const warning = above(el('div', { class: 'note' }, data.nothing_sent));
  state.following = data.reading;
  if (data.note) return [warning, el('p', { class: 'muted' }, data.note)];
  const files = data.files.map((name) => el('button', { type: 'button', class: name === data.chosen ? 'b primary' : 'b', onclick: () => { prepare.step = -1; order('choose', name); } }, name));
  const parts = [actions(...files), data.chosen ? el('h3', {}, data.chosen) : el('p', { class: 'muted' }, data.words.pick)];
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
    else if (kind === 'zone') control = choice(data.zones.map((z) => [z.id, z.label]), before);
    else if (NUMBERS[kind]) control = numberChoice(kind, before);
    else if (kind === 'secret') {
      const box = passwordBox({ autocomplete: 'new-password', placeholder: data.secrets[key] ? t('secret_kept') : t('not_set') });
      control = box.input;
      view = box.view;
    } else {
      control = el('input', key === 'server.port' ? { maxlength: '5', inputmode: 'numeric' } : { maxlength: '200' });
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
    card(t('address'), list([['Ethernet', addresses.ethernet.address], ['Wi-Fi', addresses.wifi.address]])),
    settingsForm('Wi-Fi', data, [['wifi', 'enabled', 'switch'], ['wifi.ssid', 'network_name'], ['wifi.password', 'password', 'secret']]),
    settingsForm('Ethernet', data, addressFields('eth')),
    settingsForm('Wi-Fi IP', data, addressFields('wifi')),
    settingsForm(t('rescue_network'), data, [['rescue', 'enabled', 'switch'], ['rescue.seconds', 'seconds', 'rescue']]),
    settingsForm(t('web_access'), data, [['web', 'enabled', 'switch'], ['web.http', 'web_http', 'switch'], ['web.sources', 'allowed']]))];
}

function configPage(data) {
  return [editNote(data), el('div', { class: 'grid' },
    settingsForm(t('server'), data, [['server.host', 'address'], ['server.port', 'port'], ['server.tls', 'tls', 'switch'], ['server.fingerprint', 'fingerprint'], ['server.user', 'user'],
      ['server.password', 'password', 'secret'], ['link', 'read_server', 'switch']]),
    settingsForm(t('screen'), data, [['language', 'language', 'language'], ['screen.brightness', 'brightness', 'brightness'], ['screen.animations', 'animations', 'switch'], ['screen.off', 'screen_off', 'screenoff'], ['time.zone', 'time_zone', 'zone'],
      ['time.ntp', 'time_server'], ['update.check', 'update_check', 'switch'], ['watchdog', 'watchdog_guard', 'switch'], ['watchdog.seconds', 'seconds', 'watchdog']]))];
}

// The settings files of the microSD card: save one, see what one would change, apply it. A passphrase goes only over HTTPS.
function sdSettingsCard(editable) {
  const secure = window.location.protocol === 'https:';
  const said = el('div', {});
  const phrase = passwordBox({ autocomplete: 'off' });
  const files = el('select', {});
  const review = el('div', {});
  phrase.input.disabled = !secure;
  const tell = (code, bad) => { said.className = bad ? 'err' : 'note info'; said.textContent = t(code); };
  const read = async () => {
    const answer = await api('sd/settings');
    files.textContent = '';
    for (const name of (answer.data && answer.data.files) || []) files.append(el('option', { value: name }, name));
    if (answer.data && answer.data.ready === false) tell('no_card', true);
  };
  const ask = async (action) => {
    review.textContent = '';
    try {
      const answer = await api('sd/settings', { action, file: files.value, passphrase: phrase.input.value });
      if (answer.status !== 200) {
        tell(answer.data.error === 'card' ? 'no_card' : answer.data.error || 'failed', true);
        return;
      }
      if (action === 'check') {
        said.textContent = '';
        const apply = el('button', { type: 'button', class: 'b danger', onclick: () => ask('apply') }, t('sd_apply'));
        review.append(el('p', {}, t('sd_changes') + ': ' + (answer.data.changed.join(', ') || t('none'))),
          el('p', {}, t('sd_passwords') + ': ' + (answer.data.secrets.join(', ') || t('none'))), actions(apply));
      } else {
        tell(action === 'save' ? 'sd_done' : 'saved_restart', false);
        phrase.input.value = '';
        await read();
      }
    } catch (error) {
      tell('no_answer', true);
    }
  };
  const save = el('button', { type: 'button', class: 'b', onclick: () => ask('save') }, t('sd_save'));
  const check = el('button', { type: 'button', class: 'b', onclick: () => ask('check') }, t('sd_load'));
  save.disabled = !editable;
  check.disabled = !editable;
  read().catch(() => tell('no_answer', true));
  return card(t('sd_settings'), el('p', { class: 'muted' }, t('sd_settings_help')), ...(secure ? [] : [el('div', { class: 'note' }, t('https_only'))]),
    field(t('passphrase'), phrase.view), actions(save), field(t('files'), files), actions(check), review, said);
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
    card(t('backup_title'), el('p', {}, copy), field(t('restore'), file), actions(restart), said), sdSettingsCard(data.edit))];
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
  return age + (data.look_reason ? ' · ' + data.look_reason : '');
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
  state.following = state.following || data.checking;
  return [...(config.edit ? [] : [editNote(config)]), wide(
    uploadCard(data, config.edit && !busy),
    card(t('github_title'), list([[t('version'), data.version], [t('newer'), data.update_available || t('none')], [t('last_look'), lookText(data)], [t('state'), updateStateText(data.update_state)]]),
      found, actions(check, install), checkSaid, progress, said, el('div', { class: 'note info' }, t('install_signed'))),
    slotsCard(board.slots, config.edit && !busy), resetCard(config.edit && !busy), dumpCard(dump), logCard())];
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
    list(data.facts.map((f) => [t(f.name), f.value])), el('p', { class: 'muted mono' }, 'github.com/JuanenRac/ARMOR-NODE-SOLAR-HMI')))];
}

const HELP_TOPICS = ['summary', 'checker', 'network', 'config', 'system', 'update', 'diagnostics'];

function helpPage() {
  const topic = state.topic;
  return [el('div', { class: 'help' },
    el('div', { class: 'help-nav' }, ...HELP_TOPICS.map((name) => el('button', { type: 'button', class: name === topic ? 'active' : '', onclick: () => { state.topic = name; draw(); } }, t(name)))),
    card(t(topic), ...t('help_' + topic).split('\n\n').map((paragraph) => el('p', {}, paragraph))))];
}

// What each page asks the board for, and how it is drawn from the answers.
const SOURCES = { flow: [['solar'], flowPage], clock: [['solar', 'board'], clockPage], charts: [['history'], chartsPage], firmware: [['firmware'], firmwarePage], help: [[], helpPage], summary: [['solar', 'board'], summaryPage], batteries: [['solar'], batteriesPage], inverters: [['solar'], invertersPage], files: [[], filesPage], network: [['config', 'network'], networkPage], config: [['config'], configPage], update: [['about', 'config', 'board', 'coredump/info'], updatePage],
  checker: [['checker', 'thresholds'], checkerPage], system: [['config'], systemPage], diagnostics: [['status'], diagnosticsPage], about: [['about'], aboutPage] };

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
    for (const path of paths) {
      const extra = path === 'history' ? '&' + chartQuery() : '';
      answers.push(await api(['solar', 'history', 'firmware'].includes(path) ? path + '?lang=' + state.language + extra : path));
    }   // one after the other: the board serves two connections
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
  if (page === 'update' && state.following) state.timer = window.setTimeout(draw, 1000);   // also while the screen restarts
  else if ((page === 'charts' || page === 'firmware') && state.following) state.timer = window.setTimeout(draw, 2000);   // while something is being read
  else if (['summary', 'flow', 'clock', 'batteries', 'inverters'].includes(page)) state.timer = window.setTimeout(draw, 5000);
  else if (page === 'charts') state.timer = window.setTimeout(draw, 30000);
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
