// Voyage contracts (Captain) and Target Raid contracts (Pirate).
// Weather presets map directly to sky.js lighting & ocean wave choppiness.

export const CAPTAIN_CONTRACTS = [
  {
    id: 'coastal_run',
    name: 'Coastal Run: Djibouti to Berbera',
    subtitle: 'Short morning transit along the Somali coast',
    threat: 'LOW',
    threatLevel: 1,
    weather: 'noon',
    weatherLabel: 'Blazing Noon',
    distance: 1050,
    basePayout: 12000,
    skiffBonus: 1800,
    maxActiveSkiffs: 2,
    totalWaves: 3,
    skiffsPerWave: [2, 2, 3],
    skiffRpgChance: 0.15,
    skiffHpScale: 1.0,
    waveHeightScale: 0.9,
    description: 'Calm seas and bright visibility. Lightly armed scouts will probe your hull.'
  },
  {
    id: 'aden_corridor',
    name: 'Gulf of Aden Corridor',
    subtitle: 'International Recommended Transit Corridor at dusk',
    threat: 'MODERATE',
    threatLevel: 2,
    weather: 'sunset',
    weatherLabel: 'Golden Sunset',
    distance: 1400,
    basePayout: 24000,
    skiffBonus: 2600,
    maxActiveSkiffs: 3,
    totalWaves: 4,
    skiffsPerWave: [2, 3, 3, 4],
    skiffRpgChance: 0.35,
    skiffHpScale: 1.2,
    waveHeightScale: 1.1,
    description: 'Golden-hour glare masks fast flanking skiffs. Expect coordinated RPG volleys and boarding runs.'
  },
  {
    id: 'bab_el_mandeb',
    name: 'Bab el-Mandeb Gauntlet',
    subtitle: 'Heavy squall through the narrow Red Sea chokepoint',
    threat: 'HIGH',
    threatLevel: 3,
    weather: 'storm',
    weatherLabel: 'Stormy Squall',
    distance: 1750,
    basePayout: 42000,
    skiffBonus: 3800,
    maxActiveSkiffs: 4,
    totalWaves: 5,
    skiffsPerWave: [3, 3, 4, 4, 5],
    skiffRpgChance: 0.55,
    skiffHpScale: 1.45,
    waveHeightScale: 1.55,
    description: 'Rolling storm swells pitch your deck while veteran pirate packs rush from both beams.'
  },
  {
    id: 'night_tanker',
    name: 'High-Risk Night Transit',
    subtitle: 'Moonlit sprint with searchlights through Pirate Alley',
    threat: 'EXTREME',
    threatLevel: 4,
    weather: 'night',
    weatherLabel: 'Moonlit Night Raid',
    distance: 2100,
    basePayout: 70000,
    skiffBonus: 5500,
    maxActiveSkiffs: 5,
    totalWaves: 6,
    skiffsPerWave: [3, 4, 4, 5, 5, 6],
    skiffRpgChance: 0.72,
    skiffHpScale: 1.75,
    waveHeightScale: 1.3,
    description: 'Pitch-dark ocean lit by moonlight and your bridge searchlights. Relentless veteran assault craft.'
  }
];

export const PIRATE_CONTRACTS = [
  {
    id: 'coastal_trawler',
    name: 'MV Al-Bahr (Coastal Trawler)',
    subtitle: 'Lightly guarded commercial freighter off Bosaso',
    threat: 'LOW',
    threatLevel: 1,
    weather: 'noon',
    weatherLabel: 'Blazing Noon',
    escapeDistance: 1200,
    ransomPayout: 14000,
    targetSpeed: 10.5,
    targetHp: 220,
    targetScale: 0.86,
    targetUpgrades: {
      turrets: 1,
      barbedWire: 0,
      waterCannon: 0,
      securityTeam: 0,
      lrad: 0,
      hullArmor: 0
    },
    captureTimeBase: 10,
    waveHeightScale: 0.9,
    description: 'No barbed wire or water cannons—just a single deck gun. Ideal for building your war chest.'
  },
  {
    id: 'container_feeder',
    name: 'MV Red Horizon (Container Feeder)',
    subtitle: 'Mid-size container vessel heading for Aden',
    threat: 'MODERATE',
    threatLevel: 2,
    weather: 'sunset',
    weatherLabel: 'Golden Sunset',
    escapeDistance: 1350,
    ransomPayout: 28000,
    targetSpeed: 12.2,
    targetHp: 320,
    targetScale: 1.0,
    targetUpgrades: {
      turrets: 2,
      barbedWire: 1,
      waterCannon: 1,
      securityTeam: 1,
      lrad: 0,
      hullArmor: 1
    },
    captureTimeBase: 13,
    waveHeightScale: 1.1,
    description: 'Fitted with gunwale razor wire and deck water cannons. Suppress its turrets before boarding.'
  },
  {
    id: 'armed_freighter',
    name: 'MV Iron Meridian (Armed Freighter)',
    subtitle: 'Heavily fortified cargo ship in heavy squalls',
    threat: 'HIGH',
    threatLevel: 3,
    weather: 'storm',
    weatherLabel: 'Stormy Squall',
    escapeDistance: 1500,
    ransomPayout: 52000,
    targetSpeed: 13.8,
    targetHp: 440,
    targetScale: 1.12,
    targetUpgrades: {
      turrets: 3,
      barbedWire: 2,
      waterCannon: 2,
      securityTeam: 2,
      lrad: 1,
      hullArmor: 2
    },
    captureTimeBase: 16,
    waveHeightScale: 1.5,
    description: 'Private security contractors, twin water cannons, and LRAD. Bring RPGs and wingman skiffs.'
  },
  {
    id: 'escorted_tanker',
    name: 'MV Sovereign Crown (Supertanker)',
    subtitle: 'Prize night target with full anti-piracy suite',
    threat: 'EXTREME',
    threatLevel: 4,
    weather: 'night',
    weatherLabel: 'Moonlit Night Raid',
    escapeDistance: 1700,
    ransomPayout: 90000,
    targetSpeed: 14.8,
    targetHp: 600,
    targetScale: 1.25,
    targetUpgrades: {
      turrets: 4,
      barbedWire: 3,
      waterCannon: 3,
      securityTeam: 3,
      lrad: 2,
      hullArmor: 3
    },
    captureTimeBase: 19,
    waveHeightScale: 1.3,
    description: 'Searchlights, quad .50 cal turrets, razor wire, and heavy water jets. The ultimate ransom prize.'
  }
];

export function getContractsForRole(role) {
  return role === 'pirate' ? PIRATE_CONTRACTS : CAPTAIN_CONTRACTS;
}
