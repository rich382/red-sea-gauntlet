// Vessel dimensions, cinematic physical-sky weather presets, and rank tables.

export const WEATHER_PRESETS = {
  noon: {
    id: 'noon',
    label: 'Blazing Noon',
    sunElevation: 48,
    sunAzimuth: 58,
    turbidity: 1.8,
    rayleigh: 1.8,
    mieCoefficient: 0.003,
    mieDirectionalG: 0.80,
    sunColor: 0xfff7e8,
    sunIntensity: 2.35,
    hemiSky: 0x7ec2ff,
    hemiGround: 0x0d2b40,
    hemiIntensity: 0.72,
    fogColor: 0x7eb4d9,
    fogDensity: 0.00072,
    skyTop: 0x0b3f8c,
    skyHorizon: 0x8cc6eb,
    oceanDeep: [0.006, 0.042, 0.125],
    oceanShallow: [0.015, 0.24, 0.34],
    cloudLight: [1.0, 0.98, 0.95],
    cloudShadow: [0.48, 0.62, 0.78],
    cloudCoverage: 0.46,
    exposure: 0.82,
    envIntensity: 0.45,
    isNight: false
  },
  sunset: {
    id: 'sunset',
    label: 'Golden Late Afternoon',
    sunElevation: 13,
    sunAzimuth: 52,
    turbidity: 2.6,
    rayleigh: 2.8,
    mieCoefficient: 0.0035,
    mieDirectionalG: 0.84,
    sunColor: 0xffb86b,
    sunIntensity: 2.55,
    hemiSky: 0x5c88c4,
    hemiGround: 0x0c1b30,
    hemiIntensity: 0.70,
    fogColor: 0x9c8ea3,
    fogDensity: 0.00070,
    skyTop: 0x0c2860,
    skyHorizon: 0xd99668,
    oceanDeep: [0.006, 0.036, 0.10],
    oceanShallow: [0.016, 0.19, 0.26],
    cloudLight: [1.0, 0.78, 0.52],
    cloudShadow: [0.18, 0.26, 0.44],
    cloudCoverage: 0.54,
    exposure: 0.78,
    envIntensity: 0.42,
    isNight: false
  },
  storm: {
    id: 'storm',
    label: 'Stormy Squall',
    sunElevation: 24,
    sunAzimuth: 65,
    turbidity: 7.5,
    rayleigh: 1.0,
    mieCoefficient: 0.01,
    mieDirectionalG: 0.75,
    sunColor: 0xb0c6da,
    sunIntensity: 1.55,
    hemiSky: 0x556b7d,
    hemiGround: 0x0a1620,
    hemiIntensity: 0.80,
    fogColor: 0x465969,
    fogDensity: 0.00125,
    skyTop: 0x1a2736,
    skyHorizon: 0x566b7d,
    oceanDeep: [0.008, 0.032, 0.064],
    oceanShallow: [0.02, 0.12, 0.16],
    cloudLight: [0.64, 0.71, 0.78],
    cloudShadow: [0.14, 0.20, 0.27],
    cloudCoverage: 0.78,
    exposure: 0.76,
    envIntensity: 0.38,
    isNight: false
  },
  night: {
    id: 'night',
    label: 'Moonlit Night Raid',
    sunElevation: 26,
    sunAzimuth: 50,
    turbidity: 1.2,
    rayleigh: 0.35,
    mieCoefficient: 0.002,
    mieDirectionalG: 0.85,
    sunColor: 0x8bb6eb,
    sunIntensity: 1.15,
    hemiSky: 0x1c3456,
    hemiGround: 0x040a12,
    hemiIntensity: 0.55,
    fogColor: 0x0a1526,
    fogDensity: 0.0012,
    skyTop: 0x030814,
    skyHorizon: 0x112440,
    oceanDeep: [0.004, 0.016, 0.045],
    oceanShallow: [0.012, 0.065, 0.12],
    cloudLight: [0.30, 0.44, 0.65],
    cloudShadow: [0.04, 0.08, 0.15],
    cloudCoverage: 0.38,
    exposure: 0.82,
    envIntensity: 0.35,
    isNight: true
  }
};

export function getSunDirectionFromPreset(preset) {
  const phi = (90 - preset.sunElevation) * (Math.PI / 180);
  const theta = preset.sunAzimuth * (Math.PI / 180);
  return [
    Math.sin(phi) * Math.sin(theta),
    Math.cos(phi),
    Math.sin(phi) * Math.cos(theta)
  ];
}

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
