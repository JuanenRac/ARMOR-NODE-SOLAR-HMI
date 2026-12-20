// ARMOR-NODE-SOLAR-HMI - the battery labels of the web access: the code of the QR (the same text as core/battery_code.hpp), a small QR encoder (byte mode, versions 1 to 10, error
// correction M, no library: the panel works with no Internet and its policy loads nothing from elsewhere) and the drawing of the sheets for a 203 dpi thermal printer: 150 x 100 mm,
// six labels of 50 x 50 mm, every length a whole number of printer dots. Pure: it builds descriptions of SVG elements that app.js turns into nodes; tests/test_labels.js runs it with node.
// The build joins text.js, this file and app.js into the one script the page loads (main/CMakeLists.txt).
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
'use strict';

const LABELS = (() => {
  // ---- the code of the QR: ARMOR-BAT:<brand>:<serial> ------------------------------------------------------------------------------------
  const PREFIX = 'ARMOR-BAT:';
  const MAX_FIELD = 64;
  const plain = (b) => b > 0x20 && b < 0x7f && b !== 0x3a && b !== 0x25;   // printable ASCII but the space, ':' and '%'

  function escapeField(text) {
    let out = '';
    for (const b of new TextEncoder().encode(String(text))) out += plain(b) ? String.fromCharCode(b) : '%' + b.toString(16).toUpperCase().padStart(2, '0');
    return out;
  }

  // Whether the code can be read back by decode (core/battery_code.hpp encodable()): both fields filled, none over MAX_FIELD bytes. A longer serial number gets no QR.
  function codeFits(brand, serial) {
    const size = (text) => new TextEncoder().encode(String(text)).length;
    return Boolean(brand) && Boolean(serial) && size(brand) <= MAX_FIELD && size(serial) <= MAX_FIELD;
  }

  function batteryCode(brand, serial) {
    return PREFIX + escapeField(brand) + ':' + escapeField(serial);
  }

  function unescapeField(field) {
    if (!field) return null;
    const bytes = [];
    for (let i = 0; i < field.length; i++) {
      const c = field.charCodeAt(i);
      if (c === 0x25) {
        const pair = field.slice(i + 1, i + 3);
        if (!/^[0-9A-Fa-f]{2}$/.test(pair)) return null;
        bytes.push(parseInt(pair, 16));
        i += 2;
      } else if (plain(c)) {
        bytes.push(c);
      } else {
        return null;
      }
      if (bytes.length > MAX_FIELD) return null;
    }
    return new TextDecoder().decode(new Uint8Array(bytes));
  }

  // The brand and the serial of a scanned code, or null (core/battery_code.hpp decode()).
  function decodeBatteryCode(text) {
    if (typeof text !== 'string' || !text.startsWith(PREFIX)) return null;
    const parts = text.slice(PREFIX.length).split(':');
    if (parts.length !== 2) return null;
    const brand = unescapeField(parts[0]);
    const serial = unescapeField(parts[1]);
    return brand === null || serial === null ? null : { brand, serial };
  }

  // ---- the code of the QR of a slot: ARMOR-SLOT:<node>:<device>:<position> ----------------------------------------------------------
  // The second sticker of the service mode (the same text as core/battery_code.hpp slot_encode and as slot_code of ARMOR-COMMON): the node, the battery port of the node (`device`)
  // and the ADDRESS of the module on the bus of that port, 1 to 16. Node and device are lowercase letters, digits, '-' and '_'; nothing in it is secret.
  const SLOT_PREFIX = 'ARMOR-SLOT:';
  const SLOT_MIN = 1, SLOT_MAX = 16;
  const slotName = (text) => typeof text === 'string' && text.length > 0 && text.length <= MAX_FIELD && /^[a-z0-9_-]+$/.test(text);
  const slotPosition = (n) => Number.isInteger(n) && n >= SLOT_MIN && n <= SLOT_MAX;

  // Whether the slot has a code the screen can read back: a valid node and device and an address from 1 to 16 (a battery that says no module has no slot).
  function slotFits(node, device, position) {
    return slotName(node) && slotName(device) && slotPosition(position);
  }

  function slotCode(node, device, position) {
    return SLOT_PREFIX + node + ':' + device + ':' + position;
  }

  // The node, the device and the address of a scanned slot code, or null (core/battery_code.hpp slot_decode()).
  function decodeSlotCode(text) {
    if (typeof text !== 'string' || !text.startsWith(SLOT_PREFIX)) return null;
    const parts = text.slice(SLOT_PREFIX.length).split(':');
    if (parts.length !== 3 || !/^[0-9]{1,2}$/.test(parts[2])) return null;
    const position = Number(parts[2]);
    if (String(position) !== parts[2] || !slotFits(parts[0], parts[1], position)) return null;
    return { node: parts[0], device: parts[1], position };
  }

  // ---- the QR: byte mode, error correction M, versions 1 to 10 -----------------------------------------------------------------------
  // Per version: the error correction codewords of a block, then the blocks of the first group and their data codewords, then those of the second group.
  const BLOCKS_M = [null, [10, 1, 16, 0, 0], [16, 1, 28, 0, 0], [26, 1, 44, 0, 0], [18, 2, 32, 0, 0], [24, 2, 43, 0, 0], [16, 4, 27, 0, 0], [18, 4, 31, 0, 0],
    [22, 2, 38, 2, 39], [22, 3, 36, 2, 37], [26, 4, 43, 1, 44]];
  const ALIGNMENT = [null, [], [6, 18], [6, 22], [6, 26], [6, 30], [6, 34], [6, 22, 38], [6, 24, 42], [6, 26, 46], [6, 28, 50]];
  const MAX_VERSION = 10;

  const dataCodewords = (version) => { const b = BLOCKS_M[version]; return b[1] * b[2] + b[3] * b[4]; };
  // the bytes one version holds in byte mode: 4 bits of mode, then the count (8 bits up to version 9, 16 from version 10)
  const capacity = (version) => Math.floor((dataCodewords(version) * 8 - 4 - (version < 10 ? 8 : 16)) / 8);

  // the field of 256 elements of the QR (x^8 + x^4 + x^3 + x^2 + 1)
  const EXP = new Uint8Array(512);
  const LOG = new Uint8Array(256);
  (() => {
    let x = 1;
    for (let i = 0; i < 255; i++) {
      EXP[i] = x;
      LOG[x] = i;
      x <<= 1;
      if (x & 0x100) x ^= 0x11d;
    }
    for (let i = 255; i < 512; i++) EXP[i] = EXP[i - 255];
  })();
  const multiply = (a, b) => (a === 0 || b === 0 ? 0 : EXP[LOG[a] + LOG[b]]);

  // The generator of `degree` error correction codewords, highest power first, its leading 1 left out.
  function rsDivisor(degree) {
    const result = new Array(degree).fill(0);
    result[degree - 1] = 1;
    let root = 1;
    for (let i = 0; i < degree; i++) {
      for (let j = 0; j < degree; j++) {
        result[j] = multiply(result[j], root);
        if (j + 1 < degree) result[j] ^= result[j + 1];
      }
      root = multiply(root, 0x02);
    }
    return result;
  }

  function rsRemainder(data, divisor) {
    const result = new Array(divisor.length).fill(0);
    for (const b of data) {
      const factor = b ^ result.shift();
      result.push(0);
      for (let i = 0; i < divisor.length; i++) result[i] ^= multiply(divisor[i], factor);
    }
    return result;
  }

  // The 15 bits of the format: level M (00) and the mask, BCH(15,5), then the fixed XOR.
  function formatBits(mask) {
    const data = mask & 7;
    let rem = data;
    for (let i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >>> 9) * 0x537);
    return ((data << 10) | rem) ^ 0x5412;
  }

  // The 18 bits of the version, from version 7: BCH(18,6).
  function versionBits(version) {
    let rem = version;
    for (let i = 0; i < 12; i++) rem = (rem << 1) ^ ((rem >>> 11) * 0x1f25);
    return (version << 12) | rem;
  }

  const MASKS = [
    (x, y) => (x + y) % 2 === 0,
    (x, y) => y % 2 === 0,
    (x) => x % 3 === 0,
    (x, y) => (x + y) % 3 === 0,
    (x, y) => (Math.floor(x / 3) + Math.floor(y / 2)) % 2 === 0,
    (x, y) => ((x * y) % 2) + ((x * y) % 3) === 0,
    (x, y) => (((x * y) % 2) + ((x * y) % 3)) % 2 === 0,
    (x, y) => (((x + y) % 2) + ((x * y) % 3)) % 2 === 0,
  ];

  // The codewords in the order they are placed: the data of every block taken in turn, then their error correction.
  function codewordsOf(bytes, version) {
    const [ecLength, firstBlocks, firstData, secondBlocks, secondData] = BLOCKS_M[version];
    const total = dataCodewords(version);
    const bits = [];
    const put = (value, length) => { for (let i = length - 1; i >= 0; i--) bits.push((value >>> i) & 1); };
    put(0b0100, 4);
    put(bytes.length, version < 10 ? 8 : 16);
    for (const b of bytes) put(b, 8);
    put(0, Math.min(4, total * 8 - bits.length));
    put(0, (8 - (bits.length % 8)) % 8);
    for (let pad = 0xec; bits.length < total * 8; pad ^= 0xec ^ 0x11) put(pad, 8);
    const data = [];
    for (let i = 0; i < bits.length; i += 8) data.push(bits.slice(i, i + 8).reduce((byte, bit) => (byte << 1) | bit, 0));
    const divisor = rsDivisor(ecLength);
    const blocks = [];
    let at = 0;
    for (let i = 0; i < firstBlocks + secondBlocks; i++) {
      const length = i < firstBlocks ? firstData : secondData;
      const part = data.slice(at, at + length);
      at += length;
      blocks.push({ data: part, ecc: rsRemainder(part, divisor) });
    }
    const out = [];
    for (let i = 0; i < Math.max(firstData, secondData); i++) for (const block of blocks) if (i < block.data.length) out.push(block.data[i]);
    for (let i = 0; i < ecLength; i++) for (const block of blocks) out.push(block.ecc[i]);
    return out;
  }

  // The score of a masked symbol (ISO/IEC 18004: runs, 2 x 2 blocks, finder-like patterns, balance of dark and light): the lowest is chosen.
  function penalty(dark) {
    const size = dark.length;
    let score = 0;
    const lines = [];
    for (let i = 0; i < size; i++) {
      lines.push(dark[i]);
      lines.push(dark.map((row) => row[i]));
    }
    for (const line of lines) {
      let run = 1;
      for (let i = 1; i <= size; i++) {
        if (i < size && line[i] === line[i - 1]) { run++; continue; }
        if (run >= 5) score += 3 + run - 5;
        run = 1;
      }
      for (let i = 0; i + 7 <= size; i++) {
        const finder = line[i] && !line[i + 1] && line[i + 2] && line[i + 3] && line[i + 4] && !line[i + 5] && line[i + 6];
        if (!finder) continue;
        const lightBefore = i >= 4 && !line[i - 1] && !line[i - 2] && !line[i - 3] && !line[i - 4];
        const lightAfter = i + 11 <= size && !line[i + 7] && !line[i + 8] && !line[i + 9] && !line[i + 10];
        if (lightBefore || lightAfter) score += 40;
      }
    }
    let darkCount = 0;
    for (let y = 0; y < size; y++) {
      for (let x = 0; x < size; x++) {
        if (dark[y][x]) darkCount++;
        if (x + 1 < size && y + 1 < size && dark[y][x] === dark[y][x + 1] && dark[y][x] === dark[y + 1][x] && dark[y][x] === dark[y + 1][x + 1]) score += 3;
      }
    }
    score += 10 * Math.floor(Math.abs((darkCount * 100) / (size * size) - 50) / 5);
    return score;
  }

  // The symbol of `bytes` (a Uint8Array or an array of 0-255) in the smallest version that holds them; null when version 10 does not. `mask` forces one mask (0-7) for the tests.
  function encodeQr(bytes, mask) {
    let version = 0;
    for (let v = 1; v <= MAX_VERSION && !version; v++) if (bytes.length <= capacity(v)) version = v;
    if (!version) return null;
    const size = 17 + 4 * version;
    const dark = Array.from({ length: size }, () => new Array(size).fill(false));
    const fixed = Array.from({ length: size }, () => new Array(size).fill(false));
    const set = (x, y, on) => { dark[y][x] = on; fixed[y][x] = true; };
    for (let i = 0; i < size; i++) {   // the timing patterns
      set(6, i, i % 2 === 0);
      set(i, 6, i % 2 === 0);
    }
    for (const [cx, cy] of [[3, 3], [size - 4, 3], [3, size - 4]]) {   // the finder patterns and their light separators
      for (let dy = -4; dy <= 4; dy++) {
        for (let dx = -4; dx <= 4; dx++) {
          const x = cx + dx, y = cy + dy;
          if (x < 0 || y < 0 || x >= size || y >= size) continue;
          const ring = Math.max(Math.abs(dx), Math.abs(dy));
          set(x, y, ring !== 2 && ring !== 4);
        }
      }
    }
    const centres = ALIGNMENT[version];
    const last = centres.length - 1;
    for (let i = 0; i <= last; i++) {
      for (let j = 0; j <= last; j++) {
        if ((i === 0 && j === 0) || (i === 0 && j === last) || (i === last && j === 0)) continue;   // where the finders are
        for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) set(centres[i] + dx, centres[j] + dy, Math.max(Math.abs(dx), Math.abs(dy)) !== 1);
      }
    }
    // the two copies of the format around the finders, and the dark module
    const drawFormat = (target, m) => {
      const bits = formatBits(m);
      const put = (x, y, i) => { target[y][x] = i < 0 || ((bits >>> i) & 1) === 1; fixed[y][x] = true; };
      for (let i = 0; i <= 5; i++) put(8, i, i);
      put(8, 7, 6);
      put(8, 8, 7);
      put(7, 8, 8);
      for (let i = 9; i < 15; i++) put(14 - i, 8, i);
      for (let i = 0; i < 8; i++) put(size - 1 - i, 8, i);
      for (let i = 8; i < 15; i++) put(8, size - 15 + i, i);
      put(8, size - 8, -1);
    };
    drawFormat(dark, 0);   // keeps the place of the format away from the data
    if (version >= 7) {
      const bits = versionBits(version);
      for (let i = 0; i < 18; i++) {
        const on = ((bits >>> i) & 1) === 1;
        const a = size - 11 + (i % 3), b = Math.floor(i / 3);
        set(a, b, on);
        set(b, a, on);
      }
    }
    // the codewords, two columns at a time from the right, up and down in turn, past the vertical timing pattern
    const codewords = codewordsOf(bytes, version);
    let i = 0;
    for (let right = size - 1; right >= 1; right -= 2) {
      if (right === 6) right = 5;
      for (let vert = 0; vert < size; vert++) {
        for (let j = 0; j < 2; j++) {
          const x = right - j;
          const upward = ((right + 1) & 2) === 0;
          const y = upward ? size - 1 - vert : vert;
          if (fixed[y][x]) continue;
          if (i < codewords.length * 8) dark[y][x] = ((codewords[i >>> 3] >>> (7 - (i & 7))) & 1) === 1;
          i++;
        }
      }
    }
    const masked = (m) => {
      const out = dark.map((row) => row.slice());
      for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) if (!fixed[y][x] && MASKS[m](x, y)) out[y][x] = !out[y][x];
      drawFormat(out, m);
      return out;
    };
    let chosen = mask;
    if (chosen === undefined) {
      let best = Infinity;
      for (let m = 0; m < 8; m++) {
        const score = penalty(masked(m));
        if (score < best) { best = score; chosen = m; }
      }
    }
    return { version, size, mask: chosen, modules: masked(chosen) };
  }

  // ---- the sheets: 150 x 100 mm at 8 dots a millimetre, three columns and two rows of 50 x 50 mm --------------------------------------
  const DOTS_PER_MM = 8;
  const SHEET_W = 1200, SHEET_H = 800, LABEL = 400, COLUMNS = 3, PER_SHEET = 6;
  const QR_BOX = 224;      // the most a QR takes with its quiet zone (28 mm)
  const QUIET = 4;         // modules of light margin around the symbol
  const MIN_MODULE = 3;    // dots: 0.375 mm, the smallest module a phone still reads from such a print
  const FONT = 'Arial, Helvetica, "Liberation Sans", "DejaVu Sans", sans-serif';
  const ADVANCE = 0.66;    // the width of a bold capital or digit in em, as an estimate; a text that would still be wider is squeezed to its room (textLength)
  const INK = '#000';      // black only: a thermal printer makes grey with dots

  function text(x, y, words, most, least, room) {
    let size = most;
    while (size > least && words.length * ADVANCE * size > room) size--;
    const attributes = { x, y, 'font-size': size, 'font-family': FONT, 'font-weight': '700', fill: INK };
    if (words.length * ADVANCE * size > room) Object.assign(attributes, { textLength: room, lengthAdjust: 'spacingAndGlyphs' });
    return { tag: 'text', attributes, text: words };
  }

  // The QR of a label as one path of whole dots, its quiet zone left white; null when the code does not fit a label.
  function qrItem(code, left, top) {
    const qr = encodeQr(new TextEncoder().encode(code));
    if (!qr) return null;
    const module = Math.floor(QR_BOX / (qr.size + 2 * QUIET));
    if (module < MIN_MODULE) return null;
    let d = '';
    for (let y = 0; y < qr.size; y++) {
      for (let x = 0; x < qr.size; x++) {
        if (!qr.modules[y][x] || (x > 0 && qr.modules[y][x - 1])) continue;
        let run = 1;
        while (x + run < qr.size && qr.modules[y][x + run]) run++;
        d += 'M' + (left + (QUIET + x) * module) + ',' + (top + (QUIET + y) * module) + 'h' + run * module + 'v' + module + 'h-' + run * module + 'z';
      }
    }
    return { tag: 'path', attributes: { d, fill: INK, 'shape-rendering': 'crispEdges' }, module, version: qr.version, box: (qr.size + 2 * QUIET) * module };
  }

  // One label at (left, top). `entry`: brand, maker, model, serial, firmware, chip, node, device, port, address. `words`: port, address (in the language of the page).
  function labelItems(entry, left, top, words) {
    const items = [];
    const qr = entry.serial && codeFits(entry.brand, entry.serial) ? qrItem(batteryCode(entry.brand, entry.serial), left + 8, top + 8) : null;
    if (qr) items.push(qr);
    const column = left + 8 + QR_BOX + 4, columnRoom = left + LABEL - 12 - column;
    if (entry.maker) items.push(text(column, top + 44, String(entry.maker).toUpperCase(), 24, 16, columnRoom));
    if (entry.model) items.push(text(column, top + 96, entry.model, 40, 20, columnRoom));
    if (entry.firmware) items.push(text(column, top + 136, 'FW', 20, 20, columnRoom), text(column, top + 172, entry.firmware, 30, 18, columnRoom));
    if (entry.chip) items.push(text(column, top + 206, entry.chip, 22, 14, columnRoom));
    const wideRoom = LABEL - 24;
    if (entry.serial) items.push(text(left + 12, top + 262, 'S/N', 20, 20, wideRoom), text(left + 12, top + 304, entry.serial, 40, 18, wideRoom));
    const where = [entry.node, entry.device].filter(Boolean).join(' / ');
    if (where) items.push(text(left + 12, top + 344, where, 24, 16, wideRoom));
    const place = [entry.port ? words.port + ' ' + entry.port : '', entry.address ? words.address + ' ' + entry.address : ''].filter(Boolean).join(' · ');
    if (place) items.push(text(left + 12, top + 380, place, 24, 16, wideRoom));
    return items;
  }

  // The label of one SLOT at (left, top): the QR of ARMOR-SLOT, and in plain type the node, the group (the battery port of the node), the console port and the address on its bus, so that
  // a person can read what the code says. `entry`: node, device, port, address. `words`: slot, group, port, address (in the language of the page). A slot with no address has no QR.
  function slotItems(entry, left, top, words) {
    const items = [];
    const qr = slotFits(entry.node, entry.device, entry.address) ? qrItem(slotCode(entry.node, entry.device, entry.address), left + 8, top + 8) : null;
    if (qr) items.push(qr);
    const column = left + 8 + QR_BOX + 4, columnRoom = left + LABEL - 12 - column;
    items.push(text(column, top + 44, String(words.slot).toUpperCase(), 28, 16, columnRoom));
    if (entry.node) items.push(text(column, top + 96, entry.node, 36, 14, columnRoom));
    if (entry.device) items.push(text(column, top + 136, words.group, 20, 20, columnRoom), text(column, top + 172, entry.device, 30, 14, columnRoom));
    const wideRoom = LABEL - 24;
    const place = [entry.port ? words.port + ' ' + entry.port : '', entry.address ? words.address + ' ' + entry.address : ''].filter(Boolean).join(' · ');
    if (place) items.push(text(left + 12, top + 296, place, 52, 20, wideRoom));
    const where = [entry.node, entry.device, entry.address].filter(Boolean).join(' / ');
    if (where) items.push(text(left + 12, top + 350, where, 24, 14, wideRoom));
    if (qr) items.push(text(left + 12, top + 384, slotCode(entry.node, entry.device, entry.address), 20, 10, wideRoom));
    return items;
  }

  // Faint cut marks at the border of a sheet, where the columns and the row meet it: 1 dot wide, 3 mm long, never across a label.
  function cutMarks() {
    const mark = (x, y, width, height) => ({ tag: 'rect', attributes: { x, y, width, height, fill: INK, 'shape-rendering': 'crispEdges' } });
    const out = [];
    for (let column = 1; column < COLUMNS; column++) out.push(mark(column * LABEL, 0, 1, 24), mark(column * LABEL, SHEET_H - 24, 1, 24));
    out.push(mark(0, LABEL, 24, 1), mark(SHEET_W - 24, LABEL, 24, 1));
    return out;
  }

  // Every sheet: `copies` labels of each entry, the first one at `start` (1 to 6, left to right then the row below) so that a sheet already begun is used up. `draw` makes the items of
  // one label (labelItems for batteries, slotItems for slots): the two kinds are never mixed on a sheet, the page makes the sheets of one kind at a time.
  function sheets(entries, copies, start, words, draw) {
    const make = draw || labelItems;
    const queue = [];
    for (const entry of entries) for (let c = 0; c < copies; c++) queue.push(entry);
    const out = [];
    let position = Math.min(PER_SHEET, Math.max(1, start)) - 1;
    for (const entry of queue) {
      const page = Math.floor(position / PER_SHEET), cell = position % PER_SHEET;
      while (out.length <= page) out.push({ items: cutMarks(), labels: 0 });
      out[page].items.push(...make(entry, (cell % COLUMNS) * LABEL, Math.floor(cell / COLUMNS) * LABEL, words));
      out[page].labels++;
      position++;
    }
    return out;
  }

  // The sheets of slot stickers: a page of their own, never sharing a sheet with battery labels.
  const slotSheets = (entries, copies, start, words) => sheets(entries, copies, start, words, slotItems);

  const result = { PREFIX, MAX_FIELD, codeFits, batteryCode, decodeBatteryCode, SLOT_PREFIX, slotFits, slotCode, decodeSlotCode, slotItems, slotSheets, BLOCKS_M, ALIGNMENT, capacity, dataCodewords, rsDivisor, rsRemainder, formatBits, versionBits, codewordsOf,
    encodeQr, penalty, DOTS_PER_MM, SHEET_W, SHEET_H, LABEL, PER_SHEET, QR_BOX, QUIET, MIN_MODULE, INK, qrItem, labelItems, cutMarks, sheets };
  return Object.freeze(result);
})();

if (typeof module === 'object' && module.exports) module.exports = LABELS;
