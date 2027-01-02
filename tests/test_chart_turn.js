// ARMOR-NODE-SOLAR-HMI host tests - a chart of the web page: a slow answer of the range that was left never paints over the one asked last. Run with node by tests/check_panel.py.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
'use strict';

const fs = require('fs');
const path = require('path');

const app = fs.readFileSync(path.join(__dirname, '..', 'panel', 'app.js'), 'utf8').replace(/\r\n/g, '\n');
const from = app.indexOf('async function readChart(');
const source = app.slice(from, app.indexOf('\n}\n', from) + 2);
const waiting = [];
const api = (url) => new Promise((resolve) => waiting.push({ url, resolve }));
const readChart = new Function('api', 'window', source + '\nreturn readChart;')(api, { setTimeout });

(async () => {
  const chart = { node: 'n', device: 'd', minutes: 60, data: null, asked: 0 };
  const first = readChart(chart, () => {});
  chart.minutes = 1440;
  const second = readChart(chart, () => {});
  waiting[1].resolve({ status: 200, data: { state: 'ready', minutes: 1440 } });
  await second;
  waiting[0].resolve({ status: 200, data: { state: 'ready', minutes: 60 } });
  await first;
  if (!chart.data || chart.data.minutes !== 1440) {
    console.log('CHART_TURN=FAIL the answer of the old range is shown');
    process.exit(1);
  }
  console.log('CHART_TURN=PASS');
})();
