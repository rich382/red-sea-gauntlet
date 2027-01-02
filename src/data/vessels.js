// Vessel dimensions, cinematic physical-sky weather presets, and rank tables.

export const WEATHER_PRESETS = {
  noon: {
    id: 'noon',
    label: 'Blazing Noon',
    sunElevation: 52,
    sunAzimuth: 58,
    turbidity: 1.05,
    rayleigh: 2.85,
    mieCoefficient: 0.0014,
    mieDirectionalG: 0.76,
    sunColor: 0xfff6e4,
    sunIntensity: 2.35,
    hemiSky: 0x8ec8ff,
    hemiGround: 0x123e52,
    hemiIntensity: 1.12,
    fogColor: 0x5aa3cc,
    fogDensity: 0.00038,
    skyTop: 0x0a4eb8,
    skyHorizon: 0x7ec4ea,
    oceanSkyTop: 0x06408c,
    oceanSkyHorizon: 0x3f8fbe,
    oceanDeep: [0.001, 0.024, 0.112],
    oceanShallow: [0.005, 0.30, 0.38],
    cloudLight: [0.99, 0.99, 1.0],
    cloudShadow: [0.38, 0.52, 0.70],
    cloudCoverage: 0.54,
    exposure: 0.96,
    envIntensity: 1.02,
    isNight: false
  },
  sunset: {
    id: 'sunset',
    label: 'Golden Late Afternoon',
    sunElevation: 16,
    sunAzimuth: 48,
    turbidity: 1.55,
    rayleigh: 2.70,
    mieCoefficient: 0.0018,
    mieDirectionalG: 0.80,
    sunColor: 0xffc888,
    sunIntensity: 2.45,
    hemiSky: 0x7eb4ea,
    hemiGround: 0x123448,
    hemiIntensity: 1.08,
    fogColor: 0x6aa8c8,
    fogDensity: 0.00036,
    skyTop: 0x0a4aa8,
    skyHorizon: 0xd4924e,
    oceanSkyTop: 0x07357a,
    oceanSkyHorizon: 0x3d86b0,
    oceanDeep: [0.001, 0.022, 0.105],
    oceanShallow: [0.006, 0.28, 0.36],
    cloudLight: [1.0, 0.93, 0.82],
    cloudShadow: [0.28, 0.40, 0.60],
    cloudCoverage: 0.52,
    exposure: 0.98,
    envIntensity: 1.05,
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
    skyTop: 0x243444,
    skyHorizon: 0x6a7d8c,
    oceanSkyTop: 0x1a2834,
    oceanSkyHorizon: 0x4a6270,
    oceanDeep: [0.006, 0.034, 0.070],
    oceanShallow: [0.018, 0.13, 0.17],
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
    skyTop: 0x04101f,
    skyHorizon: 0x163050,
    oceanSkyTop: 0x030a16,
    oceanSkyHorizon: 0x10243c,
    oceanDeep: [0.003, 0.018, 0.050],
    oceanShallow: [0.010, 0.070, 0.13],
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
