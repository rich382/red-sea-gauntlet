// Watertight, outward-wound multi-station lofted 3D Cargo Ship (sleek tapered modern bridge,
// sculpted marine funnel, corrugated containers, lashing bridges, cranes, and flush deck upgrades),
// Sleek Curved V-Hull Somali Panga Skiff (raised dry interior deck, 3 crew, twin outboards),
// Animated 3D V-Wake Ribbons, and Steel-Truss Destination Port.

import * as THREE from 'three';
import {
  getContainerMaterial,
  getHullSteelMaterial,
  getDeckMaterial,
  getPangaHullMaterial,
  getBridgeGlassMaterial,
  getWakeTexture
} from './textures.js';

// Watertight outward-wound lofted marine hull builder.
// Cross-section ring j = 0..6 runs from port gunwale (-X) -> port mid -> port bilge -> keel (0) -> stbd bilge -> stbd mid -> stbd gunwale (+X).
// With stations i increasing along +Z (stern -> bow), (a, d, b) and (b, d, c) wind strictly OUTWARD!
function buildLoftedHull(stations, capTop = true) {
  const cols = 7;
  const positions = [];
  const uvs = [];
  const indices = [];

  for (let i = 0; i < stations.length; i++) {
    const s = stations[i];
    const u = i / (stations.length - 1);
    const hb = s.halfBeam;
    const fl = s.flare ?? hb;
    const kh = s.keelHalf ?? hb * 0.45;
    const yMid = s.yBottom + (s.yTop - s.yBottom) * 0.52;
    const yBilge = s.yBottom + (s.yTop - s.yBottom) * 0.16;

    const ring = [
      [-fl, s.yTop],
      [-hb, yMid],
      [-kh, yBilge],
      [0, s.yBottom],
      [kh, yBilge],
      [hb, yMid],
      [fl, s.yTop]
    ];

    for (let j = 0; j < cols; j++) {
      positions.push(ring[j][0], ring[j][1], s.z);
      // Clean horizontal UV mapping along hull length (u) and vertical (v from top=0 to keel=1)
      const v = Math.abs(j - 3) === 3 ? 0.0 : Math.abs(j - 3) === 2 ? 0.42 : Math.abs(j - 3) === 1 ? 0.78 : 1.0;
      uvs.push(u * 2.0, v);
    }
  }

  for (let i = 0; i < stations.length - 1; i++) {
    for (let j = 0; j < cols - 1; j++) {
      const a = i * cols + j;
      const b = (i + 1) * cols + j;
      const c = (i + 1) * cols + (j + 1);
      const d = i * cols + (j + 1);
      // Strictly OUTWARD-facing normals!
      indices.push(a, d, b);
      indices.push(b, d, c);
    }
  }

  // Solid enclosed transom stern cap at station 0 (normal facing -Z)
  const s0 = stations[0];
  const sternBase = positions.length / 3;
  positions.push(0, (s0.yBottom + s0.yTop) * 0.55, s0.z);
  uvs.push(0.5, 0.5);
  for (let j = 0; j < cols; j++) {
    positions.push(positions[j * 3], positions[j * 3 + 1], positions[j * 3 + 2]);
    uvs.push(j / (cols - 1), 0.5);
  }
  for (let j = 0; j < cols - 1; j++) {
    indices.push(sternBase, sternBase + 1 + j + 1, sternBase + 1 + j);
  }

  // Optional solid flat deck cap (normal facing +Y)
  if (capTop) {
    const deckBase = positions.length / 3;
    for (let i = 0; i < stations.length; i++) {
      const s = stations[i];
      const fl = s.flare ?? s.halfBeam;
      const u = i / (stations.length - 1);
      positions.push(-fl, s.yTop, s.z);
      uvs.push(0, u * 3);
      positions.push(fl, s.yTop, s.z);
      uvs.push(1, u * 3);
    }
    for (let i = 0; i < stations.length - 1; i++) {
      const l0 = deckBase + i * 2;
      const r0 = l0 + 1;
      const l1 = l0 + 2;
      const r1 = l0 + 3;
      // Normal facing +Y: (-X, +Z) x (+X, 0) -> wait: (l1 - l0) = +Z, (r0 - l0) = +X; (+Z) x (+X) = +Y!
      indices.push(l0, l1, r0);
      indices.push(r0, l1, r1);
    }
  }

  const geo = new THREE.BufferGeometry();
  geo.setAttribute('position', new THREE.Float32BufferAttribute(positions, 3));
  geo.setAttribute('uv', new THREE.Float32BufferAttribute(uvs, 2));
  geo.setIndex(indices);
  geo.computeVertexNormals();
  return geo;
}

function createWakeRibbon(width, length, zStart) {
  const geo = new THREE.PlaneGeometry(width, length, 4, 10);
  geo.rotateX(-Math.PI / 2);
  geo.translate(0, 0.08, zStart - length / 2);
  const tex = getWakeTexture().clone();
  tex.needsUpdate = true;
  const mat = new THREE.MeshBasicMaterial({
    map: tex,
    transparent: true,
    opacity: 0.72,
    depthWrite: false
  });
  const mesh = new THREE.Mesh(geo, mat);
  mesh.renderOrder = 2;
  return { mesh, tex };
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
  const hullDark = getHullSteelMaterial('#1a2534', false);
  const hullRed = getHullSteelMaterial('#7a241e', false);
  const deckMat = getDeckMaterial();
  const whiteMat = new THREE.MeshStandardMaterial({ color: 0xcbd4dd, roughness: 0.64, metalness: 0.08 });
  const slateTrim = new THREE.MeshStandardMaterial({ color: 0x374352, roughness: 0.55, metalness: 0.35 });
  const darkMetal = new THREE.MeshStandardMaterial({ color: 0x20262e, roughness: 0.42, metalness: 0.82 });
  const chromeMat = new THREE.MeshStandardMaterial({ color: 0xd8e1e8, roughness: 0.22, metalness: 0.92 });
  const accentOrange = new THREE.MeshStandardMaterial({ color: 0xd4521e, roughness: 0.50, metalness: 0.20 });
  const glassMat = getBridgeGlassMaterial(isNight);

  // 1. Watertight Lofted Red Antifouling Lower Hull (below waterline)
  const lowerStations = [
    { z: -18.5, halfBeam: 4.8, flare: 5.5, keelHalf: 3.0, yBottom: -2.2, yTop: 1.05 },
    { z: -14.0, halfBeam: 5.7, flare: 6.0, keelHalf: 4.5, yBottom: -2.3, yTop: 1.05 },
    { z: -5.0,  halfBeam: 6.0, flare: 6.1, keelHalf: 5.1, yBottom: -2.3, yTop: 1.05 },
    { z: 6.5,   halfBeam: 6.0, flare: 6.1, keelHalf: 5.1, yBottom: -2.3, yTop: 1.05 },
    { z: 14.5,  halfBeam: 5.2, flare: 5.6, keelHalf: 3.6, yBottom: -2.2, yTop: 1.05 },
    { z: 19.8,  halfBeam: 3.3, flare: 3.9, keelHalf: 1.6, yBottom: -2.0, yTop: 1.05 },
    { z: 23.8,  halfBeam: 1.0, flare: 1.4, keelHalf: 0.45, yBottom: -1.6, yTop: 1.05 },
    { z: 25.5,  halfBeam: 0.14, flare: 0.20, keelHalf: 0.08, yBottom: -0.9, yTop: 1.05 }
  ];
  const lowerHull = new THREE.Mesh(buildLoftedHull(lowerStations, false), hullRed);
  lowerHull.castShadow = true;
  lowerHull.receiveShadow = true;
  root.add(lowerHull);

  // 2. Watertight Lofted Dark-Navy Steel Upper Hull with Graceful Flared Bow
  const upperStations = [
    { z: -18.8, halfBeam: 5.55, flare: 5.95, keelHalf: 5.5, yBottom: 0.98, yTop: 4.30 },
    { z: -14.0, halfBeam: 6.05, flare: 6.20, keelHalf: 6.0, yBottom: 0.98, yTop: 4.20 },
    { z: -5.0,  halfBeam: 6.15, flare: 6.25, keelHalf: 6.1, yBottom: 0.98, yTop: 4.15 },
    { z: 6.5,   halfBeam: 6.15, flare: 6.25, keelHalf: 6.1, yBottom: 0.98, yTop: 4.15 },
    { z: 14.5,  halfBeam: 5.65, flare: 6.00, keelHalf: 5.6, yBottom: 0.98, yTop: 4.45 },
    { z: 19.8,  halfBeam: 3.95, flare: 4.85, keelHalf: 3.9, yBottom: 0.98, yTop: 5.15 },
    { z: 24.0,  halfBeam: 1.55, flare: 2.40, keelHalf: 1.4, yBottom: 0.98, yTop: 5.75 },
    { z: 26.8,  halfBeam: 0.14, flare: 0.24, keelHalf: 0.12, yBottom: 0.98, yTop: 6.10 }
  ];
  const upperHull = new THREE.Mesh(buildLoftedHull(upperStations, true), hullDark);
  upperHull.castShadow = true;
  upperHull.receiveShadow = true;
  root.add(upperHull);

  // Recessed main cargo deck inlay + flush white gunwale coaming along midbody
  const mainDeck = new THREE.Mesh(new THREE.BoxGeometry(11.6, 0.18, 31.6), deckMat);
  mainDeck.position.set(0, 4.24, -2.2);
  mainDeck.receiveShadow = true;
  root.add(mainDeck);

  for (const side of [-1, 1]) {
    const coaming = new THREE.Mesh(new THREE.BoxGeometry(0.32, 0.78, 32.0), whiteMat);
    coaming.position.set(side * 6.04, 4.58, -2.2);
    coaming.castShadow = true;
    root.add(coaming);

    // Flush bow anchors tucked against flared bow cheeks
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

    const ped = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.46, 0.95, 10), darkMetal);
    mount.add(ped);

    const swivel = new THREE.Group();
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
    root.add(mount);
    turrets.push({ mount, swivel, muzzleOffset: new THREE.Vector3(0, 0.28, 2.75) });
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
      const stand = new THREE.Mesh(new THREE.CylinderGeometry(0.24, 0.32, 0.9, 8), redMonitorMat);
      const elbow = new THREE.Mesh(new THREE.SphereGeometry(0.28, 8, 8), redMonitorMat);
      elbow.position.y = 0.48;
      const nozzle = new THREE.Mesh(new THREE.CylinderGeometry(0.10, 0.19, 1.25, 8), chromeMat);
      nozzle.rotation.z = mx < 0 ? Math.PI / 2.5 : -Math.PI / 2.5;
      nozzle.position.set(mx < 0 ? -0.45 : 0.45, 0.55, 0);
      mGroup.add(stand, elbow, nozzle);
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

  const wake = createWakeRibbon(24, 62, -18.8);
  root.add(wake.mesh);
  root.scale.setScalar(scale);

  return {
    root,
    radarPivot,
    turrets,
    waterMonitors,
    lradRing,
    searchlights,
    wake,
    funnelOffset: new THREE.Vector3(0, 15.6 * scale, -16.8 * scale),
    length: 46 * scale,
    beam: 12.6 * scale
  };
}

export function createPirateSkiff(upgrades = {}, variant = 'enemy') {
  const root = new THREE.Group();
  const accent = variant === 'player' ? '#1d6b78' : variant === 'wingman' ? '#2c6b4f' : '#8a3a2a';
  const hullMat = getPangaHullMaterial(accent);
  const deckWoodMat = new THREE.MeshStandardMaterial({ color: 0x6b5640, roughness: 0.82 });
  const gunwaleMat = new THREE.MeshStandardMaterial({ color: 0x1d232b, roughness: 0.55, metalness: 0.35 });
  const motorMat = new THREE.MeshStandardMaterial({ color: 0x1b2028, roughness: 0.35, metalness: 0.82 });
  const jerryMat = new THREE.MeshStandardMaterial({ color: 0xc23028, roughness: 0.48, metalness: 0.25 });

  // Watertight Outward-Wound Curved V-Hull Somali Panga (raised dry deck, zero ocean clipping!)
  const skiffStations = [
    { z: -3.5, halfBeam: 1.15, flare: 1.28, keelHalf: 0.58, yBottom: -0.22, yTop: 1.02 },
    { z: -1.6, halfBeam: 1.26, flare: 1.40, keelHalf: 0.64, yBottom: -0.26, yTop: 1.06 },
    { z: 0.6,  halfBeam: 1.22, flare: 1.38, keelHalf: 0.56, yBottom: -0.24, yTop: 1.16 },
    { z: 2.4,  halfBeam: 0.90, flare: 1.14, keelHalf: 0.34, yBottom: -0.14, yTop: 1.34 },
    { z: 3.9,  halfBeam: 0.40, flare: 0.60, keelHalf: 0.14, yBottom: 0.10,  yTop: 1.58 },
    { z: 4.9,  halfBeam: 0.06, flare: 0.11, keelHalf: 0.03, yBottom: 0.42,  yTop: 1.78 }
  ];
  const hullMesh = new THREE.Mesh(buildLoftedHull(skiffStations, true), hullMat);
  hullMesh.castShadow = true;
  hullMesh.receiveShadow = true;
  root.add(hullMesh);

  // Raised wooden interior deck & transverse seating thwarts comfortably above waterline
  const deckInlay = new THREE.Mesh(new THREE.BoxGeometry(2.05, 0.12, 5.2), deckWoodMat);
  deckInlay.position.set(0, 1.08, -0.35);
  root.add(deckInlay);

  for (const bz of [-2.0, 0.0, 1.75]) {
    const bench = new THREE.Mesh(new THREE.BoxGeometry(2.15, 0.14, 0.42), deckWoodMat);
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
    cowling.position.set(mx, 1.22, -3.72);
    const shaft = new THREE.Mesh(new THREE.BoxGeometry(0.18, 0.95, 0.30), motorMat);
    shaft.position.set(mx, 0.54, -3.82);
    root.add(cowling, shaft);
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

  const wake = createWakeRibbon(6.8, 22, -3.7);
  root.add(wake.mesh);

  return { root, gunPivot, wake };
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
