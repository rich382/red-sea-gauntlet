// Career persistence: 3 manual save slots + auto-save in localStorage,
// plus full JSON Export / Import support.

import {
  CAPTAIN_UPGRADES,
  PIRATE_UPGRADES,
  getUpgradesForRole,
  getUpgradeCost,
  computeCaptainStats,
  computePirateStats
} from '../data/upgrades.js';
import { getRankTitle } from '../data/vessels.js';

const STORAGE_PREFIX = 'red_sea_gauntlet_v1_';
const AUTOSAVE_KEY = STORAGE_PREFIX + 'autosave';
const SLOT_KEY = (slot) => STORAGE_PREFIX + 'slot_' + slot;

function getStorage() {
  if (typeof globalThis !== 'undefined' && globalThis.localStorage) {
    return globalThis.localStorage;
  }
  // Fallback in-memory store for headless Node logic verification
  if (!globalThis.__rsgMemStore) {
    const map = new Map();
    globalThis.__rsgMemStore = {
      getItem: (k) => (map.has(k) ? map.get(k) : null),
      setItem: (k, v) => map.set(k, String(v)),
      removeItem: (k) => map.delete(k)
    };
  }
  return globalThis.__rsgMemStore;
}

export function createNewCareer(role = 'captain', commanderName = '') {
  const isPirate = role === 'pirate';
  const defs = isPirate ? PIRATE_UPGRADES : CAPTAIN_UPGRADES;
  const upgrades = {};
  for (const d of defs) {
    upgrades[d.id] = d.startLevel || 0;
  }
  const stats = isPirate ? computePirateStats(upgrades) : computeCaptainStats(upgrades);
  return {
    version: 1,
    role: isPirate ? 'pirate' : 'captain',
    commanderName: commanderName.trim() || (isPirate ? 'Commander Abdi' : 'Capt. Vance'),
    cash: isPirate ? 8000 : 15000,
    totalEarnings: 0,
    missionsCompleted: 0,
    missionsFailed: 0,
    skiffsRepelled: 0,
    shipsCaptured: 0,
    hullHp: stats.maxHp,
    maxHp: stats.maxHp,
    upgrades,
    log: [
      {
        at: new Date().toISOString(),
        text: isPirate
          ? 'Launched Pirate Career out of Bosaso with $8,000 and an open skiff.'
          : 'Commissioned Merchant Captain career with $15,000 and a coastal freighter.'
      }
    ],
    updatedAt: new Date().toISOString()
  };
}

export function getCareerMaxHp(career) {
  const stats = career.role === 'pirate'
    ? computePirateStats(career.upgrades)
    : computeCaptainStats(career.upgrades);
  return stats.maxHp;
}

export function getRepairCost(career) {
  const maxHp = getCareerMaxHp(career);
  const missing = Math.max(0, Math.ceil(maxHp - career.hullHp));
  const rate = career.role === 'pirate' ? 25 : 40;
  return missing * rate;
}

export function repairHull(career) {
  const maxHp = getCareerMaxHp(career);
  const cost = getRepairCost(career);
  if (cost <= 0) return { ok: false, reason: 'Hull already at 100%' };
  if (career.cash < cost) {
    // Partial repair if player has some cash
    const rate = career.role === 'pirate' ? 25 : 40;
    const hpAffordable = Math.floor(career.cash / rate);
    if (hpAffordable <= 0) return { ok: false, reason: 'Insufficient funds for repair' };
    const spent = hpAffordable * rate;
    career.cash -= spent;
    career.hullHp = Math.min(maxHp, career.hullHp + hpAffordable);
    career.maxHp = maxHp;
    career.updatedAt = new Date().toISOString();
    autoSaveCareer(career);
    return { ok: true, spent, partial: true };
  }
  career.cash -= cost;
  career.hullHp = maxHp;
  career.maxHp = maxHp;
  career.updatedAt = new Date().toISOString();
  autoSaveCareer(career);
  return { ok: true, spent: cost, partial: false };
}

export function purchaseUpgrade(career, upgradeId) {
  const defs = getUpgradesForRole(career.role);
  const def = defs.find((d) => d.id === upgradeId);
  if (!def) return { ok: false, reason: 'Unknown upgrade' };
  const currentLvl = career.upgrades[upgradeId] || 0;
  const cost = getUpgradeCost(def, currentLvl);
  if (cost === null) return { ok: false, reason: 'Already at max level' };
  if (career.cash < cost) return { ok: false, reason: 'Insufficient funds' };

  const prevMaxHp = getCareerMaxHp(career);
  career.cash -= cost;
  career.upgrades[upgradeId] = currentLvl + 1;
  const newMaxHp = getCareerMaxHp(career);
  career.maxHp = newMaxHp;
  if (newMaxHp > prevMaxHp) {
    career.hullHp += (newMaxHp - prevMaxHp);
  }
  career.log.unshift({
    at: new Date().toISOString(),
    text: `Upgraded ${def.name} to Lv.${currentLvl + 1} ($${cost.toLocaleString()}).`
  });
  if (career.log.length > 25) career.log.length = 25;
  career.updatedAt = new Date().toISOString();
  autoSaveCareer(career);
  return { ok: true, newLevel: currentLvl + 1, cost };
}

export function recordMissionOutcome(career, outcome) {
  const maxHp = getCareerMaxHp(career);
  career.maxHp = maxHp;
  if (outcome.victory) {
    career.missionsCompleted += 1;
    career.cash += outcome.totalPayout;
    career.totalEarnings += outcome.totalPayout;
    career.hullHp = Math.max(15, Math.min(maxHp, Math.round(outcome.remainingHp)));
    if (career.role === 'captain') {
      career.skiffsRepelled += outcome.skiffsDefeated || 0;
    } else {
      career.shipsCaptured += 1;
    }
    career.log.unshift({
      at: new Date().toISOString(),
      text: `SUCCESS: ${outcome.contractName} (+$${outcome.totalPayout.toLocaleString()}).`
    });
  } else {
    career.missionsFailed += 1;
    // Salvage / insurance recovery keeps career playable
    const salvage = career.role === 'pirate' ? 2000 : 3500;
    career.cash += salvage;
    career.hullHp = Math.round(maxHp * 0.55);
    career.log.unshift({
      at: new Date().toISOString(),
      text: `FAILED: ${outcome.contractName} (${outcome.reason}). Recovered +$${salvage.toLocaleString()} salvage.`
    });
  }
  if (career.log.length > 25) career.log.length = 25;
  career.updatedAt = new Date().toISOString();
  autoSaveCareer(career);
}

export function autoSaveCareer(career) {
  try {
    getStorage().setItem(AUTOSAVE_KEY, JSON.stringify(career));
    return true;
  } catch {
    return false;
  }
}

export function loadAutoSave() {
  return readCareerKey(AUTOSAVE_KEY);
}

export function saveToSlot(slotNumber, career) {
  if (slotNumber < 1 || slotNumber > 3) return false;
  try {
    const payload = { ...career, updatedAt: new Date().toISOString() };
    getStorage().setItem(SLOT_KEY(slotNumber), JSON.stringify(payload));
    return true;
  } catch {
    return false;
  }
}

export function loadFromSlot(slotNumber) {
  if (slotNumber < 1 || slotNumber > 3) return null;
  return readCareerKey(SLOT_KEY(slotNumber));
}

export function deleteSlot(slotNumber) {
  if (slotNumber < 1 || slotNumber > 3) return false;
  getStorage().removeItem(SLOT_KEY(slotNumber));
  return true;
}

export function listSaveSlots() {
  const auto = loadAutoSave();
  const slots = [1, 2, 3].map((n) => {
    const data = loadFromSlot(n);
    return { slot: n, data, summary: data ? summarizeCareer(data) : null };
  });
  return {
    autosave: auto ? { data: auto, summary: summarizeCareer(auto) } : null,
    slots
  };
}

export function summarizeCareer(career) {
  return {
    role: career.role,
    commanderName: career.commanderName,
    rank: getRankTitle(career.role, career.totalEarnings || 0),
    cash: career.cash,
    missionsCompleted: career.missionsCompleted,
    updatedAt: career.updatedAt
  };
}

export function serializeCareerJson(career) {
  return JSON.stringify(career, null, 2);
}

export function parseCareerJson(jsonText) {
  const parsed = JSON.parse(jsonText);
  if (!parsed || (parsed.role !== 'captain' && parsed.role !== 'pirate')) {
    throw new Error('Invalid career save: missing valid role');
  }
  if (typeof parsed.cash !== 'number' || typeof parsed.upgrades !== 'object') {
    throw new Error('Invalid career save: missing cash or upgrades');
  }
  const base = createNewCareer(parsed.role, parsed.commanderName || '');
  const merged = {
    ...base,
    ...parsed,
    upgrades: { ...base.upgrades, ...parsed.upgrades },
    log: Array.isArray(parsed.log) ? parsed.log.slice(0, 25) : base.log
  };
  merged.maxHp = getCareerMaxHp(merged);
  merged.hullHp = Math.max(1, Math.min(merged.maxHp, Number(parsed.hullHp) || merged.maxHp));
  return merged;
}

function readCareerKey(key) {
  try {
    const raw = getStorage().getItem(key);
    if (!raw) return null;
    return parseCareerJson(raw);
  } catch {
    return null;
  }
}
