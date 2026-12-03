// ARMOR-NODE-SOLAR-HMI - the pages of the web access: the same menu as the field nodes (Summary, Network, Configuration, Update, About). It only reads; everything is written with
// textContent, so that no name sent by an equipment can become part of the page. The words are in text.js.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
'use strict';

const PAGES = ['summary', 'network', 'config', 'update', 'checker', 'about'];
const ICONS = { summary: '☀', network: '⇄', config: '⚙', update: '⇧', checker: '✓', about: 'ⓘ' };
const state = { language: 'en', session: null, page: 'summary', timer: 0, following: false };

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

async function api(path, body) {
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

const yes = (on) => (on ? t('on') : t('off'));
const held = (set) => (set ? t('set') : t('not_set'));

// ---- the pages -----------------------------------------------------------------------------------------------------------------

function summaryPage(data) {
  const totals = data.totals;
  const cards = [card(t('totals'), list([
    [t('solar_power'), figure(totals.pv_w, 'W')], [t('consumption'), figure(totals.load_w, 'W')], [t('battery_power'), figure(totals.battery_w, 'W')],
    [t('charge'), figure(totals.soc_percent, '%')], [t('stored'), figure(totals.energy_kwh, 'kWh', 2)]]))];
  for (const b of data.batteries) {
    cards.push(card(b.node + ' · ' + b.device, b.alarm || b.protecting ? el('div', { class: 'note bad' }, t('alarm')) : null, b.stale ? el('div', { class: 'note' }, t('old_data')) : null,
      list([[t('model'), b.model], [t('charge'), figure(b.soc_percent, '%')], [t('voltage'), figure(b.voltage_v, 'V', 2)], [t('current'), figure(b.current_a, 'A', 1)],
        [t('power'), figure(b.power_w, 'W')], [t('modules'), b.modules]])));
  }
  for (const i of data.inverters) {
    cards.push(card(i.node + ' · ' + i.device, i.stale ? el('div', { class: 'note' }, t('old_data')) : null,
      list([[t('mode'), i.mode], [t('grid'), figure(i.grid_v, 'V', 1)], [t('output'), figure(i.out_w, 'W')], [t('load'), figure(i.load_percent, '%')],
        [t('solar_power'), figure(i.pv_w, 'W')], [t('warnings'), i.warnings]])));
  }
  const notes = data.link === 'online' ? [] : [el('div', { class: 'note' }, t(data.link === 'stale' ? 'old_data' : 'waiting'))];
  return [...notes, el('div', { class: 'grid' }, ...cards)];
}

function interfaceCard(title, side) {
  return card(title, list([[t('address'), side.address], [t('dhcp'), yes(side.dhcp)], [t('fixed_ip'), side.ip], [t('mask'), side.mask], [t('gateway'), side.gateway], [t('dns'), side.dns]]));
}

function networkPage(data) {
  return [el('div', { class: 'grid' }, interfaceCard('Ethernet', data.ethernet), interfaceCard('Wi-Fi', data.wifi),
    card('Wi-Fi', list([[t('enabled'), yes(data.wifi_on)], [t('network_name'), data.ssid], [t('password'), held(data.wifi_password_set)]])))];
}

function configPage(data) {
  return [el('div', { class: 'note info' }, t('change_on_screen')), el('div', { class: 'grid' },
    card(t('server'), list([[t('address'), data.host], [t('port'), data.port], ['TLS', yes(data.tls)], [t('fingerprint'), data.fingerprint], [t('user'), data.user],
      [t('password'), held(data.password_set)], [t('read_server'), yes(data.link_on)], [t('state'), data.link]])),
    card(t('screen'), list([[t('language'), data.language], [t('time_zone'), data.time_zone], [t('time_server'), data.ntp], [t('screen_off'), data.screen_off_s + ' s'],
      [t('update_check'), yes(data.update_check)], [t('watchdog_guard'), yes(data.watchdog_guard) + ' (' + data.watchdog_s + ' s)'], [t('rescue_network'), yes(data.rescue_on) + ' (' + data.rescue_s + ' s)'], [t('web_http'), yes(data.web_http)], [t('allowed'), data.web_sources || t('private_only')]])))];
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

function updatePage(data) {
  const version = data.facts.find((f) => f.name === 'about_version');
  return [card(t('update'), list([[t('version'), version ? version.value : ''], [t('newer'), data.update_available || t('none')], [t('last_look'), lookText(data)], [t('state'), data.update_state]]),
    progressView(data), el('p', { class: 'muted' }, t('install_on_screen')))];
}

// The last report of the checker of batteries and inverters, as text and as a JSON file to keep. Read only: a check is started at the screen.
function reportCard(title, report, file) {
  if (!report || !report.text) return card(title, el('p', { class: 'muted' }, t('no_report')));
  const parts = [el('pre', { class: 'report' }, report.text)];
  if (report.report) {
    const link = el('a', { download: file, href: URL.createObjectURL(new Blob([JSON.stringify(report.report, null, 2)], { type: 'application/json' })) }, t('download_json'));
    parts.push(el('p', {}, link));
  }
  return card(title, ...parts);
}

function checkerPage(data) {
  return [reportCard(t('checker_battery'), data.battery, 'battery-report.json'), reportCard(t('checker_inverter'), data.inverter, 'inverter-report.json')];
}

function aboutPage(data) {
  return [card('A.R.M.O.R.', el('p', { class: 'muted' }, 'JuanenRac (Electro Hobby 3D) · GPL-3.0-or-later'),
    list(data.facts.map((f) => [t(f.name), f.value])))];
}

const SOURCES = { summary: ['solar', summaryPage], network: ['network', networkPage], config: ['settings', configPage], update: ['about', updatePage], checker: ['checker', checkerPage], about: ['about', aboutPage] };

// ---- the frame -----------------------------------------------------------------------------------------------------------------

function brand() {
  return el('div', { class: 'brand' }, el('div', { class: 'brand-mark' }, 'A'), el('div', {}, el('strong', {}, 'A.R.M.O.R.'), el('small', {}, 'SOLAR HMI')));
}

function languageSelect() {
  const select = el('select', { 'aria-label': t('language'), onchange: (event) => { state.language = event.target.value; draw(); } });
  for (const code of LANGUAGES) select.append(el('option', { value: code }, code));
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
  const user = el('input', { autocomplete: 'username', maxlength: '32' });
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

function shell(content) {
  const nav = el('nav', { class: 'nav' });
  for (const page of PAGES) {
    nav.append(el('button', { type: 'button', class: page === state.page ? 'active' : '', onclick: () => { state.page = page; draw(); } },
      el('span', { class: 'ico' }, ICONS[page]), t(page)));
  }
  const out = el('button', { type: 'button', class: 'b', onclick: async () => { await api('logout', {}); start(); } }, t('sign_out'));
  return el('div', { class: 'shell' }, el('aside', { class: 'side' }, brand(), nav, el('div', { class: 'side-foot' }, languageSelect(), out)),
    el('main', {}, el('header', { class: 'top' }, el('div', {}, el('p', { class: 'eyebrow' }, state.session.user), el('h1', {}, t(state.page)))), ...content));
}

async function draw() {
  const root = document.getElementById('app');
  window.clearTimeout(state.timer);
  document.documentElement.lang = state.language;
  if (!state.session || !state.session.authenticated) {
    root.replaceChildren(loginView());
    return;
  }
  const page = state.page;
  const [path, build] = SOURCES[page];
  let content;
  try {
    const answer = await api(path);
    if (answer.status === 401) { start(); return; }
    content = answer.status === 200 ? build(answer.data) : [el('div', { class: 'note bad' }, t(answer.data.error || 'failed'))];
  } catch (error) {
    content = [el('div', { class: 'note bad' }, t('no_answer'))];
  }
  if (page !== state.page) return;   // another page was chosen while this one was asked for
  root.replaceChildren(shell(content));
  // the summary follows the installation; the other pages are read when they are opened
  if (page === 'summary') state.timer = window.setTimeout(draw, 5000);
  else if (page === 'update' && state.following) state.timer = window.setTimeout(draw, 1000);   // also while the screen restarts
}

async function start() {
  window.clearTimeout(state.timer);
  try {
    const answer = await api('session');
    if (answer.status !== 200) throw new Error(answer.data.error || 'failed');
    const first = state.session === null;
    state.session = answer.data;
    if (first && LANGUAGES.includes(answer.data.language)) state.language = answer.data.language;
  } catch (error) {
    document.getElementById('app').replaceChildren(el('div', { class: 'center' }, el('div', { class: 'login' }, brand(), el('div', { class: 'note bad' }, t('no_answer')))));
    return;
  }
  draw();
}

start();
