// ARMOR-NODE-SOLAR-HMI - the pages of the web access: the same menu as the field nodes (Summary, Network, Configuration, Update, About). Everything is written with textContent, so
// that no name sent by an equipment can become part of the page. The words are in text.js; what may be changed and how it is checked is core/web_edit.hpp.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
'use strict';

const PAGES = ['summary', 'network', 'config', 'update', 'about'];
const ICONS = { summary: '☀', network: '⇄', config: '⚙', update: '⇧', about: 'ⓘ' };
const state = { language: 'en', session: null, page: 'summary', timer: 0 };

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

// ---- forms ---------------------------------------------------------------------------------------------------------------------

// One field of a form: `key` is the board's name of the setting, `value` what it holds now. A secret starts empty and is sent only when something is typed.
function field(key, label, value, kind, options) {
  let input;
  if (kind === 'check') {
    input = el('input', { type: 'checkbox' });
    input.checked = value === true;
    return { key, kind, was: value ? 'on' : 'off', read: () => (input.checked ? 'on' : 'off'), view: el('label', { class: 'check' }, input, label) };
  }
  if (kind === 'select') {
    input = el('select', {});
    for (const option of options) input.append(el('option', { value: option }, option));
  } else {
    input = el('input', { type: kind === 'secret' ? 'password' : 'text', autocomplete: kind === 'secret' ? 'new-password' : 'off', maxlength: '128' });
  }
  input.value = value === undefined ? '' : String(value);
  const hint = kind === 'secret' ? el('span', { class: 'hint' }, t('kept_if_empty')) : null;
  return { key, kind, was: input.value, read: () => input.value, view: el('label', { class: 'field' }, el('span', {}, label), input, hint) };
}

async function send(set, message) {
  if (Object.keys(set).length === 0) return;
  const answer = await api('settings', { set });
  if (answer.status === 401) { start(); return; }
  message.className = answer.status === 200 ? 'note info' : 'note bad';
  message.textContent = answer.status === 200 ? t('saved_restart') : t(answer.data.error || 'failed') + (answer.data.key ? ' (' + answer.data.key + ')' : '');
}

// A card of fields with its Save button: only what was changed is sent.
function form(title, fields) {
  const message = el('div', {});
  const save = el('button', { type: 'submit', class: 'b primary' }, t('save'));
  return el('form', {
    class: 'card', onsubmit: (event) => {
      event.preventDefault();
      const set = {};
      for (const f of fields) if (f.read() !== f.was) set[f.key] = f.read();
      send(set, message);
    },
  }, el('h2', {}, title), ...fields.map((f) => f.view), message, el('div', { class: 'actions' }, save));
}

// A button that asks once before it does what it says.
function sure(label, question, run) {
  return el('button', { type: 'button', class: 'b', onclick: () => { if (window.confirm(question)) run(); } }, label);
}

function interfaceForm(title, prefix, side, more) {
  return form(title, [...more, field(prefix + 'dhcp', t('dhcp'), side.dhcp, 'check'), field(prefix + 'ip', t('fixed_ip'), side.ip), field(prefix + 'mask', t('mask'), side.mask),
    field(prefix + 'gw', t('gateway'), side.gateway), field(prefix + 'dns', t('dns'), side.dns)]);
}

function networkPage(data) {
  return [el('div', { class: 'grid' },
    card(t('address'), list([['Ethernet', data.ethernet.address], ['Wi-Fi', data.wifi.address]])),
    interfaceForm('Ethernet', 'eth.', data.ethernet, []),
    interfaceForm('Wi-Fi', 'wifi.', data.wifi, [field('wifi', t('enabled'), data.wifi_on, 'check'), field('wifi.ssid', t('network_name'), data.ssid),
      field('wifi.password', t('password') + ' (' + held(data.wifi_password_set) + ')', '', 'secret')]))];
}

function backupCard() {
  const message = el('div', {});
  const file = el('input', { type: 'file', accept: 'application/json' });
  file.addEventListener('change', async () => {
    const chosen = file.files[0];
    if (!chosen || chosen.size > 4096) { message.className = 'note bad'; message.textContent = t('invalid'); return; }
    try {
      send(JSON.parse(await chosen.text()).set || {}, message);
    } catch (error) {
      message.className = 'note bad';
      message.textContent = t('invalid');
    }
  });
  const copy = el('button', {
    type: 'button', class: 'b', onclick: async () => {
      const answer = await api('backup');
      if (answer.status !== 200) return;
      const link = el('a', { href: URL.createObjectURL(new Blob([JSON.stringify(answer.data, null, 2)], { type: 'application/json' })), download: 'solar-screen-settings.json' });
      link.click();
      URL.revokeObjectURL(link.href);
    },
  }, t('backup'));
  return card(t('copy_settings'), el('p', { class: 'muted' }, t('copy_no_passwords')), el('div', { class: 'actions' }, copy), el('label', { class: 'field' }, el('span', {}, t('restore')), file), message);
}

function configPage(data) {
  return [el('div', { class: 'grid' },
    form(t('server'), [field('server.host', t('address'), data.host), field('server.port', t('port'), data.port), field('server.tls', 'TLS', data.tls, 'check'),
      field('server.fingerprint', t('fingerprint'), data.fingerprint), field('server.user', t('user'), data.user),
      field('server.password', t('password') + ' (' + held(data.password_set) + ')', '', 'secret'), field('link', t('read_server'), data.link_on, 'check')]),
    form(t('screen'), [field('language', t('language'), data.language, 'select', LANGUAGES), field('time.zone', t('time_zone'), data.time_zone, 'select', data.zones),
      field('time.ntp', t('time_server'), data.ntp), field('screen.off', t('screen_off') + ' (s)', data.screen_off_s), field('update.check', t('update_check'), data.update_check, 'check'),
      field('web.sources', t('allowed'), data.web_sources)]),
    backupCard(),
    card(t('restart'), el('p', { class: 'muted' }, t('restart_applies')),
      el('div', { class: 'actions' }, sure(t('restart'), t('restart') + '?', () => api('restart', {})))))];
}

function updatePage(data) {
  const version = data.facts.find((f) => f.name === 'about_version');
  const message = el('div', {});
  const install = data.update_available && !['installing', 'restarting'].includes(data.update_state) ? sure(t('install'), t('install') + ' ' + data.update_available + '?', async () => {
    const answer = await api('update/install', {});
    message.className = answer.status === 200 ? 'note info' : 'note bad';
    message.textContent = answer.status === 200 ? t('installing') : t(answer.data.error || 'failed');
  }) : null;
  return [card(t('update'), list([[t('version'), version ? version.value : ''], [t('newer'), data.update_available || t('none')], [t('state'), data.update_state]]),
    el('p', { class: 'muted' }, t('install_signed_only')), message, el('div', { class: 'actions' }, install))];
}

function aboutPage(data) {
  return [card('A.R.M.O.R.', el('p', { class: 'muted' }, 'JuanenRac (Electro Hobby 3D) · GPL-3.0-or-later'),
    list(data.facts.map((f) => [t(f.name), f.value])))];
}

const SOURCES = { summary: ['solar', summaryPage], network: ['network', networkPage], config: ['settings', configPage], update: ['about', updatePage], about: ['about', aboutPage] };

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
  el('label', { class: 'field' }, el('span', {}, t('user')), user), el('label', { class: 'field' }, el('span', {}, t('password')), password), error,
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
