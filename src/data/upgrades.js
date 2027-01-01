// Data-driven upgrade definitions for Captain & Pirate careers.
// Structured cleanly for direct JSON/DataTable import into Unreal Engine 5.

export const CAPTAIN_UPGRADES = [
  {
    id: 'barbedWire',
    name: 'Barbed / Razor Wire',
    category: 'Anti-Boarding',
    maxLevel: 3,
    startLevel: 0,
    costs: [3500, 7500, 14000],
    description: 'Coiled concertina razor wire along the gunwales. Slows & damages pirates attempting to board.',
    statSummary: (lvl) => lvl === 0 ? 'None' : `-${lvl * 25}% board rate, ${lvl * 8} DPS to boarders`,
    visualMount: 'gunwale_wire'
  },
  {
    id: 'waterCannon',
    name: 'High-Pressure Water Cannons',
    category: 'Active Defense (Q / RMB)',
    maxLevel: 3,
    startLevel: 1,
    costs: [0, 6000, 13000],
    description: 'Press Q, Right-Click, or click HUD to blast high-pressure water jets that knock back skiffs & clear boarders.',
    statSummary: (lvl) => `Lv.${lvl} — Push force ${100 + lvl * 45}%, range ${48 + lvl * 12}m`,
    visualMount: 'deck_water_cannons'
  },
  {
    id: 'turrets',
    name: 'Deck-Mounted .50 Cal Turrets',
    category: 'Primary Weapon (LMB / Space)',
    maxLevel: 4,
    startLevel: 1,
    costs: [0, 8500, 16500, 28000],
    description: 'Aim with mouse and fire heavy .50 cal tracers. Higher tiers add extra swiveling deck turrets & faster ROF.',
    statSummary: (lvl) => `${lvl} turret${lvl > 1 ? 's' : ''}, ${(4 + lvl * 1.6).toFixed(1)} rds/s`,
    visualMount: 'deck_turrets'
  },
  {
    id: 'securityTeam',
    name: 'Armed Security Team',
    category: 'Autonomous Defense',
    maxLevel: 3,
    startLevel: 0,
    costs: [7500, 15000, 26000],
    description: 'Private maritime security contractors on deck who automatically track skiffs & repel boarders.',
    statSummary: (lvl) => lvl === 0 ? 'Unarmed Crew' : `${lvl * 2} contractors, auto-fire & anti-board`,
    visualMount: 'security_posts'
  },
  {
    id: 'hullArmor',
    name: 'Reinforced Hull Armor',
    category: 'Survivability',
    maxLevel: 4,
    startLevel: 0,
    costs: [6000, 12500, 22000, 35000],
    description: 'Welded steel armor plating along the waterline and bridge. Raises max HP & reduces RPG/gunfire damage.',
    statSummary: (lvl) => `+${lvl * 45} Max HP, -${lvl * 10}% incoming dmg`,
    visualMount: 'hull_plates'
  },
  {
    id: 'engine',
    name: 'Marine Diesel Overhaul',
    category: 'Propulsion',
    maxLevel: 4,
    startLevel: 0,
    costs: [5500, 11000, 19500, 30000],
    description: 'Upgraded turbochargers and rudder hydraulics. Reach port faster and outmaneuver RPG volleys.',
    statSummary: (lvl) => `+${lvl * 14}% top speed & rudder turn`,
    visualMount: 'funnel_upgrade'
  },
  {
    id: 'lrad',
    name: 'LRAD Acoustic Cannon',
    category: 'Electronic / Area Denial',
    maxLevel: 3,
    startLevel: 0,
    costs: [6500, 13000, 22500],
    description: 'Long-Range Acoustic Device on the bridge wing. Pulses automatically to slow skiffs & disrupt their aim.',
    statSummary: (lvl) => lvl === 0 ? 'Not Installed' : `-${15 + lvl * 10}% skiff speed & accuracy in ${55 + lvl * 15}m`,
    visualMount: 'bridge_lrad'
  },
  {
    id: 'flares',
    name: 'Flare / Chaff Countermeasures',
    category: 'Active Defense (F)',
    maxLevel: 3,
    startLevel: 0,
    costs: [4000, 8500, 15000],
    description: 'Every vessel carries 2 starter emergency flares (press F). Upgrading adds +3/+6/+9 flares, wider RPG deflection & faster reload.',
    statSummary: (lvl) => `${2 + lvl * 3} charges, ${36 + lvl * 12}m RPG deflection, ${(7.5 - lvl * 1.2).toFixed(1)}s CD`,
    visualMount: 'flare_pods'
  }
];

export const PIRATE_UPGRADES = [
  {
    id: 'outboards',
    name: 'Twin Outboard Engines',
    category: 'Propulsion',
    maxLevel: 4,
    startLevel: 1,
    costs: [0, 5000, 11000, 20000],
    description: 'High-horsepower twin outboards for blistering straight-line speed and razor-sharp wave carving.',
    statSummary: (lvl) => `${24 + lvl * 5} kts top speed, agile turn`,
    visualMount: 'outboards'
  },
  {
    id: 'hmg',
    name: 'Mounted HMG / AK Crew',
    category: 'Primary Weapon (LMB / Space)',
    maxLevel: 4,
    startLevel: 1,
    costs: [0, 5500, 12000, 22000],
    description: 'Bow-mounted heavy machine gun & rifle crew to suppress merchant security and shred deck turrets.',
    statSummary: (lvl) => `${(5 + lvl * 1.8).toFixed(1)} rds/s, ${8 + lvl * 4} dmg/hit`,
    visualMount: 'bow_hmg'
  },
  {
    id: 'rpg',
    name: 'RPG-7 Rocket Launcher',
    category: 'Heavy Weapon (Q / RMB)',
    maxLevel: 3,
    startLevel: 0,
    costs: [4500, 10000, 18500],
    description: 'Press Q or Right-Click to fire high-explosive RPG rockets that cripple ship turrets & blast hull plating.',
    statSummary: (lvl) => lvl === 0 ? 'Not Equipped' : `${lvl} rocket${lvl > 1 ? 's' : ''}/salvo, ${45 + lvl * 18} dmg`,
    visualMount: 'rpg_tube'
  },
  {
    id: 'grapples',
    name: 'Grappling Hooks & Ladders',
    category: 'Boarding Gear',
    maxLevel: 3,
    startLevel: 0,
    costs: [3500, 8000, 15000],
    description: 'Bolt cutters, weighted grapples, and aluminum ladders that slice through barbed wire & speed up capture.',
    statSummary: (lvl) => lvl === 0 ? 'Basic Rope' : `+${lvl * 35}% capture speed, -${lvl * 28}% wire dmg`,
    visualMount: 'boarding_ladders'
  },
  {
    id: 'skiffHull',
    name: 'Reinforced Skiff Hull',
    category: 'Survivability',
    maxLevel: 4,
    startLevel: 0,
    costs: [4000, 9000, 16500, 27000],
    description: 'Fiberglass & steel-ribbed gunwales to absorb .50 cal hits and resist water-cannon knockback.',
    statSummary: (lvl) => `+${lvl * 30} Max HP, -${lvl * 15}% knockback`,
    visualMount: 'skiff_ribs'
  },
  {
    id: 'wingmen',
    name: 'Wingman Fast Skiffs',
    category: 'Raiding Pack',
    maxLevel: 3,
    startLevel: 0,
    costs: [6500, 14500, 26000],
    description: 'Hire allied pirate fast boats to flank, draw turret fire, and assist with boarding the target vessel.',
    statSummary: (lvl) => lvl === 0 ? 'Solo Raid' : `${lvl} allied fast skiff${lvl > 1 ? 's' : ''}`,
    visualMount: 'wingmen'
  }
];

export function getUpgradesForRole(role) {
  return role === 'pirate' ? PIRATE_UPGRADES : CAPTAIN_UPGRADES;
}

export function getUpgradeCost(upgradeDef, currentLevel) {
  if (currentLevel >= upgradeDef.maxLevel) return null;
  return upgradeDef.costs[currentLevel] ?? null;
}

export function computeCaptainStats(upgrades) {
  const hullLvl = upgrades.hullArmor || 0;
  const engLvl = upgrades.engine || 0;
  const turLvl = upgrades.turrets || 1;
  const wireLvl = upgrades.barbedWire || 0;
  const waterLvl = upgrades.waterCannon || 0;
  const secLvl = upgrades.securityTeam || 0;
  const lradLvl = upgrades.lrad || 0;
  const flareLvl = upgrades.flares || 0;

  return {
    maxHp: 220 + hullLvl * 45,
    damageReduction: hullLvl * 0.10,
    maxSpeed: 13.5 * (1 + engLvl * 0.14),
    turnRate: 0.42 * (1 + engLvl * 0.14),
    turretCount: turLvl,
    turretFireRate: 4 + turLvl * 1.6,
    turretDamage: 14 + turLvl * 3,
    wireLevel: wireLvl,
    wireBoardSlow: wireLvl * 0.25,
    wireDps: wireLvl * 8,
    waterLevel: waterLvl,
    waterForce: waterLvl > 0 ? 22 + waterLvl * 10 : 0,
    waterRange: waterLvl > 0 ? 48 + waterLvl * 12 : 0,
    waterDuration: waterLvl > 0 ? 1.55 + waterLvl * 0.2 : 0,
    waterCooldownMax: waterLvl > 0 ? Math.max(2.6, 4.8 - waterLvl * 0.6) : 5.0,
    securityLevel: secLvl,
    securityFireRate: secLvl * 2.2,
    securityDamage: 9 + secLvl * 2,
    lradLevel: lradLvl,
    lradRange: lradLvl > 0 ? 55 + lradLvl * 15 : 0,
    lradSlow: lradLvl > 0 ? 0.15 + lradLvl * 0.10 : 0,
    flareLevel: flareLvl,
    flareCharges: 2 + flareLvl * 3,
    flareRadius: 36 + flareLvl * 12,
    flareCooldown: Math.max(3.5, 7.5 - flareLvl * 1.2)
  };
}

export function computePirateStats(upgrades) {
  const outLvl = upgrades.outboards || 1;
  const hmgLvl = upgrades.hmg || 1;
  const rpgLvl = upgrades.rpg || 0;
  const grapLvl = upgrades.grapples || 0;
  const hullLvl = upgrades.skiffHull || 0;
  const wingLvl = upgrades.wingmen || 0;

  return {
    maxHp: 110 + hullLvl * 30,
    knockbackResist: hullLvl * 0.15,
    maxSpeed: 24 + outLvl * 5,
    turnRate: 1.75 + outLvl * 0.18,
    fireRate: 5 + hmgLvl * 1.8,
    bulletDamage: 8 + hmgLvl * 4,
    rpgLevel: rpgLvl,
    rpgDamage: rpgLvl > 0 ? 45 + rpgLvl * 18 : 0,
    rpgSalvo: rpgLvl,
    rpgCooldown: rpgLvl > 0 ? Math.max(4.5, 8.5 - rpgLvl * 1.2) : 99,
    grappleLevel: grapLvl,
    captureSpeedMult: 1 + grapLvl * 0.35,
    wireDmgResist: grapLvl * 0.28,
    wingmanCount: wingLvl
  };
}
