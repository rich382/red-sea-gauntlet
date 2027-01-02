// Entry point: wires UI screens, Career Save/Load, SoundEngine, and 3D GameEngine.

import { getUpgradesForRole, getUpgradeCost } from './data/upgrades.js';
import { getContractsForRole } from './data/contracts.js';
import { getRankTitle } from './data/vessels.js';
import {
  createNewCareer,
  getCareerMaxHp,
  getRepairCost,
  repairHull,
  purchaseUpgrade,
  recordMissionOutcome,
  autoSaveCareer,
  loadAutoSave,
  saveToSlot,
  loadFromSlot,
  deleteSlot,
  listSaveSlots,
  serializeCareerJson,
  parseCareerJson
} from './state/career.js';
import { SoundEngine } from './audio/soundEngine.js';
import { GameEngine } from './game/engine.js';
import { preloadVesselModels } from './game/models.js';

const $ = (id) => document.getElementById(id);

let currentCareer = null;
const sound = new SoundEngine();

await preloadVesselModels();

const engine = new GameEngine(
  $('game-canvas'),
  $('radar-canvas'),
  sound,
  {
    onHudUpdate: updateHud,
    onMissionEnd: handleMissionEnd,
    onPauseChange: (paused) => {
      $('modal-pause').classList.toggle('hidden', !paused);
    },
    onMuteChange: syncMuteLabels,
    onHitFeedback: showHitFeedback,
    onCallout: showCallout,
    onOverlayUpdate: renderOverlayBars
  }
);

let calloutTimer = null;
function showCallout(text, tone = 'info') {
  const el = $('hud-callout');
  if (!el) return;
  el.textContent = text;
  el.className = 'hud-callout ' + tone;
  if (calloutTimer) clearTimeout(calloutTimer);
  calloutTimer = setTimeout(() => el.classList.add('hidden'), 2400);
}

let hitmarkerTimer = null;
function showHitFeedback({ x, y, damage, isKill, isRpg }) {
  const hm = $('hitmarker');
  if (hm) {
    hm.style.left = x + 'px';
    hm.style.top = y + 'px';
    hm.className = 'hitmarker show' + (isKill ? ' kill' : '');
    if (hitmarkerTimer) clearTimeout(hitmarkerTimer);
    hitmarkerTimer = setTimeout(() => hm.classList.remove('show'), 140);
  }
  const wrap = $('damage-popups');
  if (wrap) {
    const pop = document.createElement('div');
    pop.className = 'dmg-popup' + (isKill ? ' kill' : isRpg ? ' rpg' : '');
    pop.textContent = isKill ? ('-' + damage + ' SUNK!') : ('-' + damage);
    pop.style.left = (x + (Math.random() - 0.5) * 16) + 'px';
    pop.style.top = (y - 8) + 'px';
    wrap.appendChild(pop);
    setTimeout(() => pop.remove(), 760);
  }
}

function renderOverlayBars(bars) {
  const wrap = $('skiff-bars');
  if (!wrap) return;
  if (!bars || bars.length === 0) {
    if (wrap.childElementCount > 0) wrap.innerHTML = '';
    return;
  }
  while (wrap.childElementCount > bars.length) wrap.lastElementChild.remove();
  while (wrap.childElementCount < bars.length) {
    const el = document.createElement('div');
    el.className = 'skiff-hp-wrap';
    el.innerHTML = '<div class="skiff-hp-fill"></div>';
    wrap.appendChild(el);
  }
  for (let i = 0; i < bars.length; i++) {
    const b = bars[i];
    const el = wrap.children[i];
    el.className = 'skiff-hp-wrap' + (b.large ? ' large' : '') + (b.locked ? ' locked' : '');
    el.style.left = b.x + 'px';
    el.style.top = b.y + 'px';
    el.firstElementChild.style.width = Math.max(0, Math.min(100, (b.hp / Math.max(1, b.maxHp)) * 100)) + '%';
  }
}

function syncMuteLabels(muted) {
  const txt = muted ? 'Audio: OFF (M)' : 'Audio: ON (M)';
  $('btn-mute-title').textContent = txt;
  $('btn-mute-hub').textContent = muted ? 'Audio: OFF' : 'Audio: ON';
  $('btn-hud-mute').textContent = muted ? 'Unmute (M)' : 'Mute (M)';
}

function showScreen(name) {
  $('screen-title').classList.toggle('hidden', name !== 'title');
  $('screen-hub').classList.toggle('hidden', name !== 'hub');
  $('screen-hud').classList.toggle('hidden', name !== 'hud');
  $('modal-pause').classList.add('hidden');
  $('modal-outcome').classList.add('hidden');
}

function refreshTitleContinue() {
  const auto = loadAutoSave();
  const btn = $('btn-continue-auto');
  if (auto) {
    btn.classList.remove('hidden');
    btn.textContent = `Continue ${auto.role === 'pirate' ? 'Pirate' : 'Captain'} Auto-Save ($${auto.cash.toLocaleString()})`;
  } else {
    btn.classList.add('hidden');
  }
}

function openHub(career) {
  currentCareer = career;
  autoSaveCareer(currentCareer);
  showScreen('hub');
  engine.showPortPreview(currentCareer);
  renderHub();
}

function renderHub() {
  if (!currentCareer) return;
  const isPirate = currentCareer.role === 'pirate';
  const badge = $('hub-role-badge');
  badge.textContent = isPirate ? 'PIRATE COMMANDER' : 'SHIP CAPTAIN';
  badge.className = 'pill' + (isPirate ? ' pirate' : '');

  $('hub-commander').textContent = currentCareer.commanderName;
  $('hub-rank').textContent = getRankTitle(currentCareer.role, currentCareer.totalEarnings || 0);
  $('hub-cash').textContent = `$${currentCareer.cash.toLocaleString()}`;

  const maxHp = getCareerMaxHp(currentCareer);
  currentCareer.maxHp = maxHp;
  $('hub-hull-text').textContent = `${Math.round(currentCareer.hullHp)} / ${maxHp}`;
  $('hub-missions').textContent = String(currentCareer.missionsCompleted);

  const repairCost = getRepairCost(currentCareer);
  const repBtn = $('btn-repair-hull');
  if (repairCost > 0) {
    repBtn.disabled = currentCareer.cash < (isPirate ? 25 : 40);
    repBtn.textContent = `Repair ($${repairCost.toLocaleString()})`;
  } else {
    repBtn.disabled = true;
    repBtn.textContent = '100% Intact';
  }

  $('armory-heading').textContent = isPirate ? 'Pirate Hideout & Black Market' : 'Port Armory & Shipyard';
  $('contracts-heading').textContent = isPirate ? 'Target Vessels (Ransom Raids)' : 'Voyage Contracts';

  // Render Upgrades
  const upgWrap = $('upgrades-list');
  upgWrap.innerHTML = '';
  const defs = getUpgradesForRole(currentCareer.role);
  for (const def of defs) {
    const lvl = currentCareer.upgrades[def.id] || 0;
    const cost = getUpgradeCost(def, lvl);
    const card = document.createElement('div');
    card.className = 'upg-card';

    const pipsHtml = Array.from({ length: def.maxLevel }, (_, idx) =>
      `<span class="pip ${idx < lvl ? 'filled' : ''}"></span>`
    ).join('');

    card.innerHTML = `
      <div class="upg-top">
        <span class="upg-name">${def.name}</span>
        <span class="upg-cat">${def.category}</span>
      </div>
      <div class="pips">${pipsHtml}</div>
      <div class="upg-desc">${def.description}</div>
      <div class="upg-stat">Current: ${def.statSummary(lvl)}</div>
      <button class="btn btn-sm ${cost !== null ? 'btn-primary' : 'btn-ghost'}" data-upg="${def.id}" ${cost === null || currentCareer.cash < cost ? 'disabled' : ''}>
        ${cost === null ? 'MAX LEVEL' : `Upgrade Lv.${lvl + 1} — $${cost.toLocaleString()}`}
      </button>
    `;
    upgWrap.appendChild(card);
  }

  upgWrap.querySelectorAll('button[data-upg]').forEach((btn) => {
    btn.addEventListener('click', () => {
      sound.init();
      const res = purchaseUpgrade(currentCareer, btn.dataset.upg);
      if (res.ok) {
        engine.showPortPreview(currentCareer);
        renderHub();
      }
    });
  });

  // Render Contracts
  const conWrap = $('contracts-list');
  conWrap.innerHTML = '';
  const contracts = getContractsForRole(currentCareer.role);
  for (const c of contracts) {
    const payout = isPirate ? c.ransomPayout : c.basePayout;
    const dist = isPirate ? c.escapeDistance : c.distance;
    const row = document.createElement('div');
    row.className = 'contract-card';
    row.innerHTML = `
      <div class="contract-info">
        <h4>${c.name}</h4>
        <div class="contract-meta">
          <span class="threat-${c.threat}">THREAT: ${c.threat}</span>
          <span>• ${c.weatherLabel}</span>
          <span>• ${dist}m</span>
          <span style="color:#34d399;font-weight:800">• $${payout.toLocaleString()}</span>
        </div>
        <div class="contract-desc">${c.description}</div>
      </div>
      <button class="btn btn-sm ${isPirate ? 'btn-amber' : 'btn-primary'}" data-contract="${c.id}">
        ${isPirate ? 'Launch Raid' : 'Set Sail'}
      </button>
    `;
    conWrap.appendChild(row);
  }

  conWrap.querySelectorAll('button[data-contract]').forEach((btn) => {
    btn.addEventListener('click', () => {
      const c = contracts.find((x) => x.id === btn.dataset.contract);
      if (!c) return;
      showScreen('hud');
      if (isPirate) {
        $('hud-target-block').classList.remove('hidden');
        $('hud-dist-label').textContent = 'TARGET ESCAPE DIST';
        $('ab-primary').textContent = 'Bow HMG / AKs';
        $('btn-ab-tertiary').classList.add('hidden');
        engine.startPirateMission(currentCareer, c);
      } else {
        $('hud-target-block').classList.add('hidden');
        $('hud-dist-label').textContent = 'DISTANCE TO PORT';
        $('ab-primary').textContent = '.50 Cal Turrets';
        $('btn-ab-tertiary').classList.remove('hidden');
        engine.startCaptainMission(currentCareer, c);
      }
    });
  });

  // Career Log
  const logEl = $('career-log');
  logEl.innerHTML = '';
  for (const item of (currentCareer.log || []).slice(0, 10)) {
    const li = document.createElement('li');
    li.textContent = '• ' + item.text;
    logEl.appendChild(li);
  }
}

function updateHud(data) {
  $('hud-hp-text').textContent = `${data.hp} / ${data.maxHp}`;
  $('hud-hp-bar').style.width = `${Math.max(0, Math.min(100, (data.hp / data.maxHp) * 100))}%`;
  $('hud-speed').textContent = `${data.speedKts} kts`;

  $('hud-dist-text').textContent = `${data.distanceRemaining} m`;
  const prog = Math.max(0, Math.min(100, ((data.totalDistance - data.distanceRemaining) / data.totalDistance) * 100));
  $('hud-dist-bar').style.width = `${prog}%`;

  $('hud-meter-label').textContent = data.meterLabel;
  $('hud-meter-text').textContent = `${data.meterValue}%`;
  $('hud-meter-bar').style.width = `${data.meterValue}%`;
  $('hud-meter-bar').className = 'bar-fill ' + (data.role === 'pirate' ? 'hp' : 'danger');

  const priBtn = $('btn-ab-primary');
  const secBtn = $('btn-ab-secondary');
  const terBtn = $('btn-ab-tertiary');
  if (priBtn) priBtn.classList.toggle('firing', !!data.firingPrimary);

  if (data.role === 'captain') {
    $('hud-extra-stat').textContent = `WAVE ${Math.max(1, data.waveIndex || 1)}/${data.totalWaves || 1} • SKIFFS: ${data.activeThreats} (REPELLED: ${data.skiffsDefeated})`;
    const wActive = data.waterActiveTimer > 0.05;
    const wCd = data.waterCooldown > 0.1;
    $('ab-secondary').textContent = wActive
      ? `Water Cannon FIRING (${data.waterActiveTimer.toFixed(1)}s)`
      : wCd
        ? `Water Cannon (${data.waterCooldown.toFixed(1)}s)`
        : `Water Cannon Lv.${data.waterLevel}`;
    if (secBtn) {
      secBtn.classList.toggle('firing', wActive);
      secBtn.classList.toggle('cooldown', !wActive && wCd);
      secBtn.classList.remove('empty');
    }
    const cdSec = $('cd-secondary');
    if (cdSec) {
      const pct = wActive ? 100 : wCd ? Math.min(100, (data.waterCooldown / Math.max(0.1, data.waterCooldownMax)) * 100) : 0;
      cdSec.style.width = `${pct}%`;
    }

    const fActive = data.flareActiveTimer > 0.05;
    const fCd = data.flareCooldown > 0.1;
    $('ab-tertiary').textContent = fActive
      ? `FLARES ACTIVE (${data.flareCharges})`
      : fCd
        ? `Flares (${data.flareCooldown.toFixed(1)}s)`
        : `Flares (${data.flareCharges})`;
    if (terBtn) {
      terBtn.classList.toggle('firing', fActive);
      terBtn.classList.toggle('cooldown', !fActive && fCd);
      terBtn.classList.toggle('empty', data.flareCharges <= 0 && !fActive);
    }
    const cdTer = $('cd-tertiary');
    if (cdTer) {
      const pct = fActive ? 100 : fCd ? Math.min(100, (data.flareCooldown / Math.max(0.1, data.flareCooldownMax)) * 100) : 0;
      cdTer.style.width = `${pct}%`;
    }
  } else {
    $('hud-target-hp-text').textContent = `${data.targetHp} / ${data.targetMaxHp}`;
    $('hud-target-hp-bar').style.width = `${Math.max(0, Math.min(100, (data.targetHp / data.targetMaxHp) * 100))}%`;
    $('hud-extra-stat').textContent = `DIST: ${data.distToTarget}m • WINGMEN: ${data.wingmenAlive}`;
    const rCd = data.rpgCooldown > 0.1;
    $('ab-secondary').textContent = data.rpgLevel <= 0
      ? 'RPG-7 (Not Owned)'
      : rCd
        ? `RPG-7 (${data.rpgCooldown.toFixed(1)}s)`
        : `RPG-7 READY (x${data.rpgLevel})`;
    if (secBtn) {
      secBtn.classList.remove('firing');
      secBtn.classList.toggle('cooldown', data.rpgLevel > 0 && rCd);
      secBtn.classList.toggle('empty', data.rpgLevel <= 0);
    }
    const cdSec = $('cd-secondary');
    if (cdSec) {
      const pct = data.rpgLevel > 0 && rCd ? Math.min(100, (data.rpgCooldown / Math.max(0.1, data.rpgCooldownMax)) * 100) : 0;
      cdSec.style.width = `${pct}%`;
    }
  }
}

function handleMissionEnd(outcome) {
  recordMissionOutcome(currentCareer, outcome);
  const badge = $('outcome-badge');
  badge.textContent = outcome.victory ? 'MISSION SUCCESS' : 'MISSION FAILED';
  badge.className = 'pill ' + (outcome.victory ? '' : 'danger');

  $('outcome-title').textContent = outcome.victory
    ? (currentCareer.role === 'pirate' ? 'Vessel Captured — Ransom Collected!' : 'Reached Port Safely!')
    : 'Voyage Lost';
  $('outcome-subtitle').textContent = outcome.victory
    ? outcome.contractName
    : `${outcome.contractName} — ${outcome.reason}`;

  const bd = $('outcome-breakdown');
  if (outcome.victory) {
    bd.innerHTML = `
      <div class="breakdown-row"><span>Base Contract / Ransom</span><span>$${outcome.basePayout.toLocaleString()}</span></div>
      <div class="breakdown-row"><span>${outcome.bonusA.label}</span><span>+$${outcome.bonusA.amount.toLocaleString()}</span></div>
      <div class="breakdown-row"><span>${outcome.bonusB.label}</span><span>+$${outcome.bonusB.amount.toLocaleString()}</span></div>
      <div class="breakdown-row total"><span>Total Payout</span><span>+$${outcome.totalPayout.toLocaleString()}</span></div>
    `;
  } else {
    const salvage = currentCareer.role === 'pirate' ? 2000 : 3500;
    bd.innerHTML = `
      <div class="breakdown-row"><span>Hull Recovery</span><span>55% Integrity</span></div>
      <div class="breakdown-row total"><span>Insurance / Salvage Credit</span><span>+$${salvage.toLocaleString()}</span></div>
    `;
  }

  $('modal-outcome').classList.remove('hidden');
}

// === SAVE / LOAD MODAL ===
function openSavesModal() {
  renderSavesModal();
  $('modal-saves').classList.remove('hidden');
}

function showSaveToast(msg) {
  const el = $('save-toast');
  el.textContent = msg;
  el.classList.remove('hidden');
  setTimeout(() => el.classList.add('hidden'), 2600);
}

function renderSavesModal() {
  const { autosave, slots } = listSaveSlots();
  const wrap = $('saves-list');
  wrap.innerHTML = '';

  const autoRow = document.createElement('div');
  autoRow.className = 'save-row';
  autoRow.innerHTML = autosave
    ? `
      <div>
        <div class="save-title">Auto-Save — ${autosave.summary.commanderName} (${autosave.summary.role.toUpperCase()})</div>
        <div class="save-meta">${autosave.summary.rank} • $${autosave.summary.cash.toLocaleString()} • ${autosave.summary.missionsCompleted} completed</div>
      </div>
      <div class="save-btns">
        <button class="btn btn-xs btn-primary" data-load-auto="1">Load</button>
      </div>
    `
    : `<div><div class="save-title">Auto-Save</div><div class="save-meta">Empty</div></div>`;
  wrap.appendChild(autoRow);

  for (const s of slots) {
    const row = document.createElement('div');
    row.className = 'save-row';
    row.innerHTML = `
      <div>
        <div class="save-title">Slot ${s.slot} ${s.summary ? `— ${s.summary.commanderName} (${s.summary.role.toUpperCase()})` : '(Empty)'}</div>
        <div class="save-meta">${s.summary ? `${s.summary.rank} • $${s.summary.cash.toLocaleString()} • ${s.summary.missionsCompleted} completed` : 'No career saved in this slot'}</div>
      </div>
      <div class="save-btns">
        ${currentCareer ? `<button class="btn btn-xs btn-amber" data-save-slot="${s.slot}">Save</button>` : ''}
        ${s.summary ? `<button class="btn btn-xs btn-primary" data-load-slot="${s.slot}">Load</button>` : ''}
        ${s.summary ? `<button class="btn btn-xs btn-ghost" data-del-slot="${s.slot}">Delete</button>` : ''}
      </div>
    `;
    wrap.appendChild(row);
  }

  wrap.querySelectorAll('[data-load-auto]').forEach((b) => {
    b.addEventListener('click', () => {
      const data = loadAutoSave();
      if (data) {
        $('modal-saves').classList.add('hidden');
        openHub(data);
      }
    });
  });
  wrap.querySelectorAll('[data-save-slot]').forEach((b) => {
    b.addEventListener('click', () => {
      const slot = Number(b.dataset.saveSlot);
      if (currentCareer && saveToSlot(slot, currentCareer)) {
        renderSavesModal();
        showSaveToast(`Saved career to Slot ${slot}.`);
      }
    });
  });
  wrap.querySelectorAll('[data-load-slot]').forEach((b) => {
    b.addEventListener('click', () => {
      const data = loadFromSlot(Number(b.dataset.loadSlot));
      if (data) {
        $('modal-saves').classList.add('hidden');
        openHub(data);
      }
    });
  });
  wrap.querySelectorAll('[data-del-slot]').forEach((b) => {
    b.addEventListener('click', () => {
      deleteSlot(Number(b.dataset.delSlot));
      renderSavesModal();
      showSaveToast('Slot cleared.');
    });
  });

  $('btn-export-save').disabled = !currentCareer;
}

// === EVENT WIRING ===
$('btn-new-captain').addEventListener('click', () => {
  sound.init();
  openHub(createNewCareer('captain', 'Capt. Vance'));
});

$('btn-new-pirate').addEventListener('click', () => {
  sound.init();
  openHub(createNewCareer('pirate', 'Commander Abdi'));
});

$('btn-continue-auto').addEventListener('click', () => {
  sound.init();
  const auto = loadAutoSave();
  if (auto) openHub(auto);
});

$('btn-repair-hull').addEventListener('click', () => {
  if (!currentCareer) return;
  const res = repairHull(currentCareer);
  if (res.ok) renderHub();
});

$('btn-back-title').addEventListener('click', () => {
  refreshTitleContinue();
  showScreen('title');
  engine._setupMenuShowcase();
});

$('btn-open-saves-title').addEventListener('click', openSavesModal);
$('btn-open-saves-hub').addEventListener('click', openSavesModal);
$('btn-close-saves').addEventListener('click', () => $('modal-saves').classList.add('hidden'));

$('btn-export-save').addEventListener('click', () => {
  if (!currentCareer) return;
  const blob = new Blob([serializeCareerJson(currentCareer)], { type: 'application/json' });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = `red-sea-gauntlet-${currentCareer.role}-save.json`;
  a.click();
  URL.revokeObjectURL(url);
  showSaveToast('Exported career save JSON.');
});

$('input-import-save').addEventListener('change', async (e) => {
  const file = e.target.files?.[0];
  if (!file) return;
  try {
    const text = await file.text();
    const imported = parseCareerJson(text);
    $('modal-saves').classList.add('hidden');
    openHub(imported);
  } catch (err) {
    showSaveToast('Import failed: ' + err.message);
  }
  e.target.value = '';
});

const toggleAudio = () => {
  sound.init();
  syncMuteLabels(sound.toggleMute());
};
$('btn-mute-title').addEventListener('click', toggleAudio);
$('btn-mute-hub').addEventListener('click', toggleAudio);
$('btn-hud-mute').addEventListener('click', toggleAudio);

$('btn-hud-pause').addEventListener('click', () => engine.setPaused(!engine.paused));
$('btn-resume').addEventListener('click', () => engine.setPaused(false));
$('btn-retreat').addEventListener('click', () => {
  engine.setPaused(false);
  openHub(currentCareer);
});

$('btn-outcome-continue').addEventListener('click', () => {
  $('modal-outcome').classList.add('hidden');
  openHub(currentCareer);
});

const priEl = $('btn-ab-primary');
if (priEl) {
  priEl.addEventListener('mousedown', (e) => {
    e.stopPropagation();
    engine.mouseDown = true;
    engine.triggerPrimaryBurst();
  });
  priEl.addEventListener('click', (e) => {
    e.stopPropagation();
    engine.triggerPrimaryBurst();
  });
}

$('btn-ab-secondary').addEventListener('click', (e) => {
  e.stopPropagation();
  if (engine.mode === 'captain') engine.triggerWaterCannon();
  else if (engine.mode === 'pirate') engine.triggerPirateRpg();
});

$('btn-ab-tertiary').addEventListener('click', (e) => {
  e.stopPropagation();
  if (engine.mode === 'captain') engine.triggerFlares();
});

// Expose lightweight debug hook for automated verification
window.__RSG = {
  renderFrame: () => {
    engine.holdRender = true;
    engine.composer.render();
    const gl = engine.renderer.getContext();
    gl.finish();
    engine.holdRender = false;
    return !gl.isContextLost();
  },
  resetViewport: () => {
    const w = window.innerWidth;
    const h = window.innerHeight;
    engine.renderer.setSize(w, h, false);
    engine.composer.setSize(w, h);
    engine.camera.aspect = w / Math.max(1, h);
    engine.camera.updateProjectionMatrix();
    engine.composer.render();
    engine.renderer.getContext().finish();
    return [engine.renderer.domElement.width, engine.renderer.domElement.height];
  },
  getState: () => ({ mode: engine.mode, career: currentCareer }),
  debugBootBand: () => {
    const root = engine.mission?.ship?.model?.root;
    if (!root) return null;
    const hits = [];
    root.traverse((obj) => {
      if (obj.name === 'boot_top_band' || obj.material?.name === 'boot_top') {
        obj.updateMatrixWorld(true);
        const p = obj.getWorldPosition(new obj.position.constructor());
        obj.geometry?.computeBoundingBox?.();
        const bb = obj.geometry?.boundingBox;
        const corners = [];
        if (bb) {
          for (const x of [bb.min.x, bb.max.x]) {
            for (const y of [bb.min.y, bb.max.y]) {
              for (const z of [bb.min.z, bb.max.z]) {
                const c = obj.position.clone().set(x, y, z);
                obj.localToWorld(c);
                corners.push(c);
              }
            }
          }
        }
        const ys = corners.map((c) => c.y);
        const zs = corners.map((c) => c.z);
        const sternYs = [];
        const pos = obj.geometry?.attributes?.position;
        if (pos) {
          for (let i = 0; i < pos.count; i++) {
            if (pos.getZ(i) < -18.4) {
              const c = obj.position.clone().set(pos.getX(i), pos.getY(i), pos.getZ(i));
              obj.localToWorld(c);
              sternYs.push(Number(c.y.toFixed(3)));
            }
          }
        }
        hits.push({
          name: obj.name,
          visible: obj.visible,
          type: obj.type,
          mat: obj.material?.name,
          side: obj.material?.side,
          color: obj.material?.color?.getHexString?.(),
          map: Boolean(obj.material?.map),
          world: [p.x, p.y, p.z].map((n) => Number(n.toFixed(3))),
          worldY: ys.length ? [Math.min(...ys), Math.max(...ys)].map((n) => Number(n.toFixed(3))) : null,
          worldZ: zs.length ? [Math.min(...zs), Math.max(...zs)].map((n) => Number(n.toFixed(3))) : null,
          sternYs,
          parent: obj.parent?.name
        });
      }
    });
    const cam = engine.camera.position;
    return { hits, cam: [cam.x, cam.y, cam.z].map((n) => Number(n.toFixed(2))), ship: root.position.toArray().map((n) => Number(n.toFixed(2))) };
  },
  debugSetVoyageProgress: (progress) => {
    const mission = engine.mission;
    if (!mission || mission.role !== 'captain') return false;
    mission.ship.pos.z = mission.contract.distance * Math.max(0, Math.min(0.98, progress));
    engine._updateWaveDirector(0);
    return true;
  },
  debugClearSkiffs: () => {
    const mission = engine.mission;
    if (!mission || mission.role !== 'captain') return false;
    for (const sk of mission.skiffs) engine.missionEntities.remove(sk.model.root);
    mission.skiffs.length = 0;
    return true;
  },
  getCombatState: () => {
    const m = engine.mission;
    if (!m) return null;
    if (m.role === 'captain') {
      return {
        role: 'captain',
        shipPos: m.ship.pos.toArray(),
        shipHp: m.ship.hp,
        skiffsDefeated: m.skiffsDefeated,
        waveIndex: m.waveIndex,
        totalWaves: (m.contract.waveSchedule || []).length,
        voyageProgress: Number((m.ship.pos.z / m.contract.distance).toFixed(3)),
        waveLog: (m.waveLog || []).map((w) => ({ ...w })),
        harasserPacks: m.harasserPacks || 0,
        clearTimer: m.clearTimer,
        ended: !!m.ended,
        paused: !!engine.paused,
        contractId: m.contract.id,
        threatLevel: m.contract.threatLevel,
        boardingProgress: m.boardingProgress,
        waterActiveTimer: m.ship.waterActiveTimer,
        waterCooldown: m.ship.waterCooldown,
        flareCharges: m.ship.flareCharges,
        flareActiveTimer: m.ship.flareActiveTimer,
        flareCooldown: m.ship.flareCooldown,
        activeFlares: engine.fx.flares.length,
        activeProjectiles: engine.fx.projectiles.length,
        activeParticles: engine.fx.particles.length,
        locked: !!engine.lockedTarget,
        counters: { ...m.statsCounters },
        skiffs: m.skiffs.map((sk, idx) => {
          const worldCenter = sk.pos.clone().setY(sk.model.root.position.y + 1.35);
          const screen = engine.projectToScreen(worldCenter);
          return {
            idx,
            type: sk.type || 'raider',
            hp: sk.hp,
            maxHp: sk.maxHp,
            dist: Number(sk.pos.distanceTo(m.ship.pos).toFixed(1)),
            pos: sk.pos.toArray(),
            screen
          };
        })
      };
    }
    const tCenter = m.target.pos.clone().setY(m.target.model.root.position.y + 3.6);
    return {
      role: 'pirate',
      playerPos: m.player.pos.toArray(),
      playerHeading: m.player.heading,
      playerHp: m.player.hp,
      targetPos: m.target.pos.toArray(),
      targetHp: m.target.hp,
      targetMaxHp: m.target.maxHp,
      distToTarget: Number(m.player.pos.distanceTo(m.target.pos).toFixed(1)),
      captureProgress: m.captureProgress,
      escorts: (m.escorts || []).length,
      escortCalled: !!m.escortCalled,
      contractId: m.contract.id,
      rpgCooldown: m.player.rpgCooldown,
      activeProjectiles: engine.fx.projectiles.length,
      locked: !!engine.lockedTarget,
      counters: { ...m.statsCounters },
      targetScreen: engine.projectToScreen(tCenter)
    };
  },
  // Used by browser verification to inspect hull geometry and close-up views.
  inspectHulls: () => {
    const report = [];
    engine.scene.traverse((obj) => {
      const hullNamed = obj.name.includes('hull-continuous')
        || (obj.parent && obj.parent.name && obj.parent.name.includes('hull-continuous'));
      if (!obj.isMesh || !obj.visible || !hullNamed) return;
      let hidden = false;
      obj.traverseAncestors((parent) => { if (!parent.visible) hidden = true; });
      if (hidden) return;
      const pos = obj.geometry.attributes.position;
      const idx = obj.geometry.index
        ? obj.geometry.index.array
        : Array.from({ length: pos.count }, (_, i) => i);
      const ids = new Map();
      const vertexId = (i) => {
        const key = [pos.getX(i), pos.getY(i), pos.getZ(i)].map(n => n.toFixed(4)).join(',');
        if (!ids.has(key)) ids.set(key, ids.size);
        return ids.get(key);
      };
      const edges = new Map();
      let volume = 0;
      for (let k = 0; k < idx.length; k += 3) {
        const tri = [idx[k], idx[k + 1], idx[k + 2]];
        const a = tri.map(i => [pos.getX(i), pos.getY(i), pos.getZ(i)]);
        volume += (
          a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) +
          a[0][1] * (a[1][2] * a[2][0] - a[1][0] * a[2][2]) +
          a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0])
        ) / 6;
        for (let j = 0; j < 3; j++) {
          const p = vertexId(tri[j]), q = vertexId(tri[(j + 1) % 3]);
          const key = p < q ? p + ':' + q : q + ':' + p;
          const entry = edges.get(key) || { count: 0, direction: 0 };
          entry.count++;
          entry.direction += p < q ? 1 : -1;
          edges.set(key, entry);
        }
      }
      let openEdges = 0, inconsistentEdges = 0;
      for (const e of edges.values()) {
        if (e.count !== 2) openEdges++;
        else if (e.direction !== 0) inconsistentEdges++;
      }
      report.push({ name: obj.name, edges: edges.size, openEdges, inconsistentEdges, volume: Number(volume.toFixed(2)) });
    });
    return report;
  },
  closeup: (view = 'stern') => {
    engine.paused = true;
    const m = engine.mission;
    if (!m) return false;
    const vessel = view === 'skiff' ? m.player.model.root
      : (m.role === 'captain' ? m.ship.model.root : m.target.model.root);
    vessel.updateMatrixWorld(true);
    const offset = view === 'skiff' ? [7.5, 5.2, -10.5]
      : view === 'side' ? [34, 7.2, 2]
      : view === 'bow' ? [26, 11.5, 50]
      : view === 'stern-on' ? [0.2, 3.8, -28]
      : [18, 4.8, -32];
    const target = view === 'skiff' ? [0, 0.9, -0.4]
      : view === 'side' ? [0, 2.2, 0]
      : view === 'bow' ? [0, 2.4, 17]
      : view === 'stern-on' ? [0, 0.55, -18.4]
      : [0, 1.4, -16];
    const p = vessel.position.clone();
    const cam = engine.camera.position.clone();
    cam.set(offset[0], offset[1], offset[2]);
    vessel.localToWorld(cam);
    p.set(target[0], target[1], target[2]);
    vessel.localToWorld(p);
    engine.camera.position.copy(cam);
    engine.camera.fov = 48;
    engine.camera.updateProjectionMatrix();
    engine.camera.lookAt(p);
    engine.camera.updateMatrixWorld(true);
    engine.sky.update(engine.time, engine.camera.position);
    if (engine.ocean) engine.ocean.update(engine.time, vessel.position.x, vessel.position.z);
    const hud = document.getElementById('screen-hud');
    hud.style.visibility = 'hidden';
    if (engine.aimReticle) engine.aimReticle.visible = false;
    if (engine.lockRing) engine.lockRing.visible = false;
    engine.composer.render();
    engine.composer.render();
    return true;
  },
  capturePng: () => {
    engine.holdRender = true;
    engine.composer.render();
    const gl = engine.renderer.getContext();
    gl.finish();
    const url = engine.renderer.domElement.toDataURL('image/png');
    engine.holdRender = false;
    return url;
  }
};

refreshTitleContinue();
syncMuteLabels(false);
