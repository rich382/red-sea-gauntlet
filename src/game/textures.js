// Procedural PBR Canvas textures (albedo + bump/roughness) for vessels and port.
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
  if (isSRGB) tex.colorSpace = THREE.SRGBColorSpace;
  tex.needsUpdate = true;
  return tex;
}

export function getContainerMaterial(paletteKey = 'red') {
  const key = 'container_' + paletteKey;
  if (cache.has(key)) return cache.get(key);

  const palettes = {
    red: ['#9c2c24', '#7e201a', '#b83c33'],
    blue: ['#1f4b7a', '#16375b', '#2c629c'],
    orange: ['#c45b1c', '#9c4512', '#d97230'],
    green: ['#225c42', '#184430', '#2e7556'],
    slate: ['#45525e', '#323c45', '#5a6a78']
  };
  const [base, dark, light] = palettes[paletteKey] || palettes.red;

  const albedo = makeCanvas(256, 128);
  const ctx = albedo.getContext('2d');
  ctx.fillStyle = base;
  ctx.fillRect(0, 0, 256, 128);

  const bump = makeCanvas(256, 128);
  const bctx = bump.getContext('2d');
  bctx.fillStyle = '#808080';
  bctx.fillRect(0, 0, 256, 128);

  // Corrugated steel vertical ribs
  for (let x = 0; x < 256; x += 8) {
    ctx.fillStyle = light;
    ctx.fillRect(x, 6, 3, 116);
    ctx.fillStyle = dark;
    ctx.fillRect(x + 4, 6, 3, 116);

    bctx.fillStyle = '#d8d8d8';
    bctx.fillRect(x, 6, 3, 116);
    bctx.fillStyle = '#303030';
    bctx.fillRect(x + 4, 6, 3, 116);
  }

  // Top/bottom steel frame rails
  ctx.fillStyle = dark;
  ctx.fillRect(0, 0, 256, 8);
  ctx.fillRect(0, 120, 256, 8);

  // Weathered rust streaks & salt grime
  for (let i = 0; i < 45; i++) {
    const rx = Math.random() * 256;
    const ry = Math.random() * 110;
    ctx.fillStyle = i % 3 === 0 ? 'rgba(90, 42, 18, 0.32)' : 'rgba(20, 22, 24, 0.16)';
    ctx.fillRect(rx, ry, 2 + Math.random() * 5, 6 + Math.random() * 24);
  }

  // Stenciled shipping stripe & code
  ctx.fillStyle = 'rgba(255,255,255,0.75)';
  ctx.font = 'bold 14px monospace';
  ctx.fillText('RSG-' + paletteKey.slice(0, 2).toUpperCase() + '42', 18, 34);

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(albedo, 1, 1, true),
    bumpMap: toTexture(bump, 1, 1, false),
    bumpScale: 0.18,
    roughness: 0.68,
    metalness: 0.42
  });
  cache.set(key, mat);
  return mat;
}

export function getHullSteelMaterial(hexColor = '#2b343d') {
  const key = 'hull_' + hexColor;
  if (cache.has(key)) return cache.get(key);

  const c = makeCanvas(256, 256);
  const ctx = c.getContext('2d');
  ctx.fillStyle = hexColor;
  ctx.fillRect(0, 0, 256, 256);

  const bump = makeCanvas(256, 256);
  const bctx = bump.getContext('2d');
  bctx.fillStyle = '#808080';
  bctx.fillRect(0, 0, 256, 256);

  // Welded steel plate grid
  ctx.strokeStyle = 'rgba(0,0,0,0.32)';
  ctx.lineWidth = 2;
  bctx.strokeStyle = '#383838';
  bctx.lineWidth = 2;
  for (let y = 0; y < 256; y += 32) {
    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(256, y); ctx.stroke();
    bctx.beginPath(); bctx.moveTo(0, y); bctx.lineTo(256, y); bctx.stroke();
  }
  for (let x = 0; x < 256; x += 64) {
    ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, 256); ctx.stroke();
    bctx.beginPath(); bctx.moveTo(x, 0); bctx.lineTo(x, 256); bctx.stroke();
  }

  // Rust drips & salt spray weathering
  for (let i = 0; i < 65; i++) {
    const x = Math.random() * 256;
    const y = Math.random() * 256;
    ctx.fillStyle = i % 2 === 0 ? 'rgba(118, 52, 22, 0.25)' : 'rgba(205, 218, 230, 0.08)';
    ctx.fillRect(x, y, 2 + Math.random() * 6, 8 + Math.random() * 34);
  }

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(c, 3, 1, true),
    bumpMap: toTexture(bump, 3, 1, false),
    bumpScale: 0.12,
    roughness: 0.62,
    metalness: 0.55
  });
  cache.set(key, mat);
  return mat;
}

export function getDeckMaterial() {
  if (cache.has('deck')) return cache.get('deck');

  const c = makeCanvas(256, 256);
  const ctx = c.getContext('2d');
  ctx.fillStyle = '#3c434a';
  ctx.fillRect(0, 0, 256, 256);

  // Nonskid steel diamond speckles
  for (let i = 0; i < 900; i++) {
    ctx.fillStyle = i % 2 === 0 ? 'rgba(255,255,255,0.06)' : 'rgba(0,0,0,0.12)';
    ctx.fillRect(Math.random() * 256, Math.random() * 256, 2, 2);
  }

  // Hazard walkway lines
  ctx.fillStyle = '#d4a62a';
  ctx.fillRect(10, 0, 6, 256);
  ctx.fillRect(240, 0, 6, 256);

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(c, 1, 4, true),
    roughness: 0.85,
    metalness: 0.3
  });
  cache.set('deck', mat);
  return mat;
}

export function getWoodSkiffMaterial(tint = '#5a4a3a') {
  const key = 'wood_' + tint;
  if (cache.has(key)) return cache.get(key);

  const c = makeCanvas(256, 128);
  const ctx = c.getContext('2d');
  ctx.fillStyle = tint;
  ctx.fillRect(0, 0, 256, 128);

  for (let y = 0; y < 128; y += 16) {
    ctx.fillStyle = 'rgba(0,0,0,0.28)';
    ctx.fillRect(0, y, 256, 2);
    ctx.fillStyle = 'rgba(255,255,255,0.06)';
    ctx.fillRect(0, y + 3, 256, 2);
  }
  for (let i = 0; i < 80; i++) {
    ctx.fillStyle = 'rgba(30,22,16,0.18)';
    ctx.fillRect(Math.random() * 256, Math.random() * 128, 20 + Math.random() * 40, 2);
  }

  const mat = new THREE.MeshStandardMaterial({
    map: toTexture(c, 2, 1, true),
    roughness: 0.78,
    metalness: 0.12
  });
  cache.set(key, mat);
  return mat;
}

export function getBridgeGlassMaterial() {
  if (cache.has('glass')) return cache.get('glass');
  const mat = new THREE.MeshStandardMaterial({
    color: 0x16384d,
    emissive: 0x0b2230,
    emissiveIntensity: 0.65,
    roughness: 0.12,
    metalness: 0.9
  });
  cache.set('glass', mat);
  return mat;
}
