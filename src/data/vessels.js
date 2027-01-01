// Vessel dimensions, lighting presets, and rank progression tables.

export const WEATHER_PRESETS = {
  noon: {
    id: 'noon',
    label: 'Blazing Noon',
    sunDir: [0.42, 0.78, 0.45],
    sunColor: 0xfff5e4,
    sunIntensity: 3.1,
    hemiSky: 0x87ceff,
    hemiGround: 0x16425b,
    hemiIntensity: 1.15,
    fogColor: 0x8ebcd4,
    fogDensity: 0.00145,
    skyTop: 0x185fa3,
    skyHorizon: 0xaad4eb,
    sunGlow: 0xfff4c2,
    oceanDeep: [0.015, 0.11, 0.22],
    oceanShallow: [0.04, 0.34, 0.44],
    specularPower: 180.0,
    isNight: false
  },
  sunset: {
    id: 'sunset',
    label: 'Golden Sunset',
    sunDir: [-0.55, 0.24, 0.80],
    sunColor: 0xff9a44,
    sunIntensity: 3.4,
    hemiSky: 0xffb074,
    hemiGround: 0x1b2b42,
    hemiIntensity: 1.0,
    fogColor: 0xc97b58,
    fogDensity: 0.00165,
    skyTop: 0x1d2d57,
    skyHorizon: 0xf48b4e,
    sunGlow: 0xffd27d,
    oceanDeep: [0.02, 0.08, 0.18],
    oceanShallow: [0.09, 0.24, 0.32],
    specularPower: 140.0,
    isNight: false
  },
  storm: {
    id: 'storm',
    label: 'Stormy Squall',
    sunDir: [0.25, 0.55, 0.78],
    sunColor: 0xa9c0d4,
    sunIntensity: 1.75,
    hemiSky: 0x677c8f,
    hemiGround: 0x14222c,
    hemiIntensity: 1.05,
    fogColor: 0x4b5e6e,
    fogDensity: 0.00235,
    skyTop: 0x1d2935,
    skyHorizon: 0x5d7282,
    sunGlow: 0x9bb2c4,
    oceanDeep: [0.015, 0.065, 0.11],
    oceanShallow: [0.04, 0.17, 0.22],
    specularPower: 90.0,
    isNight: false
  },
  night: {
    id: 'night',
    label: 'Moonlit Night Raid',
    sunDir: [0.35, 0.45, 0.82],
    sunColor: 0x8bb6e8,
    sunIntensity: 1.35,
    hemiSky: 0x263c5e,
    hemiGround: 0x060f1a,
    hemiIntensity: 0.75,
    fogColor: 0x0b1626,
    fogDensity: 0.0021,
    skyTop: 0x040914,
    skyHorizon: 0x132640,
    sunGlow: 0xbcd8ff,
    oceanDeep: [0.006, 0.025, 0.06],
    oceanShallow: [0.02, 0.08, 0.15],
    specularPower: 220.0,
    isNight: true
  }
};

export const CAPTAIN_RANKS = [
  { minEarnings: 0, title: 'Coastal Master' },
  { minEarnings: 25000, title: 'Merchant Captain' },
  { minEarnings: 70000, title: 'Corridor Veteran' },
  { minEarnings: 150000, title: 'Senior Fleet Captain' },
  { minEarnings: 280000, title: 'Commodore of the Red Sea' }
];

export const PIRATE_RANKS = [
  { minEarnings: 0, title: 'Skiff Runner' },
  { minEarnings: 25000, title: 'Raiding Coxswain' },
  { minEarnings: 70000, title: 'Gulf Corsair' },
  { minEarnings: 150000, title: 'Boss of Bosaso' },
  { minEarnings: 280000, title: 'Warlord of the Aden' }
];

export function getRankTitle(role, totalEarnings) {
  const table = role === 'pirate' ? PIRATE_RANKS : CAPTAIN_RANKS;
  let title = table[0].title;
  for (const row of table) {
    if (totalEarnings >= row.minEarnings) title = row.title;
  }
  return title;
}
