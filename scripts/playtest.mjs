// End-to-end interactive gameplay playtest in headless Chrome (Captain + Pirate modes).
import { spawn } from 'node:child_process';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const URL = process.argv[2] || 'http://127.0.0.1:4175/';
const PORT = 9231;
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
  '--use-angle=d3d11',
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

async function keyDown(code, key) {
  await cdp('Input.dispatchKeyEvent', { type: 'keyDown', code, key: key || code });
}
async function keyUp(code, key) {
  await cdp('Input.dispatchKeyEvent', { type: 'keyUp', code, key: key || code });
}
async function tapKey(code, key, holdMs = 80) {
  await keyDown(code, key);
  await sleep(holdMs);
  await keyUp(code, key);
}
async function mouseMove(x, y) {
  await cdp('Input.dispatchMouseEvent', { type: 'mouseMoved', x: Math.round(x), y: Math.round(y) });
}
async function mouseDown(x, y, button = 'left') {
  await cdp('Input.dispatchMouseEvent', {
    type: 'mousePressed',
    x: Math.round(x),
    y: Math.round(y),
    button,
    buttons: button === 'right' ? 2 : 1,
    clickCount: 1
  });
}
async function mouseUp(x, y, button = 'left') {
  await cdp('Input.dispatchMouseEvent', {
    type: 'mouseReleased',
    x: Math.round(x),
    y: Math.round(y),
    button,
    buttons: 0,
    clickCount: 1
  });
}

async function snap(filename) {
  await evalJs(`(async () => {
    const canvas = document.getElementById('game-canvas');
    const gl = canvas && (canvas.getContext('webgl2') || canvas.getContext('webgl'));
    if (window.__RSG?.renderFrame) window.__RSG.renderFrame();
    if (gl) gl.finish();
    await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
    if (gl) gl.finish();
  })()`);
  const shot = await cdp('Page.captureScreenshot', { format: 'png', fromSurface: true });
  fs.writeFileSync(path.join(SHOT_DIR, filename), Buffer.from(shot.data, 'base64'));
  const blackFraction = await evalJs('(async () => {' +
    'const img = new Image(); img.src = ' + JSON.stringify('data:image/png;base64,' + shot.data) + ';' +
    'await img.decode();' +
    'const c = document.createElement("canvas"); c.width = img.width; c.height = img.height;' +
    'const ctx = c.getContext("2d"); ctx.drawImage(img, 0, 0);' +
    'const d = ctx.getImageData(0, 0, c.width, c.height).data;' +
    'let black = 0, total = 0;' +
    'for (let y = 0; y < c.height; y += 8) for (let x = 0; x < c.width; x += 8) {' +
    'const i = (y * c.width + x) * 4; total++;' +
    'if (d[i] < 5 && d[i+1] < 5 && d[i+2] < 5) black++; }' +
    'return black / total; })()');
  if (blackFraction > 0.20) throw new Error(filename + ' black artifact: ' + blackFraction);
  console.log('Captured', filename, '(black fraction:', blackFraction.toFixed(4) + ')');
}

try {
  await cdp('Page.enable');
  await cdp('Runtime.enable');
  await cdp('Network.enable');
  await cdp('Network.setCacheDisabled', { cacheDisabled: true });
  await cdp('Emulation.setDeviceMetricsOverride', { width: 1280, height: 720, deviceScaleFactor: 1, mobile: false });

  await cdp('Page.navigate', { url: URL });
  for (let i = 0; i < 120; i++) {
    await sleep(400);
    try {
      if (await evalJs("Boolean(window.__RSG && document.getElementById('btn-new-captain'))")) break;
    } catch {}
  }
  await sleep(600);

  // ==========================
  // PART 1: CAPTAIN MODE PLAYTEST
  // ==========================
  console.log('\n--- CAPTAIN MODE PLAYTEST ---');
  await evalJs("document.getElementById('btn-new-captain').click()");
  await sleep(800);
  // Launch coastal_run WITHOUT buying water cannon or flares — proving both work immediately!
  await evalJs('document.querySelector("button[data-contract=coastal_run]").click()');
  await sleep(1600);

  let state = await evalJs('window.__RSG.getCombatState()');
  assert.equal(state.role, 'captain');
  assert.equal(state.flareCharges, 2, 'Captain should start with 2 starter emergency flares');
  console.log('Initial Captain state:', { skiffs: state.skiffs.length, flareCharges: state.flareCharges });

  // 1A. Track and shoot a skiff with .50 cal turret (holding LMB) until at least 1 skiff is sunk!
  let shotCaptured = false;
  let sawProjectiles = false;
  let sawHpDrop = false;
  const startTime = Date.now();
  let lmbDown = false;
  let lastX = 640, lastY = 360;

  while (Date.now() - startTime < 35000) {
    state = await evalJs('window.__RSG.getCombatState()');
    if (state.activeProjectiles > 0) sawProjectiles = true;
    const vis = state.skiffs
      .filter((s) => s.screen.visible && s.screen.x > 60 && s.screen.x < 1220 && s.screen.y > 60 && s.screen.y < 640)
      .sort((a, b) => (a.hp - b.hp) || (a.dist - b.dist));

    if (vis.length > 0) {
      const target = vis[0];
      if (target.hp < target.maxHp) sawHpDrop = true;
      lastX = target.screen.x;
      lastY = target.screen.y;
      await mouseMove(lastX, lastY);
      if (!lmbDown) {
        await mouseDown(lastX, lastY, 'left');
        lmbDown = true;
      }
      if (!shotCaptured && state.counters.hits > 0 && state.activeProjectiles > 0) {
        await snap('09-captain-turret-firing.png');
        shotCaptured = true;
      }
    }
    if (state.skiffsDefeated >= 1 && shotCaptured) break;
    await sleep(180);
  }
  if (lmbDown) await mouseUp(lastX, lastY, 'left');

  state = await evalJs('window.__RSG.getCombatState()');
  console.log('Captain Turret Results:', {
    shotsFired: state.counters.shotsFired,
    hits: state.counters.hits,
    skiffsDefeated: state.skiffsDefeated,
    sawProjectiles,
    sawHpDrop
  });
  assert.ok(state.counters.shotsFired >= 3, 'Expected turret shots fired');
  assert.ok(sawProjectiles, 'Expected live 3D projectiles');
  assert.ok(state.counters.hits >= 3, 'Expected turret hits on skiff');
  assert.ok(state.skiffsDefeated >= 1, 'Expected at least 1 skiff destroyed');
  if (!shotCaptured) await snap('09-captain-turret-firing.png');

  // 1B. Test Water Cannon (Q) AND Flares (F) together!
  const beforeFlares = state.flareCharges;
  await tapKey('KeyQ', 'q');
  await sleep(220);
  await tapKey('KeyF', 'f');
  await sleep(450);

  const afterQF = await evalJs('window.__RSG.getCombatState()');
  console.log('After Q (Water Cannon) + F (Flares):', {
    waterActiveTimer: afterQF.waterActiveTimer,
    waterCooldown: afterQF.waterCooldown,
    waterCannonUses: afterQF.counters.waterCannonUses,
    flareCharges: afterQF.flareCharges,
    activeFlares: afterQF.activeFlares,
    flareActiveTimer: afterQF.flareActiveTimer,
    activeParticles: afterQF.activeParticles
  });
  assert.ok(afterQF.counters.waterCannonUses >= 1, 'Water cannon must activate on Q');
  assert.ok(afterQF.waterActiveTimer > 0, 'Water cannon active timer must be running');
  assert.ok(afterQF.waterCooldown > 0, 'Water cannon cooldown must start');
  assert.equal(afterQF.flareCharges, beforeFlares - 1, 'Flares must decrement by 1');
  assert.ok(afterQF.activeFlares >= 4, '3D flare entities must spawn');
  assert.ok(afterQF.flareActiveTimer > 0, 'Flare active timer must engage');

  await snap('10-captain-water-cannon-flares.png');

  // 1C. Wait for Water Cannon cooldown and verify Right-Click (RMB) also fires Water Cannon!
  for (let i = 0; i < 240; i++) {
    const st = await evalJs('window.__RSG.getCombatState()');
    if (st.waterCooldown <= 0.05 && st.waterActiveTimer <= 0.05) break;
    await sleep(300);
  }
  await mouseDown(640, 360, 'right');
  await sleep(120);
  await mouseUp(640, 360, 'right');
  await sleep(400);
  let rmbCheck = await evalJs('window.__RSG.getCombatState()');
  if (rmbCheck.counters.waterCannonUses < 2) {
    await sleep(2500);
    await mouseDown(700, 340, 'right');
    await sleep(160);
    await mouseUp(700, 340, 'right');
    await sleep(400);
  }
  const afterRmb = await evalJs('window.__RSG.getCombatState()');
  console.log('After RMB Water Cannon:', {
    waterCannonUses: afterRmb.counters.waterCannonUses,
    waterActiveTimer: afterRmb.waterActiveTimer
  });
  assert.ok(afterRmb.counters.waterCannonUses >= 2, 'Right-Click must also fire Water Cannon');

  // ==========================
  // PART 2: PIRATE MODE PLAYTEST
  // ==========================
  console.log('\n--- PIRATE MODE PLAYTEST ---');
  await evalJs("document.getElementById('btn-hud-pause').click(); document.getElementById('btn-retreat').click(); document.getElementById('btn-back-title').click();");
  await sleep(700);
  await evalJs("document.getElementById('btn-new-pirate').click()");
  await sleep(800);
  await evalJs('document.querySelector("button[data-upg=rpg]").click()');
  await sleep(400);
  await evalJs('document.querySelector("button[data-contract=container_feeder]").click()');
  await sleep(1500);

  let pState = await evalJs('window.__RSG.getCombatState()');
  assert.equal(pState.role, 'pirate');
  const initialTargetHp = pState.targetHp;
  console.log('Initial Pirate state:', { distToTarget: pState.distToTarget, targetHp: initialTargetHp });

  // Steer toward cargo ship with W + A/D, fire Bow HMG (LMB) and RPG-7 (Q), and close to boarding range!
  await keyDown('KeyW', 'w');
  let rpgFired = false;
  let pirateShotCaptured = false;
  let pLmb = false;
  const pStart = Date.now();
  let steerKey = null;

  while (Date.now() - pStart < 45000) {
    pState = await evalJs('window.__RSG.getCombatState()');
    const dx = pState.targetPos[0] - pState.playerPos[0];
    const dz = pState.targetPos[2] - pState.playerPos[2];
    const desired = Math.atan2(dx, dz);
    let diff = desired - pState.playerHeading;
    while (diff > Math.PI) diff -= Math.PI * 2;
    while (diff < -Math.PI) diff += Math.PI * 2;

    const wantKey = diff > 0.1 ? 'KeyA' : diff < -0.1 ? 'KeyD' : null;
    if (steerKey !== wantKey) {
      if (steerKey) await keyUp(steerKey, steerKey === 'KeyA' ? 'a' : 'd');
      if (wantKey) await keyDown(wantKey, wantKey === 'KeyA' ? 'a' : 'd');
      steerKey = wantKey;
    }

    if (pState.targetScreen.visible) {
      const tx = Math.max(80, Math.min(1200, pState.targetScreen.x));
      const ty = Math.max(80, Math.min(620, pState.targetScreen.y));
      await mouseMove(tx, ty);
      if (!pLmb) {
        await mouseDown(tx, ty, 'left');
        pLmb = true;
      }
      if (!rpgFired && pState.distToTarget < 110) {
        await tapKey('KeyQ', 'q');
        rpgFired = true;
      }
      if (!pirateShotCaptured && rpgFired && pState.targetHp < initialTargetHp) {
        await snap('11-pirate-combat.png');
        pirateShotCaptured = true;
      }
    }

    if (pirateShotCaptured && pState.captureProgress > 5 && pState.targetHp <= initialTargetHp - 40) break;
    await sleep(160);
  }
  if (steerKey) await keyUp(steerKey, steerKey === 'KeyA' ? 'a' : 'd');
  await keyUp('KeyW', 'w');
  if (pLmb) await mouseUp(640, 360, 'left');

  pState = await evalJs('window.__RSG.getCombatState()');
  console.log('Pirate Combat Results:', {
    shotsFired: pState.counters.shotsFired,
    hits: pState.counters.hits,
    rpgsFired: pState.counters.rpgsFired,
    targetHp: pState.targetHp,
    initialTargetHp,
    distToTarget: pState.distToTarget,
    captureProgress: Number(pState.captureProgress.toFixed(1))
  });
  if (!pirateShotCaptured) await snap('11-pirate-combat.png');

  assert.ok(pState.counters.shotsFired >= 5, 'Expected pirate HMG shots fired');
  assert.ok(pState.counters.hits >= 3, 'Expected pirate hits on cargo ship');
  assert.ok(pState.counters.rpgsFired >= 1, 'Expected RPG-7 fired');
  assert.ok(pState.targetHp < initialTargetHp - 35, 'Expected heavy damage dealt to cargo ship');
  assert.ok(pState.captureProgress > 0, 'Expected capture progress to increase alongside cargo ship');


  // ==========================
  // PART 3: WAVE PACING + ROUTE DIFFICULTY
  // ==========================
  console.log('\n--- WAVE PACING PLAYTEST ---');
  await evalJs("document.getElementById('btn-hud-pause').click(); document.getElementById('btn-retreat').click(); document.getElementById('btn-back-title').click();");
  await sleep(700);
  await evalJs("document.getElementById('btn-new-captain').click()");
  await sleep(700);
  await evalJs('document.querySelector("button[data-contract=night_tanker]").click()');
  await sleep(1400);

  const checkpoints = [0.04, 0.22, 0.40, 0.58, 0.74, 0.86];
  const seen = [];
  for (const cp of checkpoints) {
    await evalJs('window.__RSG.debugSetVoyageProgress(' + cp + ')');
    await sleep(350);
    const st = await evalJs('window.__RSG.getCombatState()');
    seen.push({
      checkpoint: cp,
      progress: st.voyageProgress,
      waveIndex: st.waveIndex,
      types: st.skiffs.map((s) => s.type),
      count: st.skiffs.length,
      log: st.waveLog
    });
  }
  const route4 = await evalJs('window.__RSG.getCombatState()');
  console.log('Route 4 checkpoints:', JSON.stringify(seen.map((s) => ({ cp: s.checkpoint, wave: s.waveIndex, count: s.count, types: s.types }))));
  const wavesFired = route4.waveLog.filter((w) => w.kind === 'wave');
  assert.equal(route4.totalWaves, 6, 'Route 4 has 6 waves');
  assert.ok(wavesFired.length >= 6, 'Route 4 should fire all 6 distance waves');
  assert.ok(wavesFired.some((w) => w.progress <= 0.08), 'early wave');
  assert.ok(wavesFired.some((w) => w.progress >= 0.35 && w.progress <= 0.62), 'mid wave');
  assert.ok(wavesFired.some((w) => w.progress >= 0.75), 'late wave past 75%');
  const route4Types = new Set(wavesFired.flatMap((w) => w.types));
  assert.ok(route4Types.has('rpg'), 'Route 4 includes RPG gunboats');
  assert.ok(route4Types.has('heavy'), 'Route 4 includes heavy skiffs');
  const route4Spawned = wavesFired.reduce((n, w) => n + w.types.length, 0);

  // Anti-boredom: clear skiffs and wait ~5.5s; a harasser pack or pulled wave should appear if next wave is far.
  await evalJs('window.__RSG.debugSetVoyageProgress(0.10)');
  await evalJs('window.__RSG.debugClearSkiffs()');
  let afterClear = null;
  for (let i = 0; i < 80; i++) {
    await sleep(1000);
    afterClear = await evalJs('window.__RSG.getCombatState()');
    if (afterClear.skiffs.length > 0 || afterClear.harasserPacks > 0) break;
  }
  console.log('After clear gap:', { skiffs: afterClear.skiffs.length, harassers: afterClear.harasserPacks, waveIndex: afterClear.waveIndex });
  assert.ok(afterClear.skiffs.length > 0 || afterClear.harasserPacks > 0, 'harassers or next wave should refill a cleared gap');

  await evalJs("document.getElementById('btn-hud-pause').click(); document.getElementById('btn-retreat').click(); document.getElementById('btn-back-title').click();");
  await sleep(600);
  await evalJs("document.getElementById('btn-new-captain').click()");
  await sleep(600);
  await evalJs('document.querySelector("button[data-contract=coastal_run]").click()');
  await sleep(1200);
  await evalJs('window.__RSG.debugSetVoyageProgress(0.80)');
  await sleep(400);
  const route1 = await evalJs('window.__RSG.getCombatState()');
  const route1Waves = route1.waveLog.filter((w) => w.kind === 'wave');
  const route1Spawned = route1Waves.reduce((n, w) => n + w.types.length, 0);
  const route1Hp = route1.skiffs.reduce((n, s) => n + s.maxHp, 0) / Math.max(1, route1.skiffs.length);
  const route4Hp = route4.skiffs.reduce((n, s) => n + s.maxHp, 0) / Math.max(1, route4.skiffs.length);
  console.log('Difficulty comparison:', { route1Waves: route1Waves.length, route1Spawned, route1Hp, route4Waves: wavesFired.length, route4Spawned, route4Hp });
  assert.equal(route1.totalWaves, 3);
  assert.ok(route4Spawned > route1Spawned, 'Route 4 spawns more enemies than Route 1');
  assert.ok(route4Hp > route1Hp, 'Route 4 skiffs are tougher');

  console.log('\nConsole errors:', consoleErrors.length, consoleErrors);
  console.log('Page errors:', pageErrors.length, pageErrors);
  assert.equal(consoleErrors.length, 0, 'Expected 0 console errors');
  assert.equal(pageErrors.length, 0, 'Expected 0 page errors');
  console.log('\nALL INTERACTIVE GAMEPLAY PLAYTEST ASSERTIONS PASSED!');
} finally {
  ws.close();
  chrome.kill();
}
