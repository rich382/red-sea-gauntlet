// High-resolution procedural PBR Canvas textures (albedo + bump/roughness + frothy wake alpha)
// Zero external image assets or CORS issues.

import * as THREE from 'three';

const cache = new Map();

function makeCanvas(w, h) {
  const c = document.createElement('canvas');
  c.width = w;
  c.height = h;
  return c;
}

function toTexture(canvas, repeatX = 1, repeatY = 1, isSRGB = true) {
  const tex = new THREE.CanvasTexture(canvas);
  tex.wrapS = THREE.RepeatWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.repeat.set(repeatX, repeatY);
  tex.anisotropy = 8;
  if (isSRGB) tex.colorSpace = THREE.SRGBColorSpace;
  tex.needsUpdate = true;
  return tex;
}

export function getContainerMaterial(paletteKey = 'red') {
  const key = 'container_' + paletteKey;
  if (cache.has(key)) return cache.get(key);

  const palettes = {
    red: ['#992922', '#731b16', '#ba3b32', 'ADEN LINE'],
    blue: ['#1b4978', '#123354', '#29639c', 'MAERSK-G'],
    orange: ['#c4591a', '#943e0e', '#df7432', 'HAPAG-RS'],
    green: ['#1d593e', '#133d2a', '#2b7553', 'EVER-SEA'],
    slate: ['#3e4b57', '#2b353e', '#566675', 'CARGO-EX']
  };
  const [base, dark, light, brand] = palettes[paletteKey] || palettes.red;

  const albedo = makeCanvas(512, 256);
  const ctx = albedo.getContext('2d');
  ctx.fillStyle = base;
  ctx.fillRect(0, 0, 512, 256);

  const bump = makeCanvas(512, 256);
  const bctx = bump.getContext('2d');
  bctx.fillStyle = '#808080';
  bctx.fillRect(0, 0, 512, 256);

  // Deep corrugated steel ribs
  for (let x = 14; x < 498; x += 12) {
    ctx.fillStyle = light;
    ctx.fillRect(x, 14, 5, 228);
    ctx.fillStyle = dark;
    ctx.fillRect(x + 6, 14, 5, 228);

    bctx.fillStyle = '#ececec';
    bctx.fillRect(x, 14, 5, 228);
    bctx.fillStyle = '#222222';
    bctx.fillRect(x + 6, 14, 5, 228);
  }

  // Heavy top/bottom rails & corner castings
  ctx.fillStyle = dark;
  ctx.fillRect(0, 0, 512, 16);
  ctx.fillRect(0, 240, 512, 16);
  ctx.fillRect(0, 0, 14, 256);
  ctx.fillRect(498, 0, 14, 256);

  // Corner casting steel blocks
  ctx.fillStyle = '#262b30';
  ctx.fillRect(0, 0, 20, 20);
  ctx.fillRect(492, 0, 20, 20);
  ctx.fillRect(0, 236, 20, 20);
  ctx.fillRect(492, 236, 20, 20);

  // Weathered rust drips & salt spray
  for (let i = 0; i < 85; i++) {
    const rx = Math.random() * 512;
    const ry = Math.random() * 230;
    ctx.fillStyle = i % 3 === 0 ? 'rgba(98, 44, 18, 0.34)' : 'rgba(15, 18, 22, 0.16)';
    ctx.fillRect(rx, ry, 2 + Math.random() * 7, 10 + Math.random() * 44);
  }

  // Shipping company stripe & bold stenciled logo
  ctx.fillStyle = 'rgba(255,255,255,0.84)';
  ctx.fillRect(34, 96, 290, 6);
  ctx.font = '900 34px sans-serif';
  ctx.fillText(brand, 34, 86);
  ctx.font = 'bold 16px monospace';
  ctx.fillText('RSG-' + paletteKey.slice(0, 2).toUpperCase() + '4820', 360, 48);

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(albedo, 1, 1, true),
    bumpMap: toTexture(bump, 1, 1, false),
    bumpScale: 0.24,
    roughness: 0.62,
    metalness: 0.48
  });
  cache.set(key, mat);
  return mat;
}

export const CARGO_HULL_TEXTURE_RANGE = { minY: -2.6, maxY: 6.5 };

// A single height-mapped PBR texture paints every part of the continuous cargo hull.
export function getUnifiedHullMaterial() {
  if (cache.has('unified_cargo_hull')) return cache.get('unified_cargo_hull');

  const w = 1024, h = 1024;
  const c = makeCanvas(w, h);
  const ctx = c.getContext('2d');
  const bump = makeCanvas(w, h);
  const bctx = bump.getContext('2d');
  const rough = makeCanvas(w, h);
  const rctx = rough.getContext('2d');
  const { minY, maxY } = CARGO_HULL_TEXTURE_RANGE;
  const row = (y) => (1 - (y - minY) / (maxY - minY)) * h;

  const bootBottom = row(0.88);
  const bootTop = row(1.13);

  // Fill every pixel first; adjacent color bands share exact boundaries.
  ctx.fillStyle = '#1c2939';
  ctx.fillRect(0, 0, w, h);
  ctx.fillStyle = '#7d2921';
  ctx.fillRect(0, Math.floor(bootBottom), w, h - Math.floor(bootBottom));
  ctx.fillStyle = '#e4e5df';
  ctx.fillRect(0, Math.round(bootTop), w, Math.round(bootBottom) - Math.round(bootTop));

  bctx.fillStyle = '#808080';
  bctx.fillRect(0, 0, w, h);
  rctx.fillStyle = '#a0a0a0';
  rctx.fillRect(0, 0, w, h);
  rctx.fillStyle = '#c4c4c4';
  rctx.fillRect(0, Math.floor(bootBottom), w, h - Math.floor(bootBottom));

  let seed = 1847;
  const rand = () => {
    seed = (seed * 16807) % 2147483647;
    return (seed - 1) / 2147483646;
  };

  ctx.strokeStyle = 'rgba(0,0,0,0.19)';
  bctx.strokeStyle = '#555555';
  ctx.lineWidth = 1.5;
  bctx.lineWidth = 2;
  for (const y of [-1.6, -0.5, 0.35, 1.85, 2.95, 4.05, 5.15]) {
    const py = row(y);
    for (const g of [ctx, bctx]) {
      g.beginPath(); g.moveTo(0, py); g.lineTo(w, py); g.stroke();
    }
  }
  for (let x = 64; x < w; x += 128) {
    ctx.beginPath(); ctx.moveTo(x, row(5.8)); ctx.lineTo(x, row(1.14)); ctx.stroke();
    bctx.beginPath(); bctx.moveTo(x, row(5.8)); bctx.lineTo(x, row(1.14)); bctx.stroke();
  }

  for (let i = 0; i < 180; i++) {
    const x = rand() * w;
    const y = row(4.25) + rand() * (bootTop - row(4.25));
    const len = Math.min(bootTop - y, 12 + rand() * 110);
    if (len <= 0) continue;
    const grad = ctx.createLinearGradient(0, y, 0, y + len);
    grad.addColorStop(0, 'rgba(125, 62, 29, 0.22)');
    grad.addColorStop(1, 'rgba(125, 62, 29, 0)');
    ctx.fillStyle = grad;
    ctx.fillRect(x, y, 1.5 + rand() * 5, len);
  }

  const map = toTexture(c, 1, 1, true);
  const bumpMap = toTexture(bump, 1, 1, false);
  const roughnessMap = toTexture(rough, 1, 1, false);
  for (const tex of [map, bumpMap, roughnessMap]) tex.wrapT = THREE.ClampToEdgeWrapping;

  const mat = new THREE.MeshStandardMaterial({
    map,
    bumpMap,
    bumpScale: 0.08,
    roughnessMap,
    roughness: 0.85,
    metalness: 0.38
  });
  cache.set('unified_cargo_hull', mat);
  return mat;
}

export function getHullSteelMaterial(hexColor = '#1e2733', addDraftMarks = false) {
  const key = 'hull_' + hexColor + '_' + addDraftMarks;
  if (cache.has(key)) return cache.get(key);

  const c = makeCanvas(512, 256);
  const ctx = c.getContext('2d');
  ctx.fillStyle = hexColor;
  ctx.fillRect(0, 0, 512, 256);

  const bump = makeCanvas(512, 256);
  const bctx = bump.getContext('2d');
  bctx.fillStyle = '#808080';
  bctx.fillRect(0, 0, 512, 256);

  // Welded steel hull plate seams
  ctx.strokeStyle = 'rgba(0,0,0,0.34)';
  ctx.lineWidth = 2;
  bctx.strokeStyle = '#303030';
  bctx.lineWidth = 2;
  for (let y = 0; y < 256; y += 42) {
    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(512, y); ctx.stroke();
    bctx.beginPath(); bctx.moveTo(0, y); bctx.lineTo(512, y); bctx.stroke();
  }
  for (let x = 0; x < 512; x += 85) {
    ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, 256); ctx.stroke();
    bctx.beginPath(); bctx.moveTo(x, 0); bctx.lineTo(x, 256); bctx.stroke();
  }

  // Realistic vertical rust streaks from hawsepipes & scuppers
  for (let i = 0; i < 110; i++) {
    const x = Math.random() * 512;
    const y = Math.random() * 220;
    ctx.fillStyle = i % 2 === 0 ? 'rgba(130, 56, 22, 0.28)' : 'rgba(210, 224, 236, 0.08)';
    ctx.fillRect(x, y, 2 + Math.random() * 6, 14 + Math.random() * 65);
  }

  if (addDraftMarks) {
    // Crisp white waterline stripe & draft marks
    ctx.fillStyle = 'rgba(236, 242, 248, 0.78)';
    ctx.fillRect(0, 238, 512, 6);
    ctx.font = 'bold 14px monospace';
    for (let x = 40; x < 500; x += 140) {
      ctx.fillText('12M', x, 228);
      ctx.fillRect(x - 10, 210, 8, 2);
      ctx.fillRect(x - 10, 220, 8, 2);
      ctx.fillRect(x - 10, 230, 8, 2);
    }
  }

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(c, 3, 1, true),
    bumpMap: toTexture(bump, 3, 1, false),
    bumpScale: 0.16,
    roughness: 0.56,
    metalness: 0.58
  });
  cache.set(key, mat);
  return mat;
}

export function getDeckMaterial() {
  if (cache.has('deck')) return cache.get('deck');

  const c = makeCanvas(512, 512);
  const ctx = c.getContext('2d');
  ctx.fillStyle = '#333b42';
  ctx.fillRect(0, 0, 512, 512);

  // Subtle steel deck plating seams
  ctx.strokeStyle = 'rgba(0,0,0,0.28)';
  ctx.lineWidth = 2;
  for (let y = 0; y < 512; y += 64) {
    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(512, y); ctx.stroke();
  }

  // Nonskid texture speckles
  for (let i = 0; i < 1800; i++) {
    ctx.fillStyle = i % 2 === 0 ? 'rgba(255,255,255,0.05)' : 'rgba(0,0,0,0.12)';
    ctx.fillRect(Math.random() * 512, Math.random() * 512, 2, 2);
  }

  // Hazard yellow walkway lines
  ctx.fillStyle = '#d4a62a';
  ctx.fillRect(22, 0, 10, 512);
  ctx.fillRect(480, 0, 10, 512);

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(c, 1, 4, true),
    roughness: 0.82,
    metalness: 0.34
  });
  cache.set('deck', mat);
  return mat;
}

export function getWoodSkiffMaterial(tint = '#574636') {
  const key = 'wood_' + tint;
  if (cache.has(key)) return cache.get(key);

  const c = makeCanvas(512, 256);
  const ctx = c.getContext('2d');
  ctx.fillStyle = tint;
  ctx.fillRect(0, 0, 512, 256);

  // Painted gunwale accent stripe
  ctx.fillStyle = '#c8422b';
  ctx.fillRect(0, 0, 512, 28);
  ctx.fillStyle = '#e8e4d8';
  ctx.fillRect(0, 28, 512, 10);

  for (let y = 44; y < 256; y += 22) {
    ctx.fillStyle = 'rgba(0,0,0,0.28)';
    ctx.fillRect(0, y, 512, 2);
    ctx.fillStyle = 'rgba(255,255,255,0.07)';
    ctx.fillRect(0, y + 3, 512, 2);
  }
  for (let i = 0; i < 140; i++) {
    ctx.fillStyle = 'rgba(22,16,12,0.20)';
    ctx.fillRect(Math.random() * 512, Math.random() * 256, 25 + Math.random() * 55, 3);
  }

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(c, 2, 1, true),
    roughness: 0.72,
    metalness: 0.16
  });
  cache.set(key, mat);
  return mat;
}

export function getBridgeGlassMaterial(isNight = false) {
  const key = 'glass_' + isNight;
  if (cache.has(key)) return cache.get(key);
  const mat = new THREE.MeshStandardMaterial({
    color: 0x0b1f2e,
    emissive: isNight ? 0x3b6078 : 0x071824,
    emissiveIntensity: isNight ? 0.95 : 0.25,
    roughness: 0.08,
    metalness: 0.95
  });
  cache.set(key, mat);
  return mat;
}

export function getWakeTexture() {
  if (cache.has('wake_tex')) return cache.get('wake_tex');

  const c = makeCanvas(256, 512);
  const ctx = c.getContext('2d');
  ctx.clearRect(0, 0, 256, 512);

  // Tileable turbulent foam: mesh taper + shader fades make the V, texture scrolls cleanly.
  for (let y = 0; y < 512; y++) {
    const wave = 0.5 + 0.5 * Math.sin(y * 0.085);
    for (const side of [-1, 1]) {
      const cx = 128 + side * (36 + wave * 18);
      const w = 28 + wave * 10;
      const grad = ctx.createRadialGradient(cx, y, 0, cx, y, w);
      grad.addColorStop(0, 'rgba(245, 252, 255, 0.52)');
      grad.addColorStop(0.5, 'rgba(220, 240, 250, 0.20)');
      grad.addColorStop(1, 'rgba(206, 232, 246, 0)');
      ctx.fillStyle = grad;
      ctx.fillRect(cx - w, y, w * 2, 2);
    }
    const cgrad = ctx.createRadialGradient(128, y, 0, 128, y, 34);
    cgrad.addColorStop(0, 'rgba(236, 248, 255, 0.38)');
    cgrad.addColorStop(1, 'rgba(200, 230, 245, 0)');
    ctx.fillStyle = cgrad;
    ctx.fillRect(94, y, 68, 2);
  }

  for (let i = 0; i < 2200; i++) {
    const y = Math.random() * 512;
    const x = 48 + Math.random() * 160;
    const edge = Math.min(x / 42, (256 - x) / 42, 1);
    const a = edge * (0.22 + Math.random() * 0.5);
    ctx.fillStyle = `rgba(255,255,255,${a.toFixed(2)})`;
    ctx.beginPath();
    ctx.arc(x, y, 1 + Math.random() * 2.4, 0, Math.PI * 2);
    ctx.fill();
  }

  // Force every canvas border to zero alpha so the ribbon never shows a cut edge.
  const fade = ctx.createLinearGradient(0, 0, 48, 0);
  fade.addColorStop(0, 'rgba(0,0,0,1)');
  fade.addColorStop(1, 'rgba(0,0,0,0)');
  ctx.globalCompositeOperation = 'destination-out';
  ctx.fillStyle = fade;
  ctx.fillRect(0, 0, 48, 512);
  const fadeR = ctx.createLinearGradient(256, 0, 208, 0);
  fadeR.addColorStop(0, 'rgba(0,0,0,1)');
  fadeR.addColorStop(1, 'rgba(0,0,0,0)');
  ctx.fillStyle = fadeR;
  ctx.fillRect(208, 0, 48, 512);
  ctx.globalCompositeOperation = 'source-over';

  const tex = new THREE.CanvasTexture(c);
  tex.wrapS = THREE.ClampToEdgeWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.needsUpdate = true;
  cache.set('wake_tex', tex);
  return tex;
}

export function getBowFoamTexture() {
  if (cache.has('bow_foam')) return cache.get('bow_foam');
  const c = makeCanvas(256, 128);
  const ctx = c.getContext('2d');
  ctx.clearRect(0, 0, 256, 128);
  for (let i = 0; i < 90; i++) {
    const x = 20 + Math.random() * 216;
    const y = 30 + Math.random() * 68;
    const r = 10 + Math.random() * 22;
    const g = ctx.createRadialGradient(x, y, 0, x, y, r);
    g.addColorStop(0, 'rgba(240, 250, 255, 0.55)');
    g.addColorStop(1, 'rgba(220, 240, 250, 0)');
    ctx.fillStyle = g;
    ctx.beginPath();
    ctx.arc(x, y, r, 0, Math.PI * 2);
    ctx.fill();
  }
  ctx.globalCompositeOperation = 'destination-out';
  const fadeX = ctx.createLinearGradient(0, 0, 36, 0);
  fadeX.addColorStop(0, 'rgba(0,0,0,1)');
  fadeX.addColorStop(1, 'rgba(0,0,0,0)');
  ctx.fillStyle = fadeX;
  ctx.fillRect(0, 0, 36, 128);
  const fadeXR = ctx.createLinearGradient(256, 0, 220, 0);
  fadeXR.addColorStop(0, 'rgba(0,0,0,1)');
  fadeXR.addColorStop(1, 'rgba(0,0,0,0)');
  ctx.fillStyle = fadeXR;
  ctx.fillRect(220, 0, 36, 128);
  const fadeY = ctx.createLinearGradient(0, 0, 0, 28);
  fadeY.addColorStop(0, 'rgba(0,0,0,1)');
  fadeY.addColorStop(1, 'rgba(0,0,0,0)');
  ctx.fillStyle = fadeY;
  ctx.fillRect(0, 0, 256, 28);
  const fadeYB = ctx.createLinearGradient(0, 128, 0, 100);
  fadeYB.addColorStop(0, 'rgba(0,0,0,1)');
  fadeYB.addColorStop(1, 'rgba(0,0,0,0)');
  ctx.fillStyle = fadeYB;
  ctx.fillRect(0, 100, 256, 28);
  ctx.globalCompositeOperation = 'source-over';
  const tex = new THREE.CanvasTexture(c);
  tex.wrapS = THREE.ClampToEdgeWrapping;
  tex.wrapT = THREE.ClampToEdgeWrapping;
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.needsUpdate = true;
  cache.set('bow_foam', tex);
  return tex;
}


export function getMistSpriteTexture() {
  if (cache.has('mist_sprite')) return cache.get('mist_sprite');
  const c = makeCanvas(128, 128);
  const ctx = c.getContext('2d');
  const g = ctx.createRadialGradient(64, 64, 4, 64, 64, 60);
  g.addColorStop(0, 'rgba(244, 250, 255, 0.92)');
  g.addColorStop(0.45, 'rgba(220, 238, 250, 0.48)');
  g.addColorStop(1, 'rgba(210, 232, 246, 0.0)');
  ctx.fillStyle = g;
  ctx.fillRect(0, 0, 128, 128);
  const tex = new THREE.CanvasTexture(c);
  tex.colorSpace = THREE.SRGBColorSpace;
  tex.needsUpdate = true;
  cache.set('mist_sprite', tex);
  return tex;
}

export function getPangaHullMaterial(accentHex = '#1d6f7a') {
  const key = 'panga_' + accentHex;
  if (cache.has(key)) return cache.get(key);
  const c = makeCanvas(512, 256);
  const ctx = c.getContext('2d');
  // Weathered white fiberglass lower + bold maritime accent stripe near gunwale
  ctx.fillStyle = '#d4d8dc';
  ctx.fillRect(0, 0, 512, 256);
  ctx.fillStyle = accentHex;
  ctx.fillRect(0, 0, 512, 76);
  ctx.fillStyle = '#1b222a';
  ctx.fillRect(0, 0, 512, 16); // dark rubber rub-rail along sheer
  ctx.fillStyle = '#e5e9ed';
  ctx.fillRect(0, 76, 512, 12);
  // Subtle salt weathering & hull scuffs
  for (let i = 0; i < 95; i++) {
    ctx.fillStyle = i % 2 === 0 ? 'rgba(30, 38, 46, 0.12)' : 'rgba(130, 72, 34, 0.10)';
    ctx.fillRect(Math.random() * 512, 18 + Math.random() * 220, 14 + Math.random() * 44, 3 + Math.random() * 6);
  }
  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(c, 1, 1, true),
    roughness: 0.52,
    metalness: 0.14
  });
  cache.set(key, mat);
  return mat;
}
