// Automated logic & Worker verification suite for RED SEA GAUNTLET.

import assert from 'node:assert/strict';
import {
  CAPTAIN_UPGRADES,
  PIRATE_UPGRADES,
  getUpgradeCost,
  computeCaptainStats,
  computePirateStats
} from '../src/data/upgrades.js';
import { CAPTAIN_CONTRACTS, PIRATE_CONTRACTS } from '../src/data/contracts.js';
import {
  createNewCareer,
  purchaseUpgrade,
  repairHull,
  recordMissionOutcome,
  saveToSlot,
  loadFromSlot,
  listSaveSlots,
  serializeCareerJson,
  parseCareerJson
} from '../src/state/career.js';

// 1. Verify Captain career starting state & upgrades
const cap = createNewCareer('captain', 'Capt. Test');
assert.equal(cap.cash, 15000);
assert.equal(cap.upgrades.turrets, 1);
assert.equal(CAPTAIN_UPGRADES.length, 8);
assert.equal(CAPTAIN_CONTRACTS.length, 4);

const buyWire = purchaseUpgrade(cap, 'barbedWire');
assert.equal(buyWire.ok, true);
assert.equal(cap.upgrades.barbedWire, 1);
assert.equal(cap.cash, 15000 - 3500);

assert.equal(cap.upgrades.waterCannon, 1);
assert.equal(computeCaptainStats(cap.upgrades).flareCharges, 2);
const buyWater = purchaseUpgrade(cap, 'waterCannon');
assert.equal(buyWater.ok, true);
assert.equal(cap.upgrades.waterCannon, 2);

const capStats = computeCaptainStats(cap.upgrades);
assert.ok(capStats.wireBoardSlow > 0);
assert.ok(capStats.waterForce > 0);

// 2. Verify Captain mission payout, hull damage, and repair
recordMissionOutcome(cap, {
  victory: true,
  contractName: CAPTAIN_CONTRACTS[0].name,
  totalPayout: 16500,
  remainingHp: 140,
  skiffsDefeated: 3
});
assert.equal(cap.missionsCompleted, 1);
assert.equal(cap.skiffsRepelled, 3);
assert.equal(cap.hullHp, 140);

const rep = repairHull(cap);
assert.equal(rep.ok, true);
assert.equal(cap.hullHp, cap.maxHp);

// 3. Verify Pirate career starting state, upgrades, and raid capture
const pir = createNewCareer('pirate', 'Cmdr. Test');
assert.equal(pir.cash, 8000);
assert.equal(PIRATE_UPGRADES.length, 6);
assert.equal(PIRATE_CONTRACTS.length, 4);

const buyRpg = purchaseUpgrade(pir, 'rpg');
assert.equal(buyRpg.ok, true);
assert.equal(pir.upgrades.rpg, 1);
const pirStats = computePirateStats(pir.upgrades);
assert.equal(pirStats.rpgSalvo, 1);

recordMissionOutcome(pir, {
  victory: true,
  contractName: PIRATE_CONTRACTS[0].name,
  totalPayout: 17500,
  remainingHp: 80
});
assert.equal(pir.shipsCaptured, 1);
assert.ok(pir.cash > 20000);

// 4. Verify 3 Save Slots + Auto-Save + JSON Export/Import roundtrip
assert.equal(saveToSlot(1, cap), true);
assert.equal(saveToSlot(2, pir), true);
const loaded1 = loadFromSlot(1);
assert.equal(loaded1.role, 'captain');
assert.equal(loaded1.upgrades.barbedWire, 1);

const listing = listSaveSlots();
assert.ok(listing.autosave);
assert.ok(listing.slots[0].summary);
assert.ok(listing.slots[1].summary);
assert.equal(listing.slots[2].summary, null);

const exported = serializeCareerJson(cap);
const imported = parseCareerJson(exported);
assert.equal(imported.commanderName, 'Capt. Test');
assert.equal(imported.upgrades.waterCannon, 2);

// 5. Verify upgrade cost caps
for (const def of [...CAPTAIN_UPGRADES, ...PIRATE_UPGRADES]) {
  assert.equal(getUpgradeCost(def, def.maxLevel), null);
}

// 6. Verify built Cloudflare Worker serves HTML and JS assets with HTTP 200
const workerMod = await import('../dist/worker.js');
const worker = workerMod.default;
const resRoot = await worker.fetch(new Request('https://example.com/'));
assert.equal(resRoot.status, 200);
assert.match(resRoot.headers.get('Content-Type') || '', /text\/html/);
const html = await resRoot.text();
assert.match(html, /RED SEA GAUNTLET/);

const jsMatch = html.match(/assets\/[^"']+\.js/);
assert.ok(jsMatch, 'Expected bundled JS asset reference in index.html');
const resJs = await worker.fetch(new Request('https://example.com/' + jsMatch[0]));
assert.equal(resJs.status, 200);
assert.match(resJs.headers.get('Content-Type') || '', /javascript/);

const modelNames = [
  'cargo-ship.glb',
  'pirate-skiff.glb',
  'turret-50cal.glb',
  'water-cannon.glb',
  'port-crane.glb'
];
for (const name of modelNames) {
  const resModel = await worker.fetch(new Request('https://example.com/models/' + name));
  assert.equal(resModel.status, 200, name + ' must be served');
  assert.equal(resModel.headers.get('Content-Type'), 'model/gltf-binary');
  const buf = Buffer.from(await resModel.arrayBuffer());
  assert.equal(buf.subarray(0, 4).toString('utf8'), 'glTF', name + ' must be a binary glTF');
  assert.ok(buf.length > 1000, name + ' must contain mesh data');
}


// 7. Wave director schedules span the voyage and escalate by route
for (const c of CAPTAIN_CONTRACTS) {
  assert.ok(Array.isArray(c.waveSchedule) && c.waveSchedule.length === c.totalWaves, c.id + ' wave count');
  assert.ok(c.waveSchedule[0].at <= 0.06, c.id + ' opening wave');
  assert.ok(c.waveSchedule[c.waveSchedule.length - 1].at >= 0.75, c.id + ' late wave past 75%');
  for (let i = 1; i < c.waveSchedule.length; i++) {
    assert.ok(c.waveSchedule[i].at > c.waveSchedule[i - 1].at, c.id + ' waves increase');
  }
}
assert.equal(CAPTAIN_CONTRACTS[0].waveSchedule.length, 3);
assert.equal(CAPTAIN_CONTRACTS[1].waveSchedule.length, 4);
assert.equal(CAPTAIN_CONTRACTS[2].waveSchedule.length, 5);
assert.equal(CAPTAIN_CONTRACTS[3].waveSchedule.length, 6);
const route1Units = CAPTAIN_CONTRACTS[0].waveSchedule.flatMap((w) => w.units);
const route4Units = CAPTAIN_CONTRACTS[3].waveSchedule.flatMap((w) => w.units);
assert.ok(route4Units.length > route1Units.length, 'Route 4 spawns more enemies');
assert.ok(route4Units.includes('rpg') && route4Units.includes('heavy'), 'Route 4 includes RPG gunboats and heavy skiffs');
assert.ok(CAPTAIN_CONTRACTS[3].enemyRpgDamage > CAPTAIN_CONTRACTS[0].enemyRpgDamage);
assert.ok(CAPTAIN_CONTRACTS[3].boardingRate > CAPTAIN_CONTRACTS[0].boardingRate);
assert.ok((PIRATE_CONTRACTS[2].escortCount || 0) >= 2);
assert.ok((PIRATE_CONTRACTS[3].escortCount || 0) >= 2);

console.log('ALL LOGIC & WORKER VERIFICATION CHECKS PASSED!');
