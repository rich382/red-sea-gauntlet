// Headless Chrome CDP verification against the live Cloudflare deployment.
import { spawn } from 'node:child_process';
import fs from 'node:fs';

const URL = process.argv[2] || 'https://red-sea-gauntlet.richmcnamara.workers.dev';
const PORT = 9229;

const chrome = spawn('/usr/bin/google-chrome', [
  '--headless=new',
  '--no-sandbox',
  '--disable-gpu-sandbox',
  '--use-gl=angle',
  '--use-angle=swiftshader',
  '--enable-webgl',
  '--ignore-gpu-blocklist',
  '--window-size=1280,720',
  '--remote-debugging-port=' + PORT,
  'about:blank'
], { stdio: 'ignore' });

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function waitForCdp() {
  for (let i = 0; i < 40; i++) {
    try {
      const res = await fetch('http://127.0.0.1:' + PORT + '/json/list');
      const list = await res.json();
      const page = list.find((t) => t.type === 'page');
      if (page && page.webSocketDebuggerUrl) return page.webSocketDebuggerUrl;
    } catch {}
    await sleep(250);
  }
  throw new Error('Chrome CDP did not start in time');
}

const wsUrl = await waitForCdp();
const ws = new WebSocket(wsUrl);
await new Promise((resolve, reject) => {
  ws.addEventListener('open', resolve, { once: true });
  ws.addEventListener('error', reject, { once: true });
});

let nextId = 1;
const pending = new Map();
const consoleErrors = [];
const pageErrors = [];

ws.addEventListener('message', (ev) => {
  const msg = JSON.parse(ev.data);
  if (msg.id && pending.has(msg.id)) {
    const { resolve, reject } = pending.get(msg.id);
    pending.delete(msg.id);
    if (msg.error) reject(new Error(msg.error.message));
    else resolve(msg.result);
  } else if (msg.method === 'Runtime.exceptionThrown') {
    pageErrors.push(msg.params.exceptionDetails?.text || 'Exception');
  } else if (msg.method === 'Runtime.consoleAPICalled' && msg.params.type === 'error') {
    consoleErrors.push(msg.params.args.map((a) => a.value || a.description).join(' '));
  }
});

function cdp(method, params = {}) {
  const id = nextId++;
  return new Promise((resolve, reject) => {
    pending.set(id, { resolve, reject });
    ws.send(JSON.stringify({ id, method, params }));
  });
}

async function evalJs(expression) {
  const res = await cdp('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
  if (res.exceptionDetails) throw new Error('Eval error: ' + JSON.stringify(res.exceptionDetails));
  return res.result?.value;
}

async function snap(filename) {
  const shot = await cdp('Page.captureScreenshot', { format: 'png' });
  fs.writeFileSync('/workspace/red-sea-gauntlet/screenshots/' + filename, Buffer.from(shot.data, 'base64'));
}

try {
  await cdp('Page.enable');
  await cdp('Runtime.enable');
  await cdp('Emulation.setDeviceMetricsOverride', { width: 1280, height: 720, deviceScaleFactor: 1, mobile: false });

  await cdp('Network.enable');
  await cdp('Network.setCacheDisabled', { cacheDisabled: true });
  await cdp('Page.navigate', { url: URL });
  for (let i = 0; i < 120; i++) {
    await sleep(500);
    try {
      if (await evalJs("Boolean(window.__RSG && document.getElementById('btn-new-captain'))")) break;
    } catch {}
  }
  await sleep(1500);

  const titleCheck = await evalJs(`({
    title: document.title,
    canvasW: document.getElementById('game-canvas')?.width,
    canvasH: document.getElementById('game-canvas')?.height,
    titleVisible: !document.getElementById('screen-title').classList.contains('hidden')
  })`);
  console.log('1. Title screen:', JSON.stringify(titleCheck));
  await snap('01-title.png');

  // Start Captain Career
  await evalJs(`document.getElementById('btn-new-captain').click()`);
  await sleep(1400);
  const capCashBefore = await evalJs(`document.getElementById('hub-cash').textContent`);
  // Buy Barbed Wire + Water Cannon
  await evalJs(`document.querySelector('button[data-upg="barbedWire"]').click(); document.querySelector('button[data-upg="waterCannon"]').click();`);
  await sleep(1200);
  const capCashAfter = await evalJs(`document.getElementById('hub-cash').textContent`);
  console.log('2. Captain Armory cash:', capCashBefore, '->', capCashAfter);
  await snap('02-captain-armory.png');

  // Launch Captain Voyage (Gulf of Aden Sunset)
  await evalJs(`document.querySelector('button[data-contract="aden_corridor"]').click()`);
  await sleep(2600);
  const capHud = await evalJs(`({
    mode: window.__RSG?.getState()?.mode,
    hp: document.getElementById('hud-hp-text').textContent,
    dist: document.getElementById('hud-dist-text').textContent,
    extra: document.getElementById('hud-extra-stat').textContent
  })`);
  console.log('3. Captain Voyage HUD:', JSON.stringify(capHud));
  await snap('03-captain-voyage.png');

  const capReport = await evalJs('window.__RSG.inspectHulls()');
  console.log('Captain hull topology:', JSON.stringify(capReport));
  for (const [view, file] of [['stern','05-cargo-stern-closeup.png'], ['side','06-cargo-side-closeup.png'], ['bow','07-cargo-bow-closeup.png']]) {
    await evalJs('window.__RSG.closeup(' + JSON.stringify(view) + ')');
    await sleep(500);
    await snap(file);
  }
  await evalJs("document.getElementById('screen-hud').style.visibility = ''");

  // Return to Title and test Pirate Career
  await evalJs(`document.getElementById('btn-hud-pause').click(); document.getElementById('btn-retreat').click(); document.getElementById('btn-back-title').click();`);
  await sleep(800);
  await evalJs(`document.getElementById('btn-new-pirate').click()`);
  await sleep(1200);
  await evalJs(`document.querySelector('button[data-upg="rpg"]').click()`);
  await sleep(600);
  await evalJs(`document.querySelector('button[data-contract="container_feeder"]').click()`);
  await sleep(2600);
  const pirHud = await evalJs(`({
    mode: window.__RSG?.getState()?.mode,
    hp: document.getElementById('hud-hp-text').textContent,
    targetHp: document.getElementById('hud-target-hp-text').textContent,
    meterLabel: document.getElementById('hud-meter-label').textContent,
    rpg: document.getElementById('ab-secondary').textContent
  })`);
  console.log('4. Pirate Raid HUD:', JSON.stringify(pirHud));
  await snap('04-pirate-raid.png');

  const pirReport = await evalJs('window.__RSG.inspectHulls()');
  console.log('Pirate hull topology:', JSON.stringify(pirReport));
  await evalJs("window.__RSG.closeup('skiff')");
  await sleep(500);
  await snap('08-skiff-stern-closeup.png');

  const bad = [...capReport, ...pirReport].filter(r => r.openEdges || r.inconsistentEdges || r.volume <= 0);
  if (!capReport.length || !pirReport.length || bad.length) throw new Error('Hull topology check failed: ' + JSON.stringify(bad));

  console.log('Console errors:', consoleErrors.length, consoleErrors);
  console.log('Page errors:', pageErrors.length, pageErrors);
  if (consoleErrors.length || pageErrors.length) process.exitCode = 1;
} finally {
  ws.close();
  chrome.kill();
}
