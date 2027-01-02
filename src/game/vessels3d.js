// Watertight, outward-wound multi-station lofted 3D Cargo Ship (sleek tapered modern bridge,
// sculpted marine funnel, corrugated containers, lashing bridges, cranes, and flush deck upgrades),
// Sleek Curved V-Hull Somali Panga Skiff (raised dry interior deck, 3 crew, twin outboards),
// Animated 3D V-Wake Ribbons, and Steel-Truss Destination Port.

import * as THREE from 'three';
import {
  getContainerMaterial,
  getUnifiedHullMaterial,
  CARGO_HULL_TEXTURE_RANGE,
  getDeckMaterial,
  getPangaHullMaterial,
  getBridgeGlassMaterial,
  getWakeTexture,
  getBowFoamTexture
} from './textures.js';
import { cloneModel, isModelReady, tintSkiffHull } from './models.js';

// Build one closed solid from complete cross-sectional loops.
// Each loop starts at the port gunwale, runs down the port side, across the keel,
// up the starboard side, and back across the deck to the port gunwale.
// Caps share exactly the same coordinates as the boundary of the hull.
function subdivideStations(stations, steps = 3) {
  const result = [];
  const keys = Object.keys(stations[0]);
  for (let i = 0; i < stations.length - 1; i++) {
    const a = stations[i];
    const b = stations[i + 1];
    for (let k = 0; k < steps; k++) {
      const t = k / steps;
      const s = {};
      for (const key of keys) s[key] = a[key] + (b[key] - a[key]) * t;
      result.push(s);
    }
  }
  result.push({ ...stations[stations.length - 1] });
  return result;
}

function assembleClosedHull(loops, outerEdges, hullUV, deckUV) {
  const positions = [];
  const uvs = [];
  const indices = [];
  const groups = [[], []];
  const count = loops.length;
  const n = loops[0].length;

  const addVertex = (p, uv) => {
    positions.push(p[0], p[1], p[2]);
    uvs.push(uv[0], uv[1]);
    return positions.length / 3 - 1;
  };

  for (let material = 0; material < 2; material++) {
    const base = positions.length / 3;
    for (let i = 0; i < count; i++) {
      for (let j = 0; j < n; j++) {
        const p = loops[i][j];
        const u = i / (count - 1);
        const sideU = j <= outerEdges ? j / outerEdges : 0;
        const uv = material === 0 ? hullUV(p, u, i, sideU) : deckUV(p, u);
        addVertex(p, uv);
      }
    }
    const startEdge = material === 0 ? 0 : outerEdges;
    const endEdge = material === 0 ? outerEdges : n;
    for (let i = 0; i < count - 1; i++) {
      for (let j = startEdge; j < endEdge; j++) {
        const jn = (j + 1) % n;
        const a = base + i * n + j;
        const b = base + (i + 1) * n + j;
        const c = base + (i + 1) * n + jn;
        const d = base + i * n + jn;
        groups[material].push(a, d, b, b, d, c);
      }
    }
  }

  // Closed stern and bow caps. Both vessels have convex end sections.
  // A center fan connects every boundary edge to an interior point without
  // creating zero-area triangles between collinear points along the perimeter.
  for (const end of [0, count - 1]) {
    const loop = loops[end];
    const center = [0, 0, 0];
    for (const p of loop) {
      center[0] += p[0] / n;
      center[1] += p[1] / n;
      center[2] += p[2] / n;
    }
    const capUV = p => hullUV(p, end === 0 ? 0.08 : 0.92, end, 0.5, true);
    const centerIndex = addVertex(center, capUV(center));
    const base = positions.length / 3;
    for (const p of loop) addVertex(p, capUV(p));
    for (let j = 0; j < n; j++) {
      const jn = (j + 1) % n;
      if (end === 0) groups[0].push(centerIndex, base + jn, base + j);
      else groups[0].push(centerIndex, base + j, base + jn);
    }
  }

  // Keep only vertices that are actually used. Unused vertices would otherwise
  // receive zero-length normals from computeVertexNormals().
  const remap = new Map();
  const compactPositions = [];
  const compactUVs = [];
  const geo = new THREE.BufferGeometry();
  for (let material = 0; material < 2; material++) {
    const start = indices.length;
    const group = groups[material];
    for (let k = 0; k < group.length; k += 3) {
      const pts = group.slice(k, k + 3).map(i => new THREE.Vector3(
        positions[i * 3], positions[i * 3 + 1], positions[i * 3 + 2]
      ));
      const area = pts[1].sub(pts[0]).cross(pts[2].sub(pts[0])).length();
      if (!Number.isFinite(area) || area < 1e-8) {
        throw new Error('Degenerate triangle in continuous hull');
      }
    }
    for (const original of group) {
      if (!remap.has(original)) {
        remap.set(original, remap.size);
        compactPositions.push(positions[original * 3], positions[original * 3 + 1], positions[original * 3 + 2]);
        compactUVs.push(uvs[original * 2], uvs[original * 2 + 1]);
      }
      indices.push(remap.get(original));
    }
    geo.addGroup(start, group.length, material);
  }
  geo.setAttribute('position', new THREE.Float32BufferAttribute(compactPositions, 3));
  geo.setAttribute('uv', new THREE.Float32BufferAttribute(compactUVs, 2));
  geo.setIndex(indices);
  geo.computeVertexNormals();

  const normals = geo.attributes.normal;
  for (let i = 0; i < normals.count; i++) {
    const x = normals.getX(i), y = normals.getY(i), z = normals.getZ(i);
    const length = Math.hypot(x, y, z);
    if (!Number.isFinite(length) || length < 1e-6) {
      throw new Error('Invalid normal in continuous hull at vertex ' + i);
    }
  }
  geo.computeBoundingBox();
  geo.computeBoundingSphere();
  return geo;
}

function symmetricLoop(starboardOuter, topFromStarboard = null) {
  // starboardOuter runs from the keel (x = 0) upward to the starboard gunwale.
  const port = starboardOuter.slice(1).reverse().map(p => [-p[0], p[1], p[2]]);
  const outer = [...port, ...starboardOuter.map(p => [...p])];
  // port gunwale -> keel -> starboard gunwale. starboardOuter includes the keel.
  // The first element of starboardOuter is the keel, so it is kept once.
  const top = topFromStarboard || [];
  return { points: [...outer, ...top], outerEdges: outer.length - 1 };
}

function buildCargoHull(stations) {
  const loops = [];
  let outerEdges = 0;
  for (const s of stations) {
    const bowFactor = Math.max(0, Math.min(1, (s.z - 14) / 12));
    const rake = s.rake || 0;
    const point = (x, y) => {
      const h = (y - s.yBottom) / (s.yTop - s.yBottom);
      return [x, y, s.z + rake * h];
    };
    const midWater = 0.95;
    const right = [];
    // Broad, rounded bilge keel-to-waterline profile.
    const lower = [
      [0, 0], [0.35, 0.01], [0.62, 0.06], [0.80, 0.18],
      [0.91, 0.36], [0.97, 0.58], [1.0, 0.80], [1.0, 1.0]
    ];
    for (const [w, h] of lower) {
      // Sharpen the underwater bow into a V section.
      const widthFactor = w + (Math.pow(h, 0.72) * (w === 0 ? 0 : 1) - w) * bowFactor * 0.65;
      const x = s.halfBeam * (h === 1 ? 1 : Math.max(0, widthFactor));
      right.push(point(x, s.yBottom + (midWater - s.yBottom) * h));
    }
    for (let k = 1; k <= 4; k++) {
      const h = k / 4;
      const x = s.halfBeam + (s.flare - s.halfBeam) * h;
      right.push(point(x, midWater + (s.yTop - midWater) * h));
    }
    const loop = symmetricLoop(right);
    loops.push(loop.points);
    outerEdges = loop.outerEdges;
  }
  return assembleClosedHull(
    loops,
    outerEdges,
    (p, u, i, sideU, cap) => {
      const v = (p[1] - CARGO_HULL_TEXTURE_RANGE.minY) /
        (CARGO_HULL_TEXTURE_RANGE.maxY - CARGO_HULL_TEXTURE_RANGE.minY);
      return [cap ? 0.5 + p[0] / 46 : u, v];
    },
    (p, u) => [0.5 + p[0] / 12.6, u * 4]
  );
}

function buildSkiffHull(stations) {
  const loops = [];
  let outerEdges = 0;
  for (const s of stations) {
    const f = s.flare;
    const right2 = [
      [0, s.yBottom],
      [s.halfBeam * 0.45, s.yBottom + (s.yTop - s.yBottom) * 0.20],
      [s.halfBeam * 0.82, s.yBottom + (s.yTop - s.yBottom) * 0.40],
      [s.halfBeam, s.yBottom + (s.yTop - s.yBottom) * 0.57],
      [(s.halfBeam + f) * 0.5, s.yBottom + (s.yTop - s.yBottom) * 0.80],
      [f, s.yTop]
    ];
    const wall = Math.min(0.15, f * 0.30);
    // Inner surface closes the hull from the starboard gunwale back to port.
    const top = [
      [f - wall * 0.45, s.yTop, s.z],
      [f - wall, s.floor, s.z],
      [0, s.floor, s.z],
      [-(f - wall), s.floor, s.z],
      [-(f - wall * 0.45), s.yTop, s.z]
    ];
    const loop = symmetricLoop(right2.map(p => [p[0], p[1], s.z]), top);
    loops.push(loop.points);
    outerEdges = loop.outerEdges;
  }
  return assembleClosedHull(
    loops,
    outerEdges,
    (p, u, i) => {
      const s = stations[i];
      return [u, THREE.MathUtils.clamp((p[1] - s.yBottom) / (s.yTop - s.yBottom), 0, 1)];
    },
    (p, u) => [0.5 + p[0] / 3, u * 3]
  );
}

// Continuous bulwark/rub-rail following the exact perimeter of a closed hull.
function createPerimeterStrip(stations, { height = 0.75, width = 0.30, sink = 0.12, outerInset = 0 } = {}) {
  const path = [
    ...stations.map(s => ({ x: s.flare, y: s.yTop, z: s.z + (s.rake || 0) })),
    ...stations.slice().reverse().map(s => ({ x: -s.flare, y: s.yTop, z: s.z + (s.rake || 0) }))
  ];
  const positions = [];
  const indices = [];
  const n = path.length;

  for (let i = 0; i < n; i++) {
    const prev = path[(i - 1 + n) % n];
    const cur = path[i];
    const next = path[(i + 1) % n];
    const normal = (a, b) => {
      const dx = b.x - a.x, dz = b.z - a.z;
      const len = Math.hypot(dx, dz) || 1;
      return [-dz / len, dx / len];
    };
    const n0 = normal(prev, cur);
    const n1 = normal(cur, next);
    let nx = n0[0] + n1[0], nz = n0[1] + n1[1];
    const len = Math.hypot(nx, nz);
    if (len < 0.001) {
      nx = cur.x >= 0 ? -1 : 1;
      nz = 0;
    } else {
      nx /= len; nz /= len;
    }
    const w = Math.min(width, Math.max(0.03, Math.abs(cur.x) * 0.45));
    const outside = outerInset;
    for (const [offset, dy] of [[-outside, -sink], [w, -sink], [w, height], [-outside, height]]) {
      positions.push(cur.x + nx * offset, cur.y + dy, cur.z + nz * offset);
    }
  }

  // The path travels forward along starboard and backward along port.
  // Use inward normals only for the outline; orient each face away from the strip center.
  for (let i = 0; i < n; i++) {
    const ni = (i + 1) % n;
    for (let j = 0; j < 4; j++) {
      const jn = (j + 1) % 4;
      const a = i * 4 + j, b = ni * 4 + j, c = ni * 4 + jn, d = i * 4 + jn;
      // Cross-section order is inward-bottom, inward-top... determine orientation below.
      indices.push(a, b, c, a, c, d);
    }
  }

  // Choose consistent outward winding using the signed volume.
  let volume = 0;
  for (let k = 0; k < indices.length; k += 3) {
    const a = indices[k] * 3, b = indices[k + 1] * 3, c = indices[k + 2] * 3;
    volume += positions[a] * (positions[b + 1] * positions[c + 2] - positions[b + 2] * positions[c + 1])
      + positions[a + 1] * (positions[b + 2] * positions[c] - positions[b] * positions[c + 2])
      + positions[a + 2] * (positions[b] * positions[c + 1] - positions[b + 1] * positions[c]);
  }
  if (volume < 0) {
    for (let k = 0; k < indices.length; k += 3) {
      [indices[k + 1], indices[k + 2]] = [indices[k + 2], indices[k + 1]];
    }
  }
  // Separate each face of the strip for crisp, flat-shaded coaming edges.
  const flatPositions = [];
  for (const index of indices) {
    flatPositions.push(positions[index * 3], positions[index * 3 + 1], positions[index * 3 + 2]);
  }
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(flatPositions, 3));
  geo.computeVertexNormals();
  return geo;
}

const WAKE_VERT = /* glsl */ `
  varying vec2 vUv;
  varying vec3 vWorldPos;
  void main() {
    vUv = uv;
    vec4 world = modelMatrix * vec4(position, 1.0);
    vWorldPos = world.xyz;
    gl_Position = projectionMatrix * viewMatrix * world;
  }
`;

const WAKE_FRAG = /* glsl */ `
  uniform sampler2D uMap;
  uniform float uScroll;
  uniform float uOpacity;
  varying vec2 vUv;
  varying vec3 vWorldPos;

  vec3 safeSceneColor(vec3 c) {
    vec3 result = vec3(0.0);
    if (abs(c.r) <= 1000000.0) result.r = c.r;
    if (abs(c.g) <= 1000000.0) result.g = c.g;
    if (abs(c.b) <= 1000000.0) result.b = c.b;
    return result;
  }

  void main() {
    float edge = smoothstep(0.0, 0.50, vUv.x) * smoothstep(1.0, 0.50, vUv.x);
    float head = smoothstep(0.0, 0.22, vUv.y);
    float tail = 1.0 - smoothstep(0.18, 1.0, vUv.y);
    vec2 foamUv = vec2(vUv.x, vUv.y * 2.8 - uScroll);
    vec4 foam = texture2D(uMap, foamUv);
    float breakup = smoothstep(0.08, 0.62, foam.a);
    float camDist = distance(cameraPosition, vWorldPos);
    float nearFade = smoothstep(2.4, 8.5, camDist);
    float alpha = edge * head * tail * breakup * foam.a * uOpacity * nearFade;
    if (alpha < 0.012) discard;
    vec3 col = mix(vec3(0.72, 0.84, 0.90), vec3(0.93, 0.97, 1.0), foam.a);
    gl_FragColor = vec4(clamp(safeSceneColor(col), vec3(0.0), vec3(12.0)), alpha);
  }
`;

const BOW_FRAG = /* glsl */ `
  uniform sampler2D uMap;
  uniform float uScroll;
  varying vec2 vUv;
  varying vec3 vWorldPos;

  vec3 safeSceneColor(vec3 c) {
    vec3 result = vec3(0.0);
    if (abs(c.r) <= 1000000.0) result.r = c.r;
    if (abs(c.g) <= 1000000.0) result.g = c.g;
    if (abs(c.b) <= 1000000.0) result.b = c.b;
    return result;
  }

  void main() {
    vec2 p = vUv * 2.0 - 1.0;
    float radial = 1.0 - smoothstep(0.18, 0.98, length(p * vec2(1.0, 1.35)));
    float bow = smoothstep(-0.15, 0.55, p.y);
    vec4 foam = texture2D(uMap, vec2(vUv.x, vUv.y + uScroll * 0.15));
    float camDist = distance(cameraPosition, vWorldPos);
    float nearFade = smoothstep(2.2, 7.5, camDist);
    float alpha = radial * bow * (0.22 + 0.78 * foam.a) * 0.42 * nearFade;
    if (alpha < 0.012) discard;
    gl_FragColor = vec4(clamp(safeSceneColor(vec3(0.90, 0.96, 0.99)), vec3(0.0), vec3(12.0)), alpha);
  }
`;

function createWakeRibbon(width, length, zStart, waterY = 0.06) {
  const segments = 36;
  const positions = [];
  const uvs = [];
  const indices = [];
  for (let i = 0; i <= segments; i++) {
    const t = i / segments;
    const z = zStart - t * length;
    const half = width * (0.045 + 0.34 * Math.pow(t, 0.82));
    positions.push(-half, waterY, z, 0, waterY + 0.01, z, half, waterY, z);
    uvs.push(0, t, 0.5, t, 1, t);
  }
  for (let i = 0; i < segments; i++) {
    const a = i * 3;
    indices.push(a, a + 3, a + 1, a + 1, a + 3, a + 4);
    indices.push(a + 1, a + 4, a + 2, a + 2, a + 4, a + 5);
  }
  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(positions, 3));
  geo.setAttribute('uv', new THREE.Float32BufferAttribute(uvs, 2));
  geo.setIndex(indices);
  const tex = getWakeTexture().clone();
  tex.wrapS = THREE.ClampToEdgeWrapping;
  tex.wrapT = THREE.RepeatWrapping;
  tex.needsUpdate = true;
  const mat = new THREE.ShaderMaterial({
    uniforms: {
      uMap: { value: tex },
      uScroll: { value: 0 },
      uOpacity: { value: 0.50 }
    },
    vertexShader: WAKE_VERT,
    fragmentShader: WAKE_FRAG,
    transparent: true,
    depthWrite: false,
    side: THREE.DoubleSide,
    toneMapped: true,
    polygonOffset: true,
    polygonOffsetFactor: -2,
    polygonOffsetUnits: -2
  });
  const mesh = new THREE.Mesh(geo, mat);
  mesh.renderOrder = 2;
  mesh.frustumCulled = false;
  mesh.onBeforeRender = () => {
    mat.uniforms.uScroll.value = tex.offset.y;
  };
  return { mesh, tex, waterY };
}

function createBowFoam(width, zBow, waterY = 0.05) {
  const geo = new THREE.CircleGeometry(1, 36);
  geo.rotateX(-Math.PI / 2);
  const tex = getBowFoamTexture();
  const mat = new THREE.ShaderMaterial({
    uniforms: {
      uMap: { value: tex },
      uScroll: { value: 0 }
    },
    vertexShader: WAKE_VERT,
    fragmentShader: BOW_FRAG,
    transparent: true,
    depthWrite: false,
    side: THREE.DoubleSide,
    toneMapped: true,
    polygonOffset: true,
    polygonOffsetFactor: -2,
    polygonOffsetUnits: -2
  });
  const mesh = new THREE.Mesh(geo, mat);
  mesh.position.set(0, waterY + 0.02, zBow);
  mesh.scale.set(width * 0.62, 1, width * 0.34);
  mesh.renderOrder = 2;
  mesh.frustumCulled = false;
  mesh.userData.waterY = waterY + 0.02;
  mesh.onBeforeRender = () => {
    mat.uniforms.uScroll.value += 0.002;
  };
  return mesh;
}

export function seatWakeOnWater(model, waveY) {
  if (!model?.root) return;
  const rootY = model.root.position.y;
  if (model.wake) {
    model.wake.mesh.position.y = waveY + 0.16 - rootY - model.wake.waterY;
  }
  if (model.bowFoam) {
    const base = model.bowFoam.userData.waterY ?? model.bowFoam.position.y;
    model.bowFoam.position.y = waveY + 0.18 - rootY;
    model.bowFoam.userData.waterY = base;
  }
}

function createContactShadow(radiusX, radiusZ, waterY = 0.03) {
  const geo = new THREE.CircleGeometry(1, 40);
  geo.rotateX(-Math.PI / 2);
  const canvas = document.createElement('canvas');
  canvas.width = 128;
  canvas.height = 128;
  const ctx = canvas.getContext('2d');
  const grad = ctx.createRadialGradient(64, 64, 6, 64, 64, 62);
  grad.addColorStop(0, 'rgba(1, 8, 14, 0.62)');
  grad.addColorStop(0.42, 'rgba(1, 8, 14, 0.28)');
  grad.addColorStop(0.78, 'rgba(1, 8, 14, 0.08)');
  grad.addColorStop(1, 'rgba(1, 8, 14, 0)');
  ctx.fillStyle = grad;
  ctx.fillRect(0, 0, 128, 128);
  const tex = new THREE.CanvasTexture(canvas);
  const mat = new THREE.MeshBasicMaterial({
    map: tex,
    transparent: true,
    opacity: 0.64,
    depthWrite: false,
    toneMapped: false
  });
  const mesh = new THREE.Mesh(geo, mat);
  mesh.scale.set(radiusX, 1, radiusZ);
  mesh.position.y = waterY + 0.015;
  mesh.renderOrder = 1;
  return mesh;
}

function createCrewFigure(vestColor = 0x1e2730, skinColor = 0x8d6245, hasRifle = false, hasHelmet = false) {
  const g = new THREE.Group();
  const vestMat = new THREE.MeshStandardMaterial({ color: vestColor, roughness: 0.75 });
  const pantsMat = new THREE.MeshStandardMaterial({ color: 0x262c34, roughness: 0.85 });
  const skinMat = new THREE.MeshStandardMaterial({ color: skinColor, roughness: 0.65 });
  const gunMat = new THREE.MeshStandardMaterial({ color: 0x1a1e24, roughness: 0.4, metalness: 0.8 });

  const legs = new THREE.Mesh(new THREE.CylinderGeometry(0.15, 0.13, 0.64, 6), pantsMat);
  legs.position.y = 0.32;
  const torso = new THREE.Mesh(new THREE.BoxGeometry(0.40, 0.54, 0.23), vestMat);
  torso.position.y = 0.90;
  const head = new THREE.Mesh(new THREE.SphereGeometry(0.16, 8, 8), skinMat);
  head.position.y = 1.32;
  g.add(legs, torso, head);

  if (hasHelmet) {
    const helm = new THREE.Mesh(
      new THREE.SphereGeometry(0.18, 8, 6, 0, Math.PI * 2, 0, Math.PI * 0.6),
      new THREE.MeshStandardMaterial({ color: 0x2c362e, roughness: 0.55 })
    );
    helm.position.y = 1.34;
    g.add(helm);
  }
  if (hasRifle) {
    const rifle = new THREE.Mesh(new THREE.BoxGeometry(0.07, 0.09, 0.80), gunMat);
    rifle.position.set(0.21, 0.94, 0.32);
    g.add(rifle);
  }
  return g;
}

export function createCargoShip(upgrades = {}, isNight = false, scale = 1.0) {
  const root = new THREE.Group();
  const unifiedHull = getUnifiedHullMaterial();
  const deckMat = getDeckMaterial();
  const whiteMat = new THREE.MeshStandardMaterial({ color: 0xcbd4dd, roughness: 0.64, metalness: 0.08 });
  const slateTrim = new THREE.MeshStandardMaterial({ color: 0x374352, roughness: 0.55, metalness: 0.35 });
  const darkMetal = new THREE.MeshStandardMaterial({ color: 0x20262e, roughness: 0.42, metalness: 0.82 });
  const chromeMat = new THREE.MeshStandardMaterial({ color: 0xd8e1e8, roughness: 0.22, metalness: 0.92 });
  const accentOrange = new THREE.MeshStandardMaterial({ color: 0xd4521e, roughness: 0.50, metalness: 0.20 });
  const glassMat = getBridgeGlassMaterial(isNight);

  // One continuous, closed hull from keel to gunwale, including both end caps.
  // Antifouling paint, boot-top stripe and upper-hull paint are UV-mapped onto it.
  const cargoStations = subdivideStations([
    { z: -18.8, halfBeam: 5.45, flare: 5.95, yBottom: -1.65, yTop: 4.30, rake: 0.0 },
    { z: -16.5, halfBeam: 5.85, flare: 6.12, yBottom: -2.05, yTop: 4.24, rake: 0.0 },
    { z: -14.0, halfBeam: 6.00, flare: 6.20, yBottom: -2.25, yTop: 4.20, rake: 0.0 },
    { z: -5.0,  halfBeam: 6.10, flare: 6.25, yBottom: -2.30, yTop: 4.18, rake: 0.0 },
    { z: 6.5,   halfBeam: 6.10, flare: 6.25, yBottom: -2.30, yTop: 4.18, rake: 0.0 },
    { z: 14.5,  halfBeam: 5.35, flare: 6.00, yBottom: -2.25, yTop: 4.45, rake: 0.0 },
    { z: 18.0,  halfBeam: 4.15, flare: 5.25, yBottom: -2.10, yTop: 4.85, rake: 0.10 },
    { z: 21.0,  halfBeam: 2.65, flare: 3.95, yBottom: -1.85, yTop: 5.25, rake: 0.35 },
    { z: 23.5,  halfBeam: 1.25, flare: 2.35, yBottom: -1.45, yTop: 5.65, rake: 0.75 },
    { z: 25.0,  halfBeam: 0.12, flare: 0.24, yBottom: -0.65, yTop: 6.05, rake: 1.80 }
  ], 2);
  const hull = new THREE.Mesh(buildCargoHull(cargoStations), [unifiedHull, deckMat]);
  hull.name = 'cargo-hull-continuous';
  hull.castShadow = true;
  hull.receiveShadow = true;
  root.add(hull);

  // Flush coaming follows the hull perimeter, including the transom and bow.
  const coaming = new THREE.Mesh(
    createPerimeterStrip(cargoStations, { height: 0.78, width: 0.30, sink: 0.20, outerInset: 0.04 }),
    whiteMat
  );
  coaming.name = 'cargo-continuous-coaming';
  coaming.castShadow = true;
  coaming.receiveShadow = true;
  root.add(coaming);

  for (const side of [-1, 1]) {
    const anchor = new THREE.Mesh(new THREE.BoxGeometry(0.34, 1.3, 0.8), darkMetal);
    anchor.position.set(side * 4.35, 3.6, 20.0);
    anchor.rotation.y = side * 0.48;
    root.add(anchor);
  }

  // Forecastle breakwater wall + anchor windlass winch
  const breakwater = new THREE.Mesh(new THREE.BoxGeometry(7.2, 1.35, 0.45), slateTrim);
  breakwater.position.set(0, 5.25, 16.5);
  breakwater.rotation.x = -0.25;
  const windlass = new THREE.Mesh(new THREE.CylinderGeometry(0.45, 0.45, 2.2, 10), darkMetal);
  windlass.rotation.z = Math.PI / 2;
  windlass.position.set(0, 5.65, 21.8);
  root.add(breakwater, windlass);

  // 3. Sleek Tapered Modern Accommodation & Bridge Superstructure (Aft)
  const bridgeGroup = new THREE.Group();
  bridgeGroup.position.set(0, 4.25, -13.0);

  // Tier 1 (Main accommodation with dark slate lower trim)
  const t1Trim = new THREE.Mesh(new THREE.BoxGeometry(10.7, 0.65, 8.1), slateTrim);
  t1Trim.position.set(0, 0.32, 0);
  const t1 = new THREE.Mesh(new THREE.BoxGeometry(10.4, 2.9, 7.8), whiteMat);
  t1.position.set(0, 2.0, 0);
  t1.castShadow = true;
  t1.receiveShadow = true;
  const w1 = new THREE.Mesh(new THREE.BoxGeometry(10.52, 0.44, 5.8), glassMat);
  w1.position.set(0, 2.45, 0.1);
  bridgeGroup.add(t1Trim, t1, w1);

  // Tier 2 (Stepped-in officers deck with overhang walkway)
  const t2Deck = new THREE.Mesh(new THREE.BoxGeometry(11.1, 0.22, 8.2), slateTrim);
  t2Deck.position.set(0, 3.52, 0.1);
  const t2 = new THREE.Mesh(new THREE.BoxGeometry(9.2, 2.85, 6.2), whiteMat);
  t2.position.set(0, 5.02, -0.1);
  t2.castShadow = true;
  const w2 = new THREE.Mesh(new THREE.BoxGeometry(9.32, 0.42, 4.6), glassMat);
  w2.position.set(0, 5.45, -0.05);
  bridgeGroup.add(t2Deck, t2, w2);

  // Exterior companionway stairs
  for (const side of [-1, 1]) {
    const stair = new THREE.Mesh(new THREE.BoxGeometry(0.52, 0.14, 3.6), darkMetal);
    stair.position.set(side * 5.0, 5.0, 1.55);
    stair.rotation.x = -0.68;
    bridgeGroup.add(stair);
  }

  // Tier 3 (Cantilevered Modern Navigation Bridge with angled forward window screen)
  const t3WingFloor = new THREE.Mesh(new THREE.BoxGeometry(14.0, 0.26, 4.4), slateTrim);
  t3WingFloor.position.set(0, 6.55, 0.45);
  const t3Base = new THREE.Mesh(new THREE.BoxGeometry(10.4, 1.1, 4.2), whiteMat);
  t3Base.position.set(0, 7.22, 0.35);
  const t3Top = new THREE.Mesh(new THREE.BoxGeometry(10.8, 0.52, 4.6), whiteMat);
  t3Top.position.set(0, 9.05, 0.42);
  t3Base.castShadow = true;
  t3Top.castShadow = true;

  // Recessed wraparound dark reflective glass + subtle warm amber interior glow + crisp mullions
  const bridgeGlass = new THREE.Mesh(new THREE.BoxGeometry(10.2, 1.12, 4.15), glassMat);
  bridgeGlass.position.set(0, 8.28, 0.38);
  const consoleGlow = new THREE.Mesh(
    new THREE.BoxGeometry(6.5, 0.28, 1.2),
    new THREE.MeshBasicMaterial({ color: 0xffb347, transparent: true, opacity: isNight ? 0.85 : 0.35 })
  );
  consoleGlow.position.set(0, 7.95, 1.2);
  bridgeGroup.add(t3WingFloor, t3Base, t3Top, bridgeGlass, consoleGlow);

  for (let mx = -4.2; mx <= 4.2; mx += 1.68) {
    const mullion = new THREE.Mesh(new THREE.BoxGeometry(0.13, 1.16, 4.22), slateTrim);
    mullion.position.set(mx, 8.28, 0.38);
    bridgeGroup.add(mullion);
  }

  // Twin White Satellite Radomes on Pedestals
  for (const side of [-1, 1]) {
    const dome = new THREE.Mesh(new THREE.SphereGeometry(0.58, 12, 10), whiteMat);
    dome.position.set(side * 3.3, 9.95, -0.15);
    const ped = new THREE.Mesh(new THREE.CylinderGeometry(0.24, 0.34, 0.62, 8), slateTrim);
    ped.position.set(side * 3.3, 9.52, -0.15);
    bridgeGroup.add(dome, ped);
  }

  // Tapered Signal & Radar Mast + Cross Yardarm + Spinning Slotted Radar Scanner
  const mast = new THREE.Mesh(new THREE.CylinderGeometry(0.12, 0.36, 5.8, 8), whiteMat);
  mast.position.set(0, 12.15, 0.35);
  const yard = new THREE.Mesh(new THREE.BoxGeometry(4.4, 0.14, 0.14), whiteMat);
  yard.position.set(0, 13.4, 0.35);
  bridgeGroup.add(mast, yard);

  const radarPivot = new THREE.Group();
  radarPivot.position.set(0, 14.95, 0.35);
  const radarBar = new THREE.Mesh(new THREE.BoxGeometry(3.8, 0.24, 0.34), whiteMat);
  const radarHub = new THREE.Mesh(new THREE.CylinderGeometry(0.30, 0.34, 0.42, 8), darkMetal);
  radarPivot.add(radarBar, radarHub);
  bridgeGroup.add(radarPivot);

  // Sculpted Tapered Marine Funnel (aerodynamic cylinder/trapezoid casing, NOT a flat box!)
  const funnelGroup = new THREE.Group();
  funnelGroup.position.set(0, 7.6, -3.55);
  funnelGroup.rotation.x = -0.18;

  const funnelBody = new THREE.Mesh(new THREE.CylinderGeometry(1.15, 1.65, 4.6, 8), slateTrim);
  funnelBody.scale.set(0.85, 1.0, 1.35);
  funnelBody.castShadow = true;
  const funnelStripe = new THREE.Mesh(new THREE.CylinderGeometry(1.24, 1.42, 1.35, 8), accentOrange);
  funnelStripe.scale.set(0.86, 1.0, 1.36);
  funnelStripe.position.y = 0.65;
  const funnelCowl = new THREE.Mesh(new THREE.CylinderGeometry(1.18, 1.24, 0.85, 8), darkMetal);
  funnelCowl.scale.set(0.86, 1.0, 1.36);
  funnelCowl.position.y = 2.45;
  funnelGroup.add(funnelBody, funnelStripe, funnelCowl);

  for (const ex of [-0.42, 0.42]) {
    const pipe = new THREE.Mesh(new THREE.CylinderGeometry(0.24, 0.28, 1.0, 8), darkMetal);
    pipe.position.set(ex, 3.05, -0.15);
    funnelGroup.add(pipe);
  }
  bridgeGroup.add(funnelGroup);

  // HDR Bloom-Ready Navigation Lights
  const navRed = new THREE.Mesh(
    new THREE.SphereGeometry(0.25, 8, 8),
    new THREE.MeshBasicMaterial({ color: new THREE.Color(2.6, 0.15, 0.15) })
  );
  navRed.position.set(-6.95, 7.05, 0.45);
  const navGreen = new THREE.Mesh(
    new THREE.SphereGeometry(0.25, 8, 8),
    new THREE.MeshBasicMaterial({ color: new THREE.Color(0.15, 2.6, 0.45) })
  );
  navGreen.position.set(6.95, 7.05, 0.45);
  const navMast = new THREE.Mesh(
    new THREE.SphereGeometry(0.22, 8, 8),
    new THREE.MeshBasicMaterial({ color: new THREE.Color(2.4, 2.2, 1.7) })
  );
  navMast.position.set(0, 15.35, 0.35);
  bridgeGroup.add(navRed, navGreen, navMast);

  // Enclosed Orange Lifeboats nestled cleanly in davits
  const boatGeo = new THREE.CapsuleGeometry(0.72, 2.4, 6, 10);
  boatGeo.rotateX(Math.PI / 2);
  // Capsule poles contain triangles whose vertices coincide. Remove those
  // zero-area triangles while retaining the capsule's original vertex normals.
  const boatPositions = boatGeo.attributes.position;
  const boatIndices = [];
  for (let i = 0; i < boatGeo.index.count; i += 3) {
    const ids = [0, 1, 2].map(k => boatGeo.index.getX(i + k));
    const [a, b, c] = ids.map(id => new THREE.Vector3().fromBufferAttribute(boatPositions, id));
    if (b.sub(a).cross(c.sub(a)).lengthSq() > 1e-16) boatIndices.push(...ids);
  }
  boatGeo.setIndex(boatIndices);
  for (const side of [-1, 1]) {
    const lb = new THREE.Mesh(boatGeo, accentOrange);
    lb.position.set(side * 5.65, 4.35, 0.15);
    lb.castShadow = true;
    const d1 = new THREE.Mesh(new THREE.BoxGeometry(0.22, 1.4, 0.22), whiteMat);
    d1.position.set(side * 5.3, 4.05, 1.3);
    const d2 = d1.clone();
    d2.position.z = -1.0;
    bridgeGroup.add(lb, d1, d2);
  }

  root.add(bridgeGroup);

  // 4. Stacked Corrugated Shipping Containers + Steel Lashing Bridges
  const colors = ['blue', 'green', 'orange', 'red', 'slate'];
  const containerGeo = new THREE.BoxGeometry(2.72, 2.52, 6.85);
  const zRows = [-4.2, 3.3, 10.8];
  const xCols = [-3.22, 0, 3.22];
  let cIdx = 0;
  for (let rz = 0; rz < zRows.length; rz++) {
    for (let cx = 0; cx < xCols.length; cx++) {
      const stackH = rz === 2 ? 1 : (cx === 1 ? 2 : 1 + ((rz + cx) % 2));
      for (let sy = 0; sy < stackH; sy++) {
        const mat = getContainerMaterial(colors[(cIdx++) % colors.length]);
        const box = new THREE.Mesh(containerGeo, mat);
        box.position.set(xCols[cx], 5.60 + sy * 2.56, zRows[rz]);
        box.castShadow = true;
        box.receiveShadow = true;
        root.add(box);
      }
    }
  }

  // Steel lashing bridges between container bays
  for (const lz of [-0.45, 7.05]) {
    const bridge = new THREE.Mesh(new THREE.BoxGeometry(10.8, 0.28, 0.55), slateTrim);
    bridge.position.set(0, 6.8, lz);
    root.add(bridge);
  }

  // Tapered Deck Cargo Crane
  const craneGroup = new THREE.Group();
  craneGroup.position.set(0, 4.3, -0.45);
  const cranePed = new THREE.Mesh(new THREE.CylinderGeometry(0.62, 0.92, 5.4, 12), accentOrange);
  cranePed.position.y = 2.7;
  const craneCab = new THREE.Mesh(new THREE.BoxGeometry(1.6, 1.7, 2.1), accentOrange);
  craneCab.position.set(0, 5.9, -0.2);
  const craneBoom = new THREE.Mesh(new THREE.BoxGeometry(0.42, 0.50, 11.5), accentOrange);
  craneBoom.position.set(0, 8.3, 4.6);
  craneBoom.rotation.x = -0.34;
  const cable = new THREE.Mesh(new THREE.CylinderGeometry(0.04, 0.04, 5.8, 6), darkMetal);
  cable.position.set(0, 7.3, 9.5);
  craneGroup.add(cranePed, craneCab, craneBoom, cable);
  root.add(craneGroup);

  const proceduralVisuals = root.children.slice();
  let visualRadar = radarPivot;
  if (isModelReady('cargoShip')) {
    const gltfShip = cloneModel('cargoShip');
    if (gltfShip) {
      for (const child of proceduralVisuals) child.visible = false;
      gltfShip.name = 'cargo-ship-glb';
      root.add(gltfShip);
      const gltfRadar = gltfShip.getObjectByName('radarPivot');
      if (gltfRadar) visualRadar = gltfRadar;
    }
  }

  // === DYNAMIC VISIBLE UPGRADES (Flush-mounted, zero floating gaps!) ===
  const turrets = [];

  // 1. Concertina Razor-Wire Coils seated directly on gunwale coamings
  const wireLvl = upgrades.barbedWire || 0;
  if (wireLvl > 0) {
    const wireMat = new THREE.MeshStandardMaterial({ color: 0xe2ebf2, roughness: 0.18, metalness: 0.96 });
    const spacing = Math.max(1.15, 2.4 - wireLvl * 0.42);
    const coilGeo = new THREE.TorusGeometry(0.42 + wireLvl * 0.05, 0.052, 6, 14);
    for (const side of [-1, 1]) {
      for (let z = -15.5; z <= 13.5; z += spacing) {
        const coil = new THREE.Mesh(coilGeo, wireMat);
        coil.position.set(side * 6.08, 5.26, z);
        coil.rotation.y = Math.PI / 2 + (z % 2) * 0.25;
        root.add(coil);
      }
    }
  }

  // 2. Tripod M2 .50 Cal Deck Turrets
  const turretCount = Math.max(1, upgrades.turrets || 1);
  const turretSpots = [
    [0, 5.75, 20.8],
    [-6.1, 11.2, -12.5],
    [6.1, 11.2, -12.5],
    [0, 13.6, -12.2]
  ];
  const ammoGreen = new THREE.MeshStandardMaterial({ color: 0x3b4d32, roughness: 0.65 });
  for (let i = 0; i < Math.min(turretCount, turretSpots.length); i++) {
    const [tx, ty, tz] = turretSpots[i];
    const mount = new THREE.Group();
    mount.position.set(tx, ty, tz);

    let swivel = null;
    let muzzleOffset = new THREE.Vector3(0, 0.28, 2.75);
    if (isModelReady('turret')) {
      const gun = cloneModel('turret');
      if (gun) {
        swivel = gun.getObjectByName('swivel') || gun;
        const muzzle = gun.getObjectByName('muzzle');
        mount.add(gun);
        if (muzzle && swivel) {
          muzzle.updateWorldMatrix(true, false);
          swivel.updateWorldMatrix(true, false);
          muzzle.getWorldPosition(muzzleOffset);
          swivel.worldToLocal(muzzleOffset);
        }
      }
    }
    if (!swivel) {
      const ped = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.46, 0.95, 10), darkMetal);
      mount.add(ped);

      swivel = new THREE.Group();
      swivel.position.y = 0.60;
      const shield = new THREE.Mesh(new THREE.BoxGeometry(1.42, 0.92, 0.14), darkMetal);
      shield.position.set(0, 0.22, 0.35);
      const receiver = new THREE.Mesh(new THREE.BoxGeometry(0.32, 0.34, 1.1), darkMetal);
      receiver.position.set(0, 0.26, 0.55);
      const barrel = new THREE.Mesh(new THREE.CylinderGeometry(0.065, 0.095, 2.35, 8), chromeMat);
      barrel.rotation.x = Math.PI / 2;
      barrel.position.set(0, 0.28, 1.55);
      const ammoBox = new THREE.Mesh(new THREE.BoxGeometry(0.28, 0.32, 0.42), ammoGreen);
      ammoBox.position.set(-0.34, 0.22, 0.55);
      swivel.add(shield, receiver, barrel, ammoBox);
      mount.add(swivel);
    }

    root.add(mount);
    turrets.push({ mount, swivel, muzzleOffset });
  }

  // 3. Fire-Monitor Water Cannons seated on gunwales
  const waterMonitors = [];
  if ((upgrades.waterCannon || 0) > 0) {
    const redMonitorMat = new THREE.MeshStandardMaterial({ color: 0xd92626, roughness: 0.32, metalness: 0.68 });
    const monitorSpots = [
      [-5.9, 5.25, 7.2], [5.9, 5.25, 7.2],
      [-5.9, 5.25, -5.2], [5.9, 5.25, -5.2]
    ];
    const count = Math.min(4, (upgrades.waterCannon || 0) + 1);
    for (let i = 0; i < count; i++) {
      const [mx, my, mz] = monitorSpots[i];
      const mGroup = new THREE.Group();
      mGroup.position.set(mx, my, mz);
      let usedGltf = false;
      if (isModelReady('waterCannon')) {
        const cannon = cloneModel('waterCannon');
        if (cannon) {
          cannon.rotation.y = mx < 0 ? Math.PI / 2 : -Math.PI / 2;
          mGroup.add(cannon);
          usedGltf = true;
        }
      }
      if (!usedGltf) {
        const stand = new THREE.Mesh(new THREE.CylinderGeometry(0.24, 0.32, 0.9, 8), redMonitorMat);
        const elbow = new THREE.Mesh(new THREE.SphereGeometry(0.28, 8, 8), redMonitorMat);
        elbow.position.y = 0.48;
        const nozzle = new THREE.Mesh(new THREE.CylinderGeometry(0.10, 0.19, 1.25, 8), chromeMat);
        nozzle.rotation.z = mx < 0 ? Math.PI / 2.5 : -Math.PI / 2.5;
        nozzle.position.set(mx < 0 ? -0.45 : 0.45, 0.55, 0);
        mGroup.add(stand, elbow, nozzle);
      }
      root.add(mGroup);
      waterMonitors.push(mGroup);
    }
  }

  // 4. Flush Bolted Hull Armor Plates
  if ((upgrades.hullArmor || 0) > 0) {
    const armorMat = new THREE.MeshStandardMaterial({ color: 0x353f4b, roughness: 0.38, metalness: 0.88 });
    const platesPerSide = 2 + (upgrades.hullArmor || 0);
    for (const side of [-1, 1]) {
      for (let i = 0; i < platesPerSide; i++) {
        const z = -11 + (i * 22) / Math.max(1, platesPerSide - 1);
        const plate = new THREE.Mesh(new THREE.BoxGeometry(0.24, 2.2, 3.9), armorMat);
        plate.position.set(side * 6.24, 2.6, z);
        root.add(plate);
      }
    }
  }

  // 5. LRAD Acoustic Dish
  let lradRing = null;
  if ((upgrades.lrad || 0) > 0) {
    const lradGroup = new THREE.Group();
    lradGroup.position.set(0, 14.0, -10.5);
    const dish = new THREE.Mesh(new THREE.CylinderGeometry(0.95, 0.62, 0.34, 18), whiteMat);
    dish.rotation.x = Math.PI / 2;
    lradGroup.add(dish);
    lradRing = new THREE.Mesh(
      new THREE.RingGeometry(1.1, 1.45, 24),
      new THREE.MeshBasicMaterial({ color: new THREE.Color(0.4, 2.2, 2.8), side: THREE.DoubleSide, transparent: true, opacity: 0.0 })
    );
    lradRing.position.z = 0.45;
    lradGroup.add(lradRing);
    root.add(lradGroup);
  }

  // 6. Flare Countermeasure Pods
  if ((upgrades.flares || 0) > 0) {
    for (const side of [-1, 1]) {
      const pod = new THREE.Mesh(new THREE.BoxGeometry(0.68, 0.55, 0.92), darkMetal);
      pod.position.set(side * 6.5, 11.2, -13.6);
      pod.rotation.z = side * -0.4;
      root.add(pod);
    }
  }

  // 7. Armed Security Team
  const secLvl = upgrades.securityTeam || 0;
  if (secLvl > 0) {
    const spots = [
      [-5.1, 4.35, 11.5], [5.1, 4.35, 11.5],
      [-5.1, 4.35, -4.5], [5.1, 4.35, -4.5],
      [-4.6, 7.8, -10.6], [4.6, 7.8, -10.6]
    ];
    for (let i = 0; i < Math.min(secLvl * 2, spots.length); i++) {
      const [sx, sy, sz] = spots[i];
      const guard = createCrewFigure(0x1f2830, 0xc99c7b, true, true);
      guard.position.set(sx, sy, sz);
      root.add(guard);
    }
  }

  // Night Searchlights
  const searchlights = [];
  if (isNight) {
    const coneMat = new THREE.MeshBasicMaterial({
      color: 0xdff2ff, transparent: true, opacity: 0.14, depthWrite: false, side: THREE.DoubleSide
    });
    for (const side of [-1, 1]) {
      const pivot = new THREE.Group();
      pivot.position.set(side * 5.6, 13.4, -10.8);
      const spot = new THREE.SpotLight(0xdff2ff, 140, 160, Math.PI / 6.5, 0.45, 1.25);
      const target = new THREE.Object3D();
      target.position.set(side * 18, -12, 52);
      pivot.add(target);
      spot.target = target;
      pivot.add(spot);

      const coneGeo = new THREE.ConeGeometry(9.0, 62, 16, 1, true);
      coneGeo.translate(0, -31, 0);
      coneGeo.rotateX(-Math.PI / 2);
      const cone = new THREE.Mesh(coneGeo, coneMat);
      cone.lookAt(target.position);
      pivot.add(cone);

      root.add(pivot);
      searchlights.push({ pivot, side });
    }
  }

  const wake = createWakeRibbon(22, 54, -19.4, 0.82);
  const bowFoam = createBowFoam(8.4, 23.6, 0.82);
  const contact = createContactShadow(7.2, 21.5, 0.80);
  root.add(wake.mesh, bowFoam, contact);
  root.scale.setScalar(scale);

  return {
    root,
    radarPivot: visualRadar,
    turrets,
    waterMonitors,
    lradRing,
    searchlights,
    wake,
    bowFoam,
    contact,
    funnelOffset: new THREE.Vector3(0, 15.6 * scale, -16.8 * scale),
    length: 46 * scale,
    beam: 12.6 * scale
  };
}

export function createPirateSkiff(upgrades = {}, variant = 'enemy') {
  const root = new THREE.Group();
  const accent = variant === 'player' ? '#1d6b78'
    : variant === 'wingman' ? '#2c6b4f'
    : variant === 'rusher' ? '#d97706'
    : variant === 'rpg' ? '#3f6212'
    : variant === 'heavy' ? '#1f2933'
    : variant === 'escort' ? '#1e3a5f'
    : '#8a3a2a';
  const hullMat = getPangaHullMaterial(accent);
  const deckWoodMat = new THREE.MeshStandardMaterial({ color: 0x6b5640, roughness: 0.82 });
  const gunwaleMat = new THREE.MeshStandardMaterial({ color: 0x1d232b, roughness: 0.55, metalness: 0.35 });
  const motorMat = new THREE.MeshStandardMaterial({ color: 0x1b2028, roughness: 0.35, metalness: 0.82 });
  const jerryMat = new THREE.MeshStandardMaterial({ color: 0xc23028, roughness: 0.48, metalness: 0.25 });

  // Single closed V-hull: outer sides, transom, bow and raised cockpit floor
  // are parts of the same mesh, with no opening beneath the interior.
  const skiffStations = subdivideStations([
    { z: -3.5, halfBeam: 1.15, flare: 1.28, yBottom: -0.22, yTop: 1.32, floor: 1.32 },
    { z: -3.32, halfBeam: 1.16, flare: 1.29, yBottom: -0.225, yTop: 1.32, floor: 1.04 },
    { z: -1.6, halfBeam: 1.26, flare: 1.40, yBottom: -0.26, yTop: 1.36, floor: 1.04 },
    { z:  0.6, halfBeam: 1.22, flare: 1.38, yBottom: -0.24, yTop: 1.40, floor: 1.06 },
    { z:  2.4, halfBeam: 0.90, flare: 1.14, yBottom: -0.14, yTop: 1.50, floor: 1.14 },
    { z:  3.0, halfBeam: 0.70, flare: 0.92, yBottom: -0.04, yTop: 1.58, floor: 1.22 },
    { z:  3.2, halfBeam: 0.63, flare: 0.85, yBottom: -0.01, yTop: 1.60, floor: 1.60 },
    { z:  3.9, halfBeam: 0.40, flare: 0.60, yBottom:  0.10, yTop: 1.68, floor: 1.68 },
    { z:  4.9, halfBeam: 0.06, flare: 0.11, yBottom:  0.42, yTop: 1.78, floor: 1.78 }
  ], 2);
  const hullMesh = new THREE.Mesh(buildSkiffHull(skiffStations), [hullMat, deckWoodMat]);
  hullMesh.name = 'skiff-hull-continuous';
  hullMesh.castShadow = true;
  hullMesh.receiveShadow = true;
  root.add(hullMesh);

  // Continuous dark rub-rail wrapped around both gunwales, bow and transom.
  const rubRail = new THREE.Mesh(
    createPerimeterStrip(skiffStations, { height: 0.045, width: 0.075, sink: 0.14, outerInset: 0.055 }),
    gunwaleMat
  );
  rubRail.name = 'skiff-continuous-rub-rail';
  root.add(rubRail);

  for (const [bz, bw] of [[-2.0, 2.22], [0.0, 2.35], [1.75, 2.05]]) {
    const bench = new THREE.Mesh(new THREE.BoxGeometry(bw, 0.14, 0.42), deckWoodMat);
    bench.position.set(0, 1.22, bz);
    root.add(bench);
  }

  // Red fuel jerrycans strapped amidships
  for (const jx of [-0.62, -0.28]) {
    const jerry = new THREE.Mesh(new THREE.BoxGeometry(0.26, 0.48, 0.36), jerryMat);
    jerry.position.set(jx, 1.36, -0.95);
    root.add(jerry);
  }

  // Flush Twin or Single Outboard Motors mounted cleanly on stern transom
  const outLvl = upgrades.outboards || 1;
  const motorCount = outLvl >= 2 ? 2 : 1;
  for (let i = 0; i < motorCount; i++) {
    const mx = motorCount === 2 ? (i === 0 ? -0.48 : 0.48) : 0;
    const cowling = new THREE.Mesh(new THREE.BoxGeometry(0.42, 0.56, 0.72), motorMat);
    cowling.position.set(mx, 1.36, -3.78);
    const shaft = new THREE.Mesh(new THREE.BoxGeometry(0.18, 1.05, 0.30), motorMat);
    shaft.position.set(mx, 0.62, -3.82);
    const bracket = new THREE.Mesh(new THREE.BoxGeometry(0.34, 0.34, 0.40), motorMat);
    bracket.position.set(mx, 1.10, -3.56);
    root.add(cowling, shaft, bracket);
  }

  // 3 Sculpted Articulated Crew Figures
  const crewTint = variant === 'player' ? 0x243648 : variant === 'wingman' ? 0x244234 : 0x453022;
  const helmsman = createCrewFigure(crewTint, 0x6b452e, false, false);
  helmsman.position.set(0.22, 1.08, -2.25);
  const bowGunner = createCrewFigure(crewTint, 0x6b452e, false, false);
  bowGunner.position.set(0, 1.12, 1.65);
  const rpgCrew = createCrewFigure(crewTint, 0x6b452e, true, false);
  rpgCrew.position.set(0.45, 1.08, -0.45);
  root.add(helmsman, bowGunner, rpgCrew);

  // Pintle-Mounted Bow Heavy Machine Gun
  const gunPivot = new THREE.Group();
  gunPivot.position.set(0, 1.98, 2.75);
  const post = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.16, 0.65, 6), motorMat);
  post.position.y = -0.30;
  const gunBody = new THREE.Mesh(new THREE.BoxGeometry(0.18, 0.22, 0.75), motorMat);
  gunBody.position.z = 0.20;
  const gunBarrel = new THREE.Mesh(new THREE.CylinderGeometry(0.045, 0.06, 1.5, 6), motorMat);
  gunBarrel.rotation.x = Math.PI / 2;
  gunBarrel.position.z = 0.95;
  gunPivot.add(post, gunBody, gunBarrel);
  root.add(gunPivot);

  const proceduralSkiffVisuals = root.children.filter((child) => child !== gunPivot);
  let visualGun = gunPivot;
  if (isModelReady('pirateSkiff')) {
    const gltfSkiff = cloneModel('pirateSkiff');
    if (gltfSkiff) {
      for (const child of proceduralSkiffVisuals) child.visible = false;
      tintSkiffHull(gltfSkiff, accent);
      const motorL = gltfSkiff.getObjectByName('motor_L');
      if (motorL && motorCount < 2) motorL.visible = false;
      const gltfGun = gltfSkiff.getObjectByName('gunPivot');
      if (gltfGun) {
        gunPivot.visible = false;
        visualGun = gltfGun;
      }
      gltfSkiff.name = 'pirate-skiff-glb';
      root.add(gltfSkiff);
    }
  }

  // Reinforced hull rub-rails if upgraded
  if ((upgrades.skiffHull || 0) > 0) {
    for (const side of [-1, 1]) {
      const strip = new THREE.Mesh(new THREE.BoxGeometry(0.14, 0.34, 5.2), gunwaleMat);
      strip.position.set(side * 1.38, 1.02, -0.2);
      root.add(strip);
    }
  }

  // Aluminum boarding ladder if grapples upgraded
  if ((upgrades.grapples || 0) > 0) {
    const ladMat = new THREE.MeshStandardMaterial({ color: 0xd4dde6, roughness: 0.3, metalness: 0.9 });
    const ladder = new THREE.Mesh(new THREE.BoxGeometry(0.12, 0.38, 3.8), ladMat);
    ladder.position.set(-1.38, 1.24, 0.2);
    root.add(ladder);
  }

  const wake = createWakeRibbon(5.6, 16.5, -3.85, 0.46);
  const bowFoam = createBowFoam(2.15, 4.15, 0.46);
  const contact = createContactShadow(1.55, 4.1, 0.44);
  root.add(wake.mesh, bowFoam, contact);

  // Archetype silhouettes so raiders, rushers, RPG gunboats, heavies and escorts read at a glance.
  if (variant === 'rusher') {
    const stripeMat = new THREE.MeshStandardMaterial({ color: 0xfbbf24, roughness: 0.45 });
    for (const side of [-1, 1]) {
      const stripe = new THREE.Mesh(new THREE.BoxGeometry(0.08, 0.16, 4.6), stripeMat);
      stripe.position.set(side * 1.34, 1.18, -0.1);
      root.add(stripe);
    }
  } else if (variant === 'rpg') {
    const tubeMat = new THREE.MeshStandardMaterial({ color: 0x3a4630, roughness: 0.4, metalness: 0.55 });
    const tube = new THREE.Mesh(new THREE.CylinderGeometry(0.11, 0.13, 2.3, 8), tubeMat);
    tube.rotation.x = Math.PI / 2.4;
    tube.position.set(0.55, 2.05, -0.15);
    const warhead = new THREE.Mesh(new THREE.ConeGeometry(0.16, 0.38, 8), new THREE.MeshStandardMaterial({ color: 0xb45309, roughness: 0.4 }));
    warhead.rotation.x = Math.PI / 2.4;
    warhead.position.set(0.55, 2.55, 0.85);
    root.add(tube, warhead);
  } else if (variant === 'heavy') {
    const plateMat = new THREE.MeshStandardMaterial({ color: 0x111827, roughness: 0.42, metalness: 0.78 });
    for (const side of [-1, 1]) {
      const plate = new THREE.Mesh(new THREE.BoxGeometry(0.16, 0.72, 5.4), plateMat);
      plate.position.set(side * 1.42, 1.05, -0.15);
      root.add(plate);
    }
    const shield = new THREE.Mesh(new THREE.BoxGeometry(1.15, 0.7, 0.12), plateMat);
    shield.position.set(0, 2.15, 2.35);
    root.add(shield);
    root.scale.setScalar(1.18);
  } else if (variant === 'escort') {
    const bandMat = new THREE.MeshStandardMaterial({ color: 0xe5e7eb, roughness: 0.4 });
    const band = new THREE.Mesh(new THREE.BoxGeometry(2.5, 0.18, 0.7), bandMat);
    band.position.set(0, 1.28, 0.4);
    root.add(band);
  }

  return { root, gunPivot: visualGun, wake, bowFoam, contact };
}

export function createDestinationPort(distanceZ) {
  const port = new THREE.Group();
  port.position.set(0, 0, distanceZ + 95);

  const concreteMat = new THREE.MeshStandardMaterial({ color: 0x8a877d, roughness: 0.92, metalness: 0.05 });
  const craneRed = new THREE.MeshStandardMaterial({ color: 0xc23329, roughness: 0.45, metalness: 0.55 });
  const whiteMat = new THREE.MeshStandardMaterial({ color: 0xd8e0e8, roughness: 0.55 });
  const darkSteel = new THREE.MeshStandardMaterial({ color: 0x2a313a, roughness: 0.45, metalness: 0.8 });

  const mainQuay = new THREE.Mesh(new THREE.BoxGeometry(280, 10, 62), concreteMat);
  mainQuay.position.set(0, 2.5, 42);
  mainQuay.receiveShadow = true;
  port.add(mainQuay);

  for (const side of [-1, 1]) {
    const pier = new THREE.Mesh(new THREE.BoxGeometry(34, 7.5, 138), concreteMat);
    pier.position.set(side * 116, 1.5, -24);
    port.add(pier);
  }

  for (const cx of [-72, 0, 72]) {
    if (isModelReady('portCrane')) {
      const gltfCrane = cloneModel('portCrane');
      if (gltfCrane) {
        gltfCrane.position.set(cx, 7.5, 22);
        gltfCrane.rotation.y = Math.PI;
        port.add(gltfCrane);
        continue;
      }
    }
    const crane = new THREE.Group();
    crane.position.set(cx, 7.5, 22);
    const legGeo = new THREE.BoxGeometry(1.9, 36, 1.9);
    for (const lx of [-7.5, 7.5]) {
      for (const lz of [-4.5, 4.5]) {
        const leg = new THREE.Mesh(legGeo, craneRed);
        leg.position.set(lx, 18, lz);
        crane.add(leg);
      }
    }
    const cross1 = new THREE.Mesh(new THREE.BoxGeometry(17.5, 2.2, 11), craneRed);
    cross1.position.set(0, 26, 0);
    const boom = new THREE.Mesh(new THREE.BoxGeometry(3.0, 2.4, 54), whiteMat);
    boom.position.set(0, 28.5, -14);
    const trolley = new THREE.Mesh(new THREE.BoxGeometry(4.2, 2.2, 4.2), darkSteel);
    trolley.position.set(0, 26.2, -24);
    crane.add(cross1, boom, trolley);
    port.add(crane);
  }

  const colors = ['blue', 'green', 'orange', 'red', 'slate'];
  for (let i = 0; i < 14; i++) {
    const box = new THREE.Mesh(new THREE.BoxGeometry(6, 4.5, 13), getContainerMaterial(colors[i % colors.length]));
    box.position.set(-96 + i * 14.5, 9.8, 52);
    port.add(box);
  }

  const lhBase = new THREE.Mesh(new THREE.CylinderGeometry(3.2, 5.0, 30, 16), whiteMat);
  lhBase.position.set(116, 19, -86);
  const lhBand = new THREE.Mesh(new THREE.CylinderGeometry(3.6, 4.2, 7.5, 16), craneRed);
  lhBand.position.set(116, 22, -86);
  const lhLamp = new THREE.Mesh(
    new THREE.SphereGeometry(2.3, 12, 12),
    new THREE.MeshBasicMaterial({ color: new THREE.Color(2.5, 2.2, 1.3) })
  );
  lhLamp.position.set(116, 35.5, -86);
  port.add(lhBase, lhBand, lhLamp);

  const beaconLight = new THREE.PointLight(0xffe088, 180, 240, 1.4);
  beaconLight.position.set(116, 36, -86);
  port.add(beaconLight);

  const buoys = [];
  for (let i = 0; i < 3; i++) {
    const bz = -115 - i * 48;
    for (const side of [-1, 1]) {
      const b = new THREE.Group();
      b.position.set(side * 46, 0.5, bz);
      const col = side < 0 ? 0xff3333 : 0x22ee66;
      const body = new THREE.Mesh(new THREE.CylinderGeometry(1.0, 1.5, 2.8, 10), new THREE.MeshStandardMaterial({ color: col, roughness: 0.45 }));
      const bulb = new THREE.Mesh(
        new THREE.SphereGeometry(0.6, 8, 8),
        new THREE.MeshBasicMaterial({ color: side < 0 ? new THREE.Color(2.4, 0.2, 0.2) : new THREE.Color(0.2, 2.4, 0.5) })
      );
      bulb.position.y = 2.1;
      b.add(body, bulb);
      port.add(b);
      buoys.push(b);
    }
  }

  return { root: port, lhLamp, beaconLight, buoys };
}
