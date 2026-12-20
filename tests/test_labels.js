// ARMOR-NODE-SOLAR-HMI host tests - the battery labels of the web access (panel/labels.js), run with node by tests/check_labels.py: the code of the QR against the vectors core/battery_code.hpp
// is tested with, the parts of the QR encoder against published values, every symbol it makes read back by a reader written here on its own (format, version, unmasking, the
// Reed-Solomon syndromes of every block, the data), the symbols of tests/qr_vectors.json module by module, and the sheets in whole printer dots.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
'use strict';

const fs = require('fs');
const path = require('path');
const LABELS = require(path.join(__dirname, '..', 'panel', 'labels.js'));

let checks = 0;
let failures = 0;
function check(condition, what) {
  checks++;
  if (!condition) {
    failures++;
    console.log('FAIL ' + what);
  }
}

// ---- the code of the QR, the same vectors as tests/test_battery_code.cpp -------------------------------------------------------------
const vectors = JSON.parse(fs.readFileSync(path.join(__dirname, 'battery_code_vectors.json'), 'utf8'));
for (const v of vectors.encode) {
  const code = LABELS.batteryCode(v.brand, v.serial);
  check(code === v.code, 'encode ' + JSON.stringify(v) + ' gave ' + code);
  const back = LABELS.decodeBatteryCode(v.code);
  check(back !== null && back.brand === v.brand && back.serial === v.serial, 'round trip of ' + v.code);
}
for (const v of vectors.decode) {
  const back = LABELS.decodeBatteryCode(v.code);
  check(back !== null && back.brand === v.brand && back.serial === v.serial, 'decode ' + v.code);
}
for (const text of vectors.reject) check(LABELS.decodeBatteryCode(text) === null, 'reject ' + JSON.stringify(text));
check(LABELS.decodeBatteryCode('ARMOR-BAT:pylontech:' + 'A'.repeat(64)) !== null, 'a field of 64 bytes is taken');
check(LABELS.decodeBatteryCode('ARMOR-BAT:pylontech:' + 'A'.repeat(65)) === null, 'a field of 65 bytes is refused');
check(LABELS.decodeBatteryCode('ARMOR-BAT:pylontech:' + '%41'.repeat(65)) === null, 'a field of 65 escaped bytes is refused');

// ---- the code of the QR of a slot, the same vectors as tests/test_battery_code.cpp and the slot sheets ---------------------------------------------
for (const v of vectors.slot_encode) {
  check(LABELS.slotFits(v.node, v.device, v.position), 'slot fits ' + v.code);
  check(LABELS.slotCode(v.node, v.device, v.position) === v.code, 'slot code of ' + JSON.stringify(v));
  const back = LABELS.decodeSlotCode(v.code);
  check(back !== null && back.node === v.node && back.device === v.device && back.position === v.position, 'slot round trip of ' + v.code);
  check(LABELS.decodeBatteryCode(v.code) === null, 'a slot code is not a battery code: ' + v.code);
}
for (const text of vectors.slot_reject) check(LABELS.decodeSlotCode(text) === null, 'slot reject ' + JSON.stringify(text));
check(LABELS.decodeSlotCode('ARMOR-BAT:pylontech:PPT1') === null, 'a battery code is not a slot code');
check(!LABELS.slotFits('solar-1', 'battery-1', 0) && !LABELS.slotFits('solar-1', 'battery-1', 17) && !LABELS.slotFits('Solar', 'battery-1', 1), 'a slot out of range or with capitals has no code');
{
  const words = { slot: 'Slot', group: 'Group', port: 'Port', address: 'Addr.' };
  const entries = [];
  for (let n = 1; n <= 7; n++) entries.push({ node: 'nodo-solar-1', device: 'battery-1', port: 1, address: n });
  const pages = LABELS.slotSheets(entries, 1, 1, words);
  check(pages.length === 2 && pages[0].labels === 6 && pages[1].labels === 1, 'seven slot stickers make two sheets of their own');
  const paths = pages[0].items.filter((item) => item.tag === 'path');
  check(paths.length === 6, 'a QR on each of the six slot stickers');
  const texts = pages[0].items.filter((item) => item.tag === 'text').map((item) => item.text);
  for (const wanted of ['SLOT', 'nodo-solar-1', 'battery-1', 'Port 1 · Addr. 1', 'ARMOR-SLOT:nodo-solar-1:battery-1:1']) check(texts.includes(wanted), 'the sticker says ' + wanted);
  const none = LABELS.slotSheets([{ node: 'nodo-solar-1', device: 'battery-1', port: 1, address: 0 }], 1, 1, words);
  check(none[0].items.filter((item) => item.tag === 'path').length === 0, 'no address, no QR');
  const second = LABELS.slotSheets([entries[0]], 2, 5, words);
  check(second.length === 1 && second[0].labels === 2, 'start at 5 uses the last two places of the first sheet');
  // every length stays a whole number of printer dots and inside the sheet
  for (const page of pages) for (const item of page.items) for (const key of ['x', 'y']) if (item.attributes[key] !== undefined) check(Number.isInteger(item.attributes[key]) && item.attributes[key] >= 0 && item.attributes[key] < LABELS.SHEET_W, 'slot item ' + key + ' in the sheet');
  // a battery sheet is unchanged by the generalised sheets()
  const bat = LABELS.sheets([{ brand: 'pylontech', maker: 'Pylontech', model: 'US2000C', serial: 'PPT1', node: 'n', device: 'battery-1', port: 1, address: 2 }], 1, 1, words);
  check(bat.length === 1 && bat[0].items.some((item) => item.tag === 'path'), 'battery sheets still draw their QR');
}

// ---- the parts of the encoder against published values ---------------------------------------------------------------------------------
// the bytes each version holds in byte mode at level M
check(JSON.stringify([1, 2, 3, 4, 5, 6, 7, 8, 9, 10].map(LABELS.capacity)) === JSON.stringify([14, 26, 42, 62, 84, 106, 122, 152, 180, 213]), 'byte capacity of versions 1-10 at M');
// the error correction of the data of "HELLO WORLD" in version 1-M, the example every description of the QR works through
const hello = [32, 91, 11, 120, 209, 114, 220, 77, 67, 64, 236, 17, 236, 17, 236, 17];
check(JSON.stringify(LABELS.rsRemainder(hello, LABELS.rsDivisor(10))) === JSON.stringify([196, 35, 39, 119, 235, 215, 231, 226, 93, 23]), 'Reed-Solomon of HELLO WORLD 1-M');
// the format strings of level M with each mask, and the version strings of versions 7 to 10 (ISO/IEC 18004 tables)
const FORMAT_M = ['101010000010010', '101000100100101', '101111001111100', '101101101001011', '100010111111001', '100000011001110', '100111110010111', '100101010100000'];
for (let mask = 0; mask < 8; mask++) check(LABELS.formatBits(mask).toString(2).padStart(15, '0') === FORMAT_M[mask], 'format string of M mask ' + mask);
const VERSION_INFO = { 7: '000111110010010100', 8: '001000010110111100', 9: '001001101010011001', 10: '001010010011010011' };
for (const [version, bits] of Object.entries(VERSION_INFO)) check(LABELS.versionBits(Number(version)).toString(2).padStart(18, '0') === bits, 'version string ' + version);

// ---- a reader of its own --------------------------------------------------------------------------------------------------------------
const EXP = new Array(512);
const LOG = new Array(256);
for (let i = 0, x = 1; i < 255; i++, x = (x << 1) ^ (x & 0x80 ? 0x11d : 0)) {
  EXP[i] = x;
  EXP[i + 255] = x;
  LOG[x] = i;
}
const gfMul = (a, b) => (a && b ? EXP[LOG[a] + LOG[b]] : 0);
// [error correction codewords per block, [data codewords of each block]] at level M
const TABLE = { 1: [10, [16]], 2: [16, [28]], 3: [26, [44]], 4: [18, [32, 32]], 5: [24, [43, 43]], 6: [16, [27, 27, 27, 27]], 7: [18, [31, 31, 31, 31]],
  8: [22, [38, 38, 39, 39]], 9: [22, [36, 36, 36, 37, 37]], 10: [26, [43, 43, 43, 43, 44]] };
const CENTRES = { 1: [], 2: [6, 18], 3: [6, 22], 4: [6, 26], 5: [6, 30], 6: [6, 34], 7: [6, 22, 38], 8: [6, 24, 42], 9: [6, 26, 46], 10: [6, 28, 50] };

// Reads a symbol given as modules[row][column]; throws with the reason when anything is not where the standard puts it.
function readSymbol(m) {
  const n = m.length;
  const version = (n - 17) / 4;
  if (!TABLE[version]) throw new Error('size ' + n);
  const reserved = Array.from({ length: n }, () => new Array(n).fill(false));
  const reserve = (r, c) => { if (r >= 0 && c >= 0 && r < n && c < n) reserved[r][c] = true; };
  // the finders: dark ring, light ring, dark 3 x 3, and the light separator
  for (const [r0, c0] of [[0, 0], [0, n - 7], [n - 7, 0]]) {
    for (let r = -1; r <= 7; r++) {
      for (let c = -1; c <= 7; c++) {
        const row = r0 + r, col = c0 + c;
        if (row < 0 || col < 0 || row >= n || col >= n) continue;
        const outer = r === -1 || r === 7 || c === -1 || c === 7;
        const ring = r === 0 || r === 6 || c === 0 || c === 6;
        const inner = r >= 2 && r <= 4 && c >= 2 && c <= 4;
        if (m[row][col] !== (!outer && (ring || inner))) throw new Error('finder at ' + r0 + ',' + c0);
        reserve(row, col);
      }
    }
  }
  for (let k = 8; k < n - 8; k++) {
    if (m[6][k] !== (k % 2 === 0) || m[k][6] !== (k % 2 === 0)) throw new Error('timing at ' + k);
    reserve(6, k);
    reserve(k, 6);
  }
  const centres = CENTRES[version];
  for (const r of centres) {
    for (const c of centres) {
      if ((r < 9 && c < 9) || (r < 9 && c > n - 9) || (r > n - 9 && c < 9)) continue;
      for (let dr = -2; dr <= 2; dr++) {
        for (let dc = -2; dc <= 2; dc++) {
          const ring = Math.max(Math.abs(dr), Math.abs(dc));
          if (m[r + dr][c + dc] !== (ring !== 1)) throw new Error('alignment at ' + r + ',' + c);
          reserve(r + dr, c + dc);
        }
      }
    }
  }
  if (!m[n - 8][8]) throw new Error('dark module');
  // the format, most significant bit first, in both copies
  const first = [[8, 0], [8, 1], [8, 2], [8, 3], [8, 4], [8, 5], [8, 7], [8, 8], [7, 8], [5, 8], [4, 8], [3, 8], [2, 8], [1, 8], [0, 8]];
  const second = [[n - 1, 8], [n - 2, 8], [n - 3, 8], [n - 4, 8], [n - 5, 8], [n - 6, 8], [n - 7, 8], [8, n - 8], [8, n - 7], [8, n - 6], [8, n - 5], [8, n - 4], [8, n - 3], [8, n - 2], [8, n - 1]];
  const word = (cells) => cells.map(([r, c]) => (m[r][c] ? '1' : '0')).join('');
  const format = word(first);
  if (word(second) !== format) throw new Error('the two copies of the format differ');
  const mask = FORMAT_M.indexOf(format);
  if (mask < 0) throw new Error('format ' + format + ' is not level M');
  for (const [r, c] of [...first, ...second, [n - 8, 8]]) reserve(r, c);
  if (version >= 7) {
    // bit 17 first: the block above the bottom-left finder read row by row from its last column, and its mirror
    let below = '', beside = '';
    for (let i = 17; i >= 0; i--) {
      const a = Math.floor(i / 3), b = n - 11 + (i % 3);
      below += m[b][a] ? '1' : '0';
      beside += m[a][b] ? '1' : '0';
      reserve(b, a);
      reserve(a, b);
    }
    if (below !== VERSION_INFO[version] || beside !== VERSION_INFO[version]) throw new Error('version information');
  }
  const flip = [(i, j) => (i + j) % 2 === 0, (i) => i % 2 === 0, (i, j) => j % 3 === 0, (i, j) => (i + j) % 3 === 0, (i, j) => (Math.floor(i / 2) + Math.floor(j / 3)) % 2 === 0,
    (i, j) => ((i * j) % 2) + ((i * j) % 3) === 0, (i, j) => (((i * j) % 2) + ((i * j) % 3)) % 2 === 0, (i, j) => (((i + j) % 2) + ((i * j) % 3)) % 2 === 0][mask];
  const bits = [];
  let up = true;
  for (let col = n - 1; col > 0; col -= 2) {
    if (col === 6) col = 5;
    for (let k = 0; k < n; k++) {
      const row = up ? n - 1 - k : k;
      for (const c of [col, col - 1]) if (!reserved[row][c]) bits.push(m[row][c] !== flip(row, c) ? 1 : 0);
    }
    up = !up;
  }
  const [ecc, lengths] = TABLE[version];
  const total = lengths.reduce((a, b) => a + b, 0) + ecc * lengths.length;
  if (bits.length < total * 8 || bits.length - total * 8 > 7) throw new Error('modules for data: ' + bits.length);
  const codewords = [];
  for (let i = 0; i < total; i++) codewords.push(bits.slice(i * 8, i * 8 + 8).reduce((v, b) => v * 2 + b, 0));
  const blocks = lengths.map(() => []);
  let at = 0;
  for (let i = 0; i < Math.max(...lengths); i++) lengths.forEach((length, b) => { if (i < length) blocks[b].push(codewords[at++]); });
  for (let i = 0; i < ecc; i++) blocks.forEach((block) => block.push(codewords[at++]));
  const data = [];
  blocks.forEach((block, b) => {
    for (let k = 0; k < ecc; k++) {   // a codeword of the code has every syndrome zero
      let s = 0;
      for (const c of block) s = gfMul(s, EXP[k]) ^ c;
      if (s !== 0) throw new Error('syndrome ' + k + ' of block ' + b);
    }
    data.push(...block.slice(0, lengths[b]));
  });
  const stream = data.flatMap((byte) => [7, 6, 5, 4, 3, 2, 1, 0].map((s) => (byte >> s) & 1));
  let p = 0;
  const take = (count) => { let v = 0; for (let i = 0; i < count; i++) v = v * 2 + stream[p++]; return v; };
  if (take(4) !== 4) throw new Error('not byte mode');
  const count = take(version < 10 ? 8 : 16);
  const out = [];
  for (let i = 0; i < count; i++) out.push(take(8));
  return { version, mask, bytes: out };
}

// every version from 1 to 10 at its edge and in between, with every mask and with the chosen one
const bytesOf = (text) => Array.from(new TextEncoder().encode(text));
const samples = ['ARMOR-BAT:pylontech:PPTBH02012345678', 'A', 'ARMOR-BAT:jk:%C3%91and%C3%BA-7'];
for (const length of [14, 15, 26, 27, 42, 43, 62, 63, 84, 85, 106, 107, 122, 123, 152, 153, 180, 181, 213]) {
  let text = '';
  for (let i = 0; text.length < length; i++) text += String.fromCharCode(33 + ((i * 7) % 94));
  samples.push(text);
}
for (const text of samples) {
  const bytes = bytesOf(text);
  for (const mask of [undefined, 0, 1, 2, 3, 4, 5, 6, 7]) {
    const qr = LABELS.encodeQr(bytes, mask);
    try {
      const read = readSymbol(qr.modules);
      check(JSON.stringify(read.bytes) === JSON.stringify(bytes) && read.version === qr.version && read.mask === qr.mask, 'read back ' + text.length + ' bytes, mask ' + mask);
    } catch (error) {
      check(false, 'read back ' + text.length + ' bytes, mask ' + mask + ': ' + error.message);
    }
  }
}
check(LABELS.encodeQr(bytesOf('x'.repeat(214))) === null, 'more than version 10 holds is refused');
check(LABELS.encodeQr(bytesOf('x'.repeat(14))).version === 1 && LABELS.encodeQr(bytesOf('x'.repeat(15))).version === 2, 'the smallest version is chosen');

// the symbols kept in tests/qr_vectors.json, module by module (a change of the encoder that still reads back but draws another symbol shows here)
const kept = JSON.parse(fs.readFileSync(path.join(__dirname, 'qr_vectors.json'), 'utf8'));
for (const v of kept.symbols) {
  const qr = LABELS.encodeQr(bytesOf(v.text));
  const rows = qr.modules.map((row) => row.map((on) => (on ? '1' : '0')).join(''));
  check(qr.version === v.version && qr.mask === v.mask && JSON.stringify(rows) === JSON.stringify(v.rows), 'kept symbol of ' + JSON.stringify(v.text));
  check(JSON.stringify(readSymbol(v.rows.map((row) => [...row].map((c) => c === '1'))).bytes) === JSON.stringify(bytesOf(v.text)), 'kept symbol reads ' + JSON.stringify(v.text));
}

// ---- the sheets -------------------------------------------------------------------------------------------------------------------------
const words = { port: 'Port', address: 'Addr' };
const entry = { brand: 'pylontech', maker: 'Pylontech', model: 'US3000C', serial: 'PPTBH02012345678', firmware: 'V2.8', chip: 'N32G455VEL7', node: 'solar-1', device: 'battery-1', port: 2, address: 3 };
const numbers = /-?\d+(\.\d+)?/g;
function inside(item, left, top) {
  const a = item.attributes;
  if (item.tag === 'path') {
    const values = a.d.match(numbers).map(Number);
    return values.every((v) => Number.isInteger(v));
  }
  if (item.tag === 'text') return Number.isInteger(a.x) && Number.isInteger(a.y) && a.x >= left + 8 && a.y <= top + LABELS.LABEL - 8 && a.y > top + 8 && Number.isInteger(a['font-size']);
  return true;
}
for (const start of [1, 2, 3, 4, 5, 6]) {
  for (const copies of [1, 2, 6, 7]) {
    const out = LABELS.sheets([entry], copies, start, words);
    check(out.length === Math.ceil((start - 1 + copies) / LABELS.PER_SHEET), 'sheets for start ' + start + ' and ' + copies + ' copies');
    check(out.reduce((sum, sheet) => sum + sheet.labels, 0) === copies, 'labels for start ' + start + ' and ' + copies + ' copies');
  }
}
const sheet = LABELS.sheets([entry, Object.assign({}, entry, { serial: 'K221E20C3-0042_x', model: 'UP5000', chip: 'STM32F107' })], 1, 5, words);
check(sheet.length === 1 && sheet[0].labels === 2, 'two labels from the fifth place fit one sheet');
for (const item of sheet[0].items) {
  check(item.attributes.fill === LABELS.INK, 'only black: ' + item.tag);
  check(!('opacity' in item.attributes) && !('fill-opacity' in item.attributes) && !('stroke' in item.attributes), 'no grey and no strokes: ' + item.tag);
  if (item.tag === 'path') {
    check(item.attributes['shape-rendering'] === 'crispEdges', 'the QR has crisp edges');
    check(Number.isInteger(item.module) && item.module >= LABELS.MIN_MODULE && item.box <= LABELS.QR_BOX, 'the module is a whole number of dots, ' + item.module);
  }
}
// the fifth place is the middle of the lower row: everything of the first label stays in it
const fifth = LABELS.labelItems(entry, 400, 400, words);
check(fifth.every((item) => inside(item, 400, 400)), 'every element of a label is in whole dots and in its own square');
const qr = fifth.find((item) => item.tag === 'path');
const xs = qr.attributes.d.match(/M(\d+),(\d+)/g).map((move) => move.slice(1).split(',').map(Number));
const quiet = LABELS.QUIET * qr.module;
check(Math.min(...xs.map(([x]) => x)) === 408 + quiet && Math.min(...xs.map(([, y]) => y)) === 408 + quiet, 'the quiet zone is four modules');
check(LABELS.encodeQr(bytesOf(LABELS.batteryCode('pylontech', 'PPTBH02012345678'))).version === 3 && qr.module === 6, 'a Pylontech code is version 3 with modules of 6 dots (0.75 mm)');
// the cut marks: at the border only, one dot wide, never longer than 3 mm
for (const mark of LABELS.cutMarks()) {
  const a = mark.attributes;
  check(Math.min(a.width, a.height) === 1 && Math.max(a.width, a.height) === 24, 'a cut mark is 1 x 24 dots');
  check(a.x === 0 || a.y === 0 || a.x + a.width === LABELS.SHEET_W || a.y + a.height === LABELS.SHEET_H, 'a cut mark touches the border');
}
// a battery whose serial is not known gets no QR, and a too long serial still fits its line
check(!LABELS.labelItems(Object.assign({}, entry, { serial: '' }), 0, 0, words).some((item) => item.tag === 'path'), 'no QR without a serial number');
const long = LABELS.labelItems(Object.assign({}, entry, { serial: 'X'.repeat(40) }), 0, 0, words).find((item) => item.text === 'X'.repeat(40));
check(long && long.attributes.textLength === LABELS.LABEL - 24, 'a long serial is squeezed to its line');

// a serial number the screen would refuse (over 64 bytes), or a battery with no brand, gets the text of its label but no QR
check(!LABELS.labelItems(Object.assign({}, entry, { serial: 'Y'.repeat(65) }), 0, 0, words).some((item) => item.tag === 'path'), 'no QR for a serial number of 65 bytes');
check(LABELS.labelItems(Object.assign({}, entry, { serial: 'Y'.repeat(64) }), 0, 0, words).some((item) => item.tag === 'path'), 'a QR for a serial number of 64 bytes');
check(!LABELS.labelItems(Object.assign({}, entry, { brand: '' }), 0, 0, words).some((item) => item.tag === 'path'), 'no QR without a brand');
check(LABELS.codeFits('pylontech', 'A') && !LABELS.codeFits('pylontech', '') && !LABELS.codeFits('p'.repeat(65), 'A'), 'codeFits agrees with the limits of the reader');

console.log('test_labels: ' + checks + ' checks, ' + failures + ' failed');
process.exit(failures === 0 ? 0 : 1);
