// Headless Chrome CDP verification against the live Cloudflare deployment.
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const URL = process.argv[2] || 'https://red-sea-gauntlet.richmcnamara.workers.dev';
const PORT = 9229;
const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const SHOT_DIR = path.join(ROOT, 'screenshots');
fs.mkdirSync(SHOT_DIR, { recursive: true });
const CHROME = process.env.CHROME_PATH || (process.platform === 'win32'
  ? 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe'
  : '/usr/bin/google-chrome');

const chrome = spawn(CHROME, [
  '--headless=new',
  '--no-sandbox',
  '--ignore-gpu-blocklist',
  '--enable-webgl',
  '--enable-gpu-rasterization',
  '--use-gl=angle',
  ...(process.platform === 'win32'
    ? ['--use-angle=d3d11']
    : process.platform === 'linux'
      ? ['--use-angle=swiftshader', '--enable-unsafe-swiftshader']
      : []),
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

async function blackFractionOfPng(base64) {
  return evalJs('(async () => {' +
    'const img = new Image(); img.src = ' + JSON.stringify('data:image/png;base64,' + base64) + ';' +
    'await img.decode();' +
    'const c = document.createElement("canvas"); c.width = img.width; c.height = img.height;' +
    'const ctx = c.getContext("2d"); ctx.drawImage(img, 0, 0);' +
    'const d = ctx.getImageData(0, 0, c.width, c.height).data;' +
    'let black = 0, total = 0;' +
    'for (let y = 0; y < c.height; y += 8) for (let x = 0; x < c.width; x += 8) {' +
    'const i = (y * c.width + x) * 4; total++;' +
    'if (d[i] < 5 && d[i+1] < 5 && d[i+2] < 5) black++; }' +
    'return black / total; })()');
}

async function snap(filename) {
  const closeup = /^(05|05b|06|07|08)-/.test(filename);
  const checkBlack = /^(03|04|05|05b|06|07|08)-/.test(filename);
  let base64 = null;
  let blackFraction = 1;
  for (let attempt = 0; attempt < 8; attempt++) {
    if (attempt > 0) {
      await evalJs('window.__RSG && window.__RSG.resetViewport && window.__RSG.resetViewport()');
      await sleep(200);
    }
    if (closeup) {
      const dataUrl = await evalJs(`(async () => {
        if (window.__RSG?.renderFrame) window.__RSG.renderFrame();
        await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
        if (window.__RSG?.capturePng) return window.__RSG.capturePng();
        return null;
      })()`);
      if (dataUrl && dataUrl.startsWith('data:image/png;base64,')) {
        base64 = dataUrl.slice('data:image/png;base64,'.length);
      }
    }
    if (!base64 || !closeup) {
      await evalJs('window.__RSG && window.__RSG.renderFrame && window.__RSG.renderFrame()');
      const shot = await cdp('Page.captureScreenshot', { format: 'png', fromSurface: true });
      base64 = shot.data;
    }
    fs.writeFileSync(path.join(SHOT_DIR, filename), Buffer.from(base64, 'base64'));
    if (!checkBlack) return;
    blackFraction = await blackFractionOfPng(base64);
    console.log(filename, 'black pixel fraction:', blackFraction.toFixed(4));
    // Fail on the first bad frame so a retry cannot hide intermittent flicker.
    if (blackFraction >= 0.01) {
      throw new Error(filename + ' contains a black rendering artifact (' + (blackFraction * 100).toFixed(2) + '%)');
    }
    return;
  }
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
  for (const [view, file] of [['stern','05-cargo-stern-closeup.png'], ['stern-on','05b-cargo-stern-on.png'], ['side','06-cargo-side-closeup.png'], ['bow','07-cargo-bow-closeup.png']]) {
    await evalJs('window.__RSG.closeup(' + JSON.stringify(view) + ')');
    await sleep(900);
    await evalJs('window.__RSG.renderFrame()');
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
