// GLTFLoader cache for Blender 5.2 PBR vessels. Missing files fall back to procedural meshes.

import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';

const loader = new GLTFLoader();
const cache = new Map();

const MODEL_URLS = {
  cargoShip: './models/cargo-ship.glb',
  pirateSkiff: './models/pirate-skiff.glb',
  turret: './models/turret-50cal.glb',
  waterCannon: './models/water-cannon.glb',
  portCrane: './models/port-crane.glb'
};

function resolveUrl(path) {
  if (typeof window === 'undefined') return path;
  return new URL(path, window.location.href).href;
}

// Degenerate GLB normals and tangents produce NaNs in normal-mapped lighting.
function repairModelGeometry(root) {
  root.traverse((obj) => {
    if (!obj.isMesh || !obj.geometry) return;
    const attrs = obj.geometry.attributes;
    for (const name of ['normal', 'tangent']) {
      const attr = attrs[name];
      if (!attr) continue;
      let changed = false;
      for (let i = 0; i < attr.count; i++) {
        const x = attr.getX(i), y = attr.getY(i), z = attr.getZ(i);
        const lengthSq = x * x + y * y + z * z;
        const valid = Number.isFinite(x) && Number.isFinite(y) && Number.isFinite(z) && Number.isFinite(lengthSq) && lengthSq > 1e-12;
        if (name === 'normal') {
          if (!valid) { attr.setXYZ(i, 0, 1, 0); changed = true; }
        } else {
          const w = attr.getW(i);
          if (!valid || !Number.isFinite(w)) {
            const n = new THREE.Vector3(0, 1, 0);
            if (attrs.normal) n.set(attrs.normal.getX(i), attrs.normal.getY(i), attrs.normal.getZ(i));
            if (![n.x, n.y, n.z].every(Number.isFinite) || n.lengthSq() < 1e-12) n.set(0, 1, 0);
            n.normalize();
            const t = new THREE.Vector3(1, 0, 0).addScaledVector(n, -n.x);
            if (t.lengthSq() < 1e-12) t.crossVectors(n, new THREE.Vector3(0, 0, 1));
            t.normalize();
            attr.setXYZW(i, t.x, t.y, t.z, Number.isFinite(w) && w < 0 ? -1 : 1);
            changed = true;
          }
        }
      }
      if (changed) attr.needsUpdate = true;
    }
  });
}

export function isModelReady(key) {
  return cache.has(key);
}

export function cloneModel(key) {
  const gltf = cache.get(key);
  if (!gltf) return null;
  const root = gltf.scene.clone(true);
  root.traverse((obj) => {
    if (!obj.isMesh) return;
    obj.castShadow = true;
    obj.receiveShadow = true;
    const hasVertexColors = !!(obj.geometry && obj.geometry.attributes.color);
    const prep = (mat) => {
      const cloned = mat.clone();
      cloned.envMapIntensity = 1.12;
      if (cloned.name === 'hull_weathered' || cloned.name === 'panga_hull') {
        cloned.color.multiplyScalar(1.04);
        cloned.metalness = Math.min(cloned.metalness ?? 0.12, 0.10);
        cloned.roughness = Math.max(cloned.roughness ?? 0.5, 0.46);
      }
      if (cloned.name === 'boot_top') {
        cloned.side = THREE.DoubleSide;
        cloned.color.multiplyScalar(1.08);
      }
      if (cloned.name === 'outboard' || cloned.name === 'outboard_dark' || cloned.name === 'prop') {
        cloned.color.multiplyScalar(1.22);
        cloned.envMapIntensity = 1.32;
      }
      if (cloned.map) {
        cloned.map.colorSpace = THREE.SRGBColorSpace;
        cloned.map.anisotropy = 8;
      }
      if (cloned.normalMap) {
        cloned.normalMap.anisotropy = 8;
        const hullish = cloned.name === 'hull_weathered' || cloned.name === 'panga_hull' || (cloned.name && cloned.name.startsWith('ctr_'));
        cloned.normalScale = new THREE.Vector2(hullish ? 2.15 : 1.35, hullish ? 2.15 : 1.35);
      }
      if (cloned.roughnessMap) cloned.roughnessMap.anisotropy = 4;
      if (cloned.metalnessMap) cloned.metalnessMap.anisotropy = 4;
      if (cloned.aoMap) {
        cloned.aoMap.anisotropy = 4;
        cloned.aoMapIntensity = 0.85;
        if (obj.geometry && obj.geometry.attributes.uv && !obj.geometry.attributes.uv2) {
          obj.geometry.setAttribute('uv2', obj.geometry.attributes.uv);
        }
      }
      if (hasVertexColors) {
        cloned.vertexColors = true;
        cloned.color.setRGB(1, 1, 1);
        cloned.needsUpdate = true;
      }
      cloned.needsUpdate = true;
      return cloned;
    };
    if (Array.isArray(obj.material)) obj.material = obj.material.map(prep);
    else if (obj.material) obj.material = prep(obj.material);
  });
  return root;
}

export async function preloadVesselModels() {
  await Promise.all(Object.entries(MODEL_URLS).map(async ([key, url]) => {
    try {
      const gltf = await loader.loadAsync(resolveUrl(url));
      repairModelGeometry(gltf.scene);
      cache.set(key, gltf);
    } catch (err) {
      console.warn('Vessel GLB unavailable, using procedural fallback:', url, err);
    }
  }));
  return {
    loaded: [...cache.keys()],
    missing: Object.keys(MODEL_URLS).filter((key) => !cache.has(key))
  };
}

export function tintSkiffHull(root, accentHex) {
  const accent = new THREE.Color(accentHex);
  root.traverse((obj) => {
    if (!obj.isMesh || !obj.material) return;
    const mats = Array.isArray(obj.material) ? obj.material : [obj.material];
    for (const mat of mats) {
      if (!mat || !mat.name) continue;
      if (obj.geometry && obj.geometry.attributes.color) {
        mat.color.copy(accent).lerp(new THREE.Color(0xffffff), 0.42);
        mat.vertexColors = true;
        mat.needsUpdate = true;
      } else if (mat.name.includes('panga_accent') || mat.name.includes('panga_hull')) {
        mat.color.copy(accent).lerp(new THREE.Color(0xffffff), 0.28);
        mat.needsUpdate = true;
      }
    }
  });
}
