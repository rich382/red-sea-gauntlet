// Sculpted multi-station lofted 3D Cargo Ship (with detailed bridge, cranes, radomes,
// corrugated containers, and visible dynamic upgrades), Curved V-Hull Somali Pirate Skiff
// (with 3 articulated crew & twin outboards), Textured 3D V-Wake Ribbons, and Steel-Truss Port.

import * as THREE from 'three';
import {
  getContainerMaterial,
  getHullSteelMaterial,
  getDeckMaterial,
  getWoodSkiffMaterial,
  getBridgeGlassMaterial,
  getWakeTexture
} from './textures.js';

// Helper: loft a smooth curved marine hull from cross-section stations.
// Each station: { z, halfBeam, yBottom, yTop, flare, keelHalf }
function buildLoftedHull(stations) {
  const cols = 7; // 0: port top, 1: port mid, 2: port bilge, 3: keel, 4: stbd bilge, 5: stbd mid, 6: stbd top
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
      uvs.push(u * 2.5, j / (cols - 1));
    }
  }

  for (let i = 0; i < stations.length - 1; i++) {
    for (let j = 0; j < cols - 1; j++) {
      const a = i * cols + j;
      const b = (i + 1) * cols + j;
      const c = (i + 1) * cols + (j + 1);
      const d = i * cols + (j + 1);
      // Outward winding for +Z forward, -X port -> bottom -> +X starboard
      indices.push(a, b, d);
      indices.push(b, c, d);
    }
  }

  // Cap transom stern (station 0)
  const s0 = stations[0];
  const sternCenterIdx = positions.length / 3;
  positions.push(0, (s0.yBottom + s0.yTop) * 0.5, s0.z);
  uvs.push(0, 0.5);
  for (let j = 0; j < cols - 1; j++) {
    indices.push(sternCenterIdx, j, j + 1);
  }

  // Cap flat deck top connecting port top (j=0) and stbd top (j=6)
  const deckBase = positions.length / 3;
  for (let i = 0; i < stations.length; i++) {
    const s = stations[i];
    const fl = s.flare ?? s.halfBeam;
    const u = i / (stations.length - 1);
    positions.push(-fl, s.yTop, s.z);
    uvs.push(0, u * 4);
    positions.push(fl, s.yTop, s.z);
    uvs.push(1, u * 4);
  }
  for (let i = 0; i < stations.length - 1; i++) {
    const l0 = deckBase + i * 2;
    const r0 = l0 + 1;
    const l1 = l0 + 2;
    const r1 = l0 + 3;
    indices.push(l0, r0, l1);
    indices.push(r0, r1, l1);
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
  geo.translate(0, 0.22, zStart - length / 2);
  const tex = getWakeTexture().clone();
  tex.needsUpdate = true;
  const mat = new THREE.MeshBasicMaterial({
    map: tex,
    transparent: true,
    opacity: 0.78,
    depthWrite: false,
    blending: THREE.NormalBlending
  });
  const mesh = new THREE.Mesh(geo, mat);
  mesh.renderOrder = 2;
  return { mesh, tex };
}

function createCrewFigure(vestColor = 0x1e2730, skinColor = 0x8d6245, hasRifle = false, hasHelmet = false) {
  const g = new THREE.Group();
  const vestMat = new THREE.MeshStandardMaterial({ color: vestColor, roughness: 0.75 });
  const pantsMat = new THREE.MeshStandardMaterial({ color: 0x2a2f36, roughness: 0.85 });
  const skinMat = new THREE.MeshStandardMaterial({ color: skinColor, roughness: 0.65 });
  const gunMat = new THREE.MeshStandardMaterial({ color: 0x1c2024, roughness: 0.4, metalness: 0.8 });

  const legs = new THREE.Mesh(new THREE.CylinderGeometry(0.16, 0.14, 0.68, 6), pantsMat);
  legs.position.y = 0.34;
  const torso = new THREE.Mesh(new THREE.BoxGeometry(0.42, 0.56, 0.24), vestMat);
  torso.position.y = 0.94;
  const head = new THREE.Mesh(new THREE.SphereGeometry(0.17, 8, 8), skinMat);
  head.position.y = 1.38;
  g.add(legs, torso, head);

  if (hasHelmet) {
    const helm = new THREE.Mesh(
      new THREE.SphereGeometry(0.19, 8, 6, 0, Math.PI * 2, 0, Math.PI * 0.6),
      new THREE.MeshStandardMaterial({ color: 0x2c362e, roughness: 0.55 })
    );
    helm.position.y = 1.40;
    g.add(helm);
  }
  if (hasRifle) {
    const rifle = new THREE.Mesh(new THREE.BoxGeometry(0.07, 0.09, 0.82), gunMat);
    rifle.position.set(0.22, 0.98, 0.34);
    g.add(rifle);
  }
  return g;
}

export function createCargoShip(upgrades = {}, isNight = false, scale = 1.0) {
  const root = new THREE.Group();
  const hullDark = getHullSteelMaterial('#1c2633', true);
  const hullRed = getHullSteelMaterial('#7a221d', false);
  const deckMat = getDeckMaterial();
  const whiteMat = new THREE.MeshStandardMaterial({ color: 0xcad3dc, roughness: 0.68, metalness: 0.06 });
  const railMat = new THREE.MeshStandardMaterial({ color: 0xd4dde6, roughness: 0.45, metalness: 0.4 });
  const darkMetal = new THREE.MeshStandardMaterial({ color: 0x222830, roughness: 0.42, metalness: 0.82 });
  const chromeMat = new THREE.MeshStandardMaterial({ color: 0xd8e1e8, roughness: 0.22, metalness: 0.92 });
  const accentOrange = new THREE.MeshStandardMaterial({ color: 0xd9531e, roughness: 0.48, metalness: 0.22 });
  const glassMat = getBridgeGlassMaterial(isNight);

  // 1. Sculpted Lofted Lower Red Antifouling Hull
  const lowerStations = [
    { z: -18.5, halfBeam: 4.9, flare: 5.5, keelHalf: 3.1, yBottom: -2.0, yTop: 0.9 },
    { z: -14.0, halfBeam: 5.7, flare: 6.0, keelHalf: 4.4, yBottom: -2.1, yTop: 0.9 },
    { z: -6.0,  halfBeam: 6.0, flare: 6.1, keelHalf: 5.0, yBottom: -2.1, yTop: 0.9 },
    { z: 6.0,   halfBeam: 6.0, flare: 6.1, keelHalf: 5.0, yBottom: -2.1, yTop: 0.9 },
    { z: 14.0,  halfBeam: 5.3, flare: 5.6, keelHalf: 3.8, yBottom: -2.1, yTop: 0.9 },
    { z: 19.5,  halfBeam: 3.4, flare: 3.9, keelHalf: 1.7, yBottom: -2.0, yTop: 0.9 },
    { z: 23.8,  halfBeam: 1.1, flare: 1.4, keelHalf: 0.5, yBottom: -1.6, yTop: 0.9 },
    { z: 25.4,  halfBeam: 0.12, flare: 0.18, keelHalf: 0.08, yBottom: -0.9, yTop: 0.9 }
  ];
  const lowerHull = new THREE.Mesh(buildLoftedHull(lowerStations), hullRed);
  lowerHull.castShadow = true;
  lowerHull.receiveShadow = true;
  root.add(lowerHull);

  // 2. Sculpted Lofted Upper Steel Hull with graceful raked flared bow
  const upperStations = [
    { z: -18.8, halfBeam: 5.6, flare: 5.9, keelHalf: 5.5, yBottom: 0.85, yTop: 4.1 },
    { z: -14.0, halfBeam: 6.05, flare: 6.18, keelHalf: 6.0, yBottom: 0.85, yTop: 4.0 },
    { z: -6.0,  halfBeam: 6.15, flare: 6.22, keelHalf: 6.1, yBottom: 0.85, yTop: 3.95 },
    { z: 6.0,   halfBeam: 6.15, flare: 6.22, keelHalf: 6.1, yBottom: 0.85, yTop: 3.95 },
    { z: 14.0,  halfBeam: 5.65, flare: 5.95, keelHalf: 5.6, yBottom: 0.85, yTop: 4.25 },
    { z: 19.5,  halfBeam: 3.95, flare: 4.75, keelHalf: 3.9, yBottom: 0.85, yTop: 4.85 },
    { z: 24.0,  halfBeam: 1.55, flare: 2.35, keelHalf: 1.4, yBottom: 0.85, yTop: 5.45 },
    { z: 26.8,  halfBeam: 0.14, flare: 0.24, keelHalf: 0.12, yBottom: 0.85, yTop: 5.85 }
  ];
  const upperHull = new THREE.Mesh(buildLoftedHull(upperStations), hullDark);
  upperHull.castShadow = true;
  upperHull.receiveShadow = true;
  root.add(upperHull);

  // Main nonskid cargo deck & raised forecastle breakwater
  const mainDeck = new THREE.Mesh(new THREE.BoxGeometry(11.6, 0.25, 31.5), deckMat);
  mainDeck.position.set(0, 4.02, -2.0);
  mainDeck.receiveShadow = true;
  root.add(mainDeck);

  // Anchors in bow hawsepipes
  for (const side of [-1, 1]) {
    const anchor = new THREE.Mesh(new THREE.BoxGeometry(0.35, 1.35, 0.85), darkMetal);
    anchor.position.set(side * 4.4, 3.2, 19.8);
    anchor.rotation.y = side * 0.45;
    root.add(anchor);
  }

  // Gunwale bulwarks with white coaming cap
  const bulwarkGeo = new THREE.BoxGeometry(0.3, 0.92, 32.5);
  for (const side of [-1, 1]) {
    const bw = new THREE.Mesh(bulwarkGeo, whiteMat);
    bw.position.set(side * 6.02, 4.45, -2.0);
    bw.castShadow = true;
    root.add(bw);
  }

  // 3. Detailed Multi-Tier Bridge Superstructure (Aft)
  const bridgeGroup = new THREE.Group();
  bridgeGroup.position.set(0, 4.0, -12.8);

  // Tier 1 (Accommodation block)
  const t1 = new THREE.Mesh(new THREE.BoxGeometry(10.6, 3.4, 8.0), whiteMat);
  t1.position.set(0, 1.7, 0);
  t1.castShadow = true;
  t1.receiveShadow = true;
  bridgeGroup.add(t1);

  // Porthole / cabin windows on Tier 1 & Tier 2
  const winStripGeo = new THREE.BoxGeometry(10.72, 0.42, 6.2);
  const w1 = new THREE.Mesh(winStripGeo, glassMat);
  w1.position.set(0, 2.25, 0);
  bridgeGroup.add(w1);

  // Tier 2 (Officers deck + exterior walkway + steel railings)
  const t2Deck = new THREE.Mesh(new THREE.BoxGeometry(11.4, 0.24, 8.6), deckMat);
  t2Deck.position.set(0, 3.48, 0.2);
  bridgeGroup.add(t2Deck);

  const t2 = new THREE.Mesh(new THREE.BoxGeometry(9.6, 3.1, 6.6), whiteMat);
  t2.position.set(0, 5.1, -0.2);
  t2.castShadow = true;
  bridgeGroup.add(t2);

  const w2 = new THREE.Mesh(new THREE.BoxGeometry(9.72, 0.42, 5.0), glassMat);
  w2.position.set(0, 5.6, -0.2);
  bridgeGroup.add(w2);

  // Exterior diagonal steel companionway stairs (aft & sides)
  for (const side of [-1, 1]) {
    const stair = new THREE.Mesh(new THREE.BoxGeometry(0.55, 0.14, 3.8), darkMetal);
    stair.position.set(side * 5.25, 5.2, 1.6);
    stair.rotation.x = -0.68;
    bridgeGroup.add(stair);
  }

  // Tier 3 (Navigation Bridge with wide angled wings & recessed glass windows + mullions)
  const t3Floor = new THREE.Mesh(new THREE.BoxGeometry(13.8, 0.26, 4.8), whiteMat);
  t3Floor.position.set(0, 6.75, 0.4);
  bridgeGroup.add(t3Floor);

  const t3Cabin = new THREE.Mesh(new THREE.BoxGeometry(10.8, 2.35, 4.2), whiteMat);
  t3Cabin.position.set(0, 8.0, 0.2);
  t3Cabin.castShadow = true;
  bridgeGroup.add(t3Cabin);

  // Wrap-around dark reflective bridge glass + steel mullions
  const bridgeGlass = new THREE.Mesh(new THREE.BoxGeometry(11.0, 1.05, 4.35), glassMat);
  bridgeGlass.position.set(0, 8.25, 0.22);
  bridgeGroup.add(bridgeGlass);

  for (let mx = -4.5; mx <= 4.5; mx += 1.8) {
    const mullion = new THREE.Mesh(new THREE.BoxGeometry(0.14, 1.12, 4.42), whiteMat);
    mullion.position.set(mx, 8.25, 0.22);
    bridgeGroup.add(mullion);
  }

  // Bridge wing railings
  for (const side of [-1, 1]) {
    const wingRail = new THREE.Mesh(new THREE.BoxGeometry(1.6, 0.85, 0.12), railMat);
    wingRail.position.set(side * 6.0, 7.25, 2.65);
    bridgeGroup.add(wingRail);
  }

  // Bridge roof + twin white satellite radomes
  const roof = new THREE.Mesh(new THREE.BoxGeometry(11.2, 0.28, 4.6), whiteMat);
  roof.position.set(0, 9.25, 0.2);
  bridgeGroup.add(roof);

  for (const side of [-1, 1]) {
    const dome = new THREE.Mesh(new THREE.SphereGeometry(0.62, 12, 10), whiteMat);
    dome.position.set(side * 3.4, 9.9, -0.3);
    const ped = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.36, 0.6, 8), whiteMat);
    ped.position.set(side * 3.4, 9.5, -0.3);
    bridgeGroup.add(dome, ped);
  }

  // Lattice Signal Mast + Yardarms + Spinning Slotted Radar Bar
  const mast = new THREE.Mesh(new THREE.CylinderGeometry(0.14, 0.34, 5.8, 8), whiteMat);
  mast.position.set(0, 12.1, 0.2);
  bridgeGroup.add(mast);

  const yard = new THREE.Mesh(new THREE.BoxGeometry(4.4, 0.14, 0.14), whiteMat);
  yard.position.set(0, 13.4, 0.2);
  bridgeGroup.add(yard);

  const radarPivot = new THREE.Group();
  radarPivot.position.set(0, 14.9, 0.2);
  const radarBar = new THREE.Mesh(new THREE.BoxGeometry(3.9, 0.26, 0.36), whiteMat);
  const radarHub = new THREE.Mesh(new THREE.CylinderGeometry(0.32, 0.36, 0.45, 8), darkMetal);
  radarPivot.add(radarBar, radarHub);
  bridgeGroup.add(radarPivot);

  // Angled Funnel / Smokestack with company stripe & twin exhaust pipes
  const funnel = new THREE.Mesh(new THREE.BoxGeometry(2.6, 4.8, 3.1), accentOrange);
  funnel.position.set(0, 8.6, -3.7);
  funnel.rotation.x = -0.14;
  funnel.castShadow = true;
  bridgeGroup.add(funnel);

  const funnelBand = new THREE.Mesh(new THREE.BoxGeometry(2.72, 1.0, 3.22), darkMetal);
  funnelBand.position.set(0, 10.6, -3.95);
  funnelBand.rotation.x = -0.14;
  bridgeGroup.add(funnelBand);

  for (const ex of [-0.55, 0.55]) {
    const pipe = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.3, 1.1, 8), darkMetal);
    pipe.position.set(ex, 11.4, -4.05);
    bridgeGroup.add(pipe);
  }

  // Bright emissive Navigation Lights (bloom-ready!)
  const navRed = new THREE.Mesh(
    new THREE.SphereGeometry(0.26, 8, 8),
    new THREE.MeshBasicMaterial({ color: new THREE.Color(2.4, 0.15, 0.15) })
  );
  navRed.position.set(-6.8, 8.9, 0.4);
  const navGreen = new THREE.Mesh(
    new THREE.SphereGeometry(0.26, 8, 8),
    new THREE.MeshBasicMaterial({ color: new THREE.Color(0.15, 2.4, 0.45) })
  );
  navGreen.position.set(6.8, 8.9, 0.4);
  const navMast = new THREE.Mesh(
    new THREE.SphereGeometry(0.24, 8, 8),
    new THREE.MeshBasicMaterial({ color: new THREE.Color(2.2, 2.1, 1.7) })
  );
  navMast.position.set(0, 15.3, 0.2);
  bridgeGroup.add(navRed, navGreen, navMast);

  // Enclosed Orange Lifeboats on Davits
  const boatGeo = new THREE.CapsuleGeometry(0.75, 2.5, 6, 10);
  boatGeo.rotateX(Math.PI / 2);
  for (const side of [-1, 1]) {
    const lb = new THREE.Mesh(boatGeo, accentOrange);
    lb.position.set(side * 5.85, 4.3, 0.2);
    lb.castShadow = true;
    const davit1 = new THREE.Mesh(new THREE.BoxGeometry(0.22, 1.4, 0.22), whiteMat);
    davit1.position.set(side * 5.5, 4.0, 1.4);
    const davit2 = davit1.clone();
    davit2.position.z = -1.0;
    bridgeGroup.add(lb, davit1, davit2);
  }

  root.add(bridgeGroup);

  // 4. Stacked High-Detail Corrugated Shipping Containers
  const colors = ['red', 'blue', 'orange', 'green', 'slate'];
  const containerGeo = new THREE.BoxGeometry(2.75, 2.55, 6.9);
  const zRows = [-4.2, 3.3, 10.8];
  const xCols = [-3.25, 0, 3.25];
  let cIdx = 0;
  for (let rz = 0; rz < zRows.length; rz++) {
    for (let cx = 0; cx < xCols.length; cx++) {
      const stackH = rz === 2 ? 1 : (cx === 1 ? 2 : 1 + ((rz + cx) % 2));
      for (let sy = 0; sy < stackH; sy++) {
        const mat = getContainerMaterial(colors[(cIdx++) % colors.length]);
        const box = new THREE.Mesh(containerGeo, mat);
        box.position.set(xCols[cx], 5.45 + sy * 2.58, zRows[rz]);
        box.castShadow = true;
        box.receiveShadow = true;
        root.add(box);
      }
    }
  }

  // Articulated Deck Cargo Crane (slewing pedestal + cab + angled jib + wire cable)
  const craneGroup = new THREE.Group();
  craneGroup.position.set(0, 4.1, -0.4);
  const cranePed = new THREE.Mesh(new THREE.CylinderGeometry(0.7, 0.9, 5.2, 10), accentOrange);
  cranePed.position.y = 2.6;
  const craneCab = new THREE.Mesh(new THREE.BoxGeometry(1.7, 1.8, 2.2), accentOrange);
  craneCab.position.set(0, 5.8, -0.2);
  const craneBoom = new THREE.Mesh(new THREE.BoxGeometry(0.45, 0.55, 11.5), accentOrange);
  craneBoom.position.set(0, 8.2, 4.6);
  craneBoom.rotation.x = -0.34;
  const cable = new THREE.Mesh(new THREE.CylinderGeometry(0.04, 0.04, 6.0, 6), darkMetal);
  cable.position.set(0, 7.2, 9.5);
  craneGroup.add(cranePed, craneCab, craneBoom, cable);
  root.add(craneGroup);

  // === DYNAMIC VISIBLE UPGRADES ===
  const turrets = [];

  // 1. Gleaming Concertina Razor-Wire Coils along Port & Starboard Gunwales
  const wireLvl = upgrades.barbedWire || 0;
  if (wireLvl > 0) {
    const wireMat = new THREE.MeshStandardMaterial({
      color: 0xe2ebf2,
      roughness: 0.18,
      metalness: 0.96
    });
    const spacing = Math.max(1.15, 2.5 - wireLvl * 0.45);
    const coilGeo = new THREE.TorusGeometry(0.44 + wireLvl * 0.06, 0.055, 6, 14);
    for (const side of [-1, 1]) {
      for (let z = -15.5; z <= 14.5; z += spacing) {
        const coil = new THREE.Mesh(coilGeo, wireMat);
        coil.position.set(side * 6.22, 5.15, z);
        coil.rotation.y = Math.PI / 2 + (z % 2) * 0.25;
        root.add(coil);
      }
    }
  }

  // 2. Detailed Tripod M2 .50 Cal Deck Turrets (swivel smoothly toward target!)
  const turretCount = Math.max(1, upgrades.turrets || 1);
  const turretSpots = [
    [0, 5.4, 21.2],         // Raised forecastle bow mount
    [-6.1, 11.4, -12.2],    // Port bridge wing
    [6.1, 11.4, -12.2],     // Starboard bridge wing
    [0, 13.5, -10.8]        // Bridge roof mount
  ];
  const ammoGreen = new THREE.MeshStandardMaterial({ color: 0x3b4d32, roughness: 0.65 });
  for (let i = 0; i < Math.min(turretCount, turretSpots.length); i++) {
    const [tx, ty, tz] = turretSpots[i];
    const mount = new THREE.Group();
    mount.position.set(tx, ty, tz);

    const ped = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.48, 0.95, 10), darkMetal);
    mount.add(ped);

    const swivel = new THREE.Group();
    swivel.position.y = 0.62;
    const shield = new THREE.Mesh(new THREE.BoxGeometry(1.45, 0.95, 0.14), darkMetal);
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

  // 3. Articulated High-Pressure Fire-Monitor Water Cannons
  const waterMonitors = [];
  if ((upgrades.waterCannon || 0) > 0) {
    const redMonitorMat = new THREE.MeshStandardMaterial({ color: 0xd92626, roughness: 0.32, metalness: 0.68 });
    const monitorSpots = [
      [-5.85, 5.2, 7.2],
      [5.85, 5.2, 7.2],
      [-5.85, 5.2, -5.2],
      [5.85, 5.2, -5.2]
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

  // 4. Bolted Steel Hull Armor Plates
  if ((upgrades.hullArmor || 0) > 0) {
    const armorMat = new THREE.MeshStandardMaterial({ color: 0x36404c, roughness: 0.38, metalness: 0.88 });
    const platesPerSide = 2 + (upgrades.hullArmor || 0);
    for (const side of [-1, 1]) {
      for (let i = 0; i < platesPerSide; i++) {
        const z = -12 + (i * 25) / Math.max(1, platesPerSide - 1);
        const plate = new THREE.Mesh(new THREE.BoxGeometry(0.32, 2.35, 4.1), armorMat);
        plate.position.set(side * 6.32, 2.4, z);
        root.add(plate);
      }
    }
  }

  // 5. LRAD Acoustic Cannon Dish
  let lradRing = null;
  if ((upgrades.lrad || 0) > 0) {
    const lradGroup = new THREE.Group();
    lradGroup.position.set(0, 13.8, -10.2);
    const dish = new THREE.Mesh(new THREE.CylinderGeometry(1.0, 0.65, 0.36, 18), whiteMat);
    dish.rotation.x = Math.PI / 2;
    lradGroup.add(dish);
    lradRing = new THREE.Mesh(
      new THREE.RingGeometry(1.15, 1.5, 24),
      new THREE.MeshBasicMaterial({ color: new THREE.Color(0.4, 2.0, 2.6), side: THREE.DoubleSide, transparent: true, opacity: 0.0 })
    );
    lradRing.position.z = 0.45;
    lradGroup.add(lradRing);
    root.add(lradGroup);
  }

  // 6. Flare / Chaff Countermeasure Pods
  if ((upgrades.flares || 0) > 0) {
    for (const side of [-1, 1]) {
      const pod = new THREE.Mesh(new THREE.BoxGeometry(0.7, 0.58, 0.95), darkMetal);
      pod.position.set(side * 6.5, 11.4, -13.5);
      pod.rotation.z = side * -0.4;
      root.add(pod);
    }
  }

  // 7. Armed Security Team Contractors
  const secLvl = upgrades.securityTeam || 0;
  if (secLvl > 0) {
    const spots = [
      [-5.2, 4.15, 11.5], [5.2, 4.15, 11.5],
      [-5.2, 4.15, -4.5], [5.2, 4.15, -4.5],
      [-4.6, 7.6, -10.4], [4.6, 7.6, -10.4]
    ];
    for (let i = 0; i < Math.min(secLvl * 2, spots.length); i++) {
      const [sx, sy, sz] = spots[i];
      const guard = createCrewFigure(0x1f2830, 0xc99c7b, true, true);
      guard.position.set(sx, sy, sz);
      root.add(guard);
    }
  }

  // Night Searchlights!
  const searchlights = [];
  if (isNight) {
    const coneMat = new THREE.MeshBasicMaterial({
      color: 0xdff2ff,
      transparent: true,
      opacity: 0.14,
      depthWrite: false,
      side: THREE.DoubleSide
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

  // Textured 3D V-Wake Ribbon trailing behind the stern
  const wake = createWakeRibbon(26, 62, -18.2);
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
    beam: 12.8 * scale
  };
}

export function createPirateSkiff(upgrades = {}, variant = 'enemy') {
  const root = new THREE.Group();
  const hullTint = variant === 'player' ? '#495a69' : variant === 'wingman' ? '#365e4d' : '#6b4d37';
  const hullMat = getWoodSkiffMaterial(hullTint);
  const innerMat = new THREE.MeshStandardMaterial({ color: 0x3a322a, roughness: 0.85 });
  const benchMat = new THREE.MeshStandardMaterial({ color: 0x6e5842, roughness: 0.8 });
  const motorMat = new THREE.MeshStandardMaterial({ color: 0x181c22, roughness: 0.35, metalness: 0.8 });
  const drumMat = new THREE.MeshStandardMaterial({ color: 0x1c5c9e, roughness: 0.5, metalness: 0.35 });

  // Sculpted Curved V-Hull Somali Panga / Fast Attack Skiff
  const skiffStations = [
    { z: -3.4, halfBeam: 1.12, flare: 1.24, keelHalf: 0.55, yBottom: -0.25, yTop: 0.92 },
    { z: -1.6, halfBeam: 1.22, flare: 1.36, keelHalf: 0.60, yBottom: -0.30, yTop: 0.96 },
    { z: 0.6,  halfBeam: 1.18, flare: 1.35, keelHalf: 0.52, yBottom: -0.28, yTop: 1.06 },
    { z: 2.4,  halfBeam: 0.88, flare: 1.12, keelHalf: 0.32, yBottom: -0.18, yTop: 1.24 },
    { z: 3.9,  halfBeam: 0.38, flare: 0.58, keelHalf: 0.12, yBottom: 0.05,  yTop: 1.48 },
    { z: 4.85, halfBeam: 0.05, flare: 0.10, keelHalf: 0.03, yBottom: 0.35,  yTop: 1.66 }
  ];
  const hullMesh = new THREE.Mesh(buildLoftedHull(skiffStations), hullMat);
  hullMesh.castShadow = true;
  hullMesh.receiveShadow = true;
  root.add(hullMesh);

  // Recessed open cockpit floor & wooden cross-thwarts
  const floor = new THREE.Mesh(new THREE.BoxGeometry(1.75, 0.12, 4.9), innerMat);
  floor.position.set(0, 0.82, -0.3);
  root.add(floor);

  for (const bz of [-1.9, 0.1, 1.8]) {
    const bench = new THREE.Mesh(new THREE.BoxGeometry(1.95, 0.14, 0.42), benchMat);
    bench.position.set(0, 1.02, bz);
    root.add(bench);
  }

  // Blue plastic fuel drums inside cockpit
  const drum = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.28, 0.72, 10), drumMat);
  drum.position.set(-0.55, 1.2, -0.85);
  root.add(drum);

  // Detailed Twin or Single Outboard Motors (cowling + lower unit shaft)
  const outLvl = upgrades.outboards || 1;
  const motorCount = outLvl >= 2 ? 2 : 1;
  for (let i = 0; i < motorCount; i++) {
    const mx = motorCount === 2 ? (i === 0 ? -0.48 : 0.48) : 0;
    const cowling = new THREE.Mesh(new THREE.BoxGeometry(0.42, 0.55, 0.68), motorMat);
    cowling.position.set(mx, 1.12, -3.55);
    const shaft = new THREE.Mesh(new THREE.BoxGeometry(0.18, 0.95, 0.32), motorMat);
    shaft.position.set(mx, 0.45, -3.65);
    root.add(cowling, shaft);
  }

  // 3 Sculpted Articulated Crew Figures: Helmsman, Bow Gunner, RPG Gunner
  const crewTint = variant === 'player' ? 0x26384a : variant === 'wingman' ? 0x244234 : 0x453022;
  const helmsman = createCrewFigure(crewTint, 0x6b452e, false, false);
  helmsman.position.set(0.18, 0.72, -2.2);
  const bowGunner = createCrewFigure(crewTint, 0x6b452e, false, false);
  bowGunner.position.set(0, 0.75, 1.65);
  const rpgCrew = createCrewFigure(crewTint, 0x6b452e, true, false);
  rpgCrew.position.set(0.45, 0.72, -0.45);
  root.add(helmsman, bowGunner, rpgCrew);

  // Bow-mounted tripod HMG swivel
  const gunPivot = new THREE.Group();
  gunPivot.position.set(0, 1.62, 2.75);
  const tripod = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.25, 0.55, 6), motorMat);
  tripod.position.y = -0.25;
  const gunBody = new THREE.Mesh(new THREE.BoxGeometry(0.18, 0.22, 0.75), motorMat);
  gunBody.position.z = 0.2;
  const gunBarrel = new THREE.Mesh(new THREE.CylinderGeometry(0.045, 0.06, 1.5, 6), motorMat);
  gunBarrel.rotation.x = Math.PI / 2;
  gunBarrel.position.z = 0.95;
  gunPivot.add(tripod, gunBody, gunBarrel);
  root.add(gunPivot);

  // Reinforced hull ribs if upgraded
  if ((upgrades.skiffHull || 0) > 0) {
    const ribMat = new THREE.MeshStandardMaterial({ color: 0x46515e, roughness: 0.38, metalness: 0.88 });
    for (const side of [-1, 1]) {
      const strip = new THREE.Mesh(new THREE.BoxGeometry(0.14, 0.42, 5.2), ribMat);
      strip.position.set(side * 1.32, 0.85, -0.2);
      root.add(strip);
    }
  }

  // Aluminum boarding ladder on side if grapples upgraded
  if ((upgrades.grapples || 0) > 0) {
    const ladMat = new THREE.MeshStandardMaterial({ color: 0xd4dde6, roughness: 0.3, metalness: 0.9 });
    const ladder = new THREE.Mesh(new THREE.BoxGeometry(0.12, 0.42, 3.8), ladMat);
    ladder.position.set(-1.34, 1.15, 0.2);
    root.add(ladder);
  }

  // Textured 3D V-Wake Ribbon behind skiff
  const wake = createWakeRibbon(7.2, 22, -3.5);
  root.add(wake.mesh);

  return { root, gunPivot, wake };
}

export function createDestinationPort(distanceZ) {
  const port = new THREE.Group();
  port.position.set(0, 0, distanceZ + 95);

  const concreteMat = new THREE.MeshStandardMaterial({ color: 0x8a877d, roughness: 0.92, metalness: 0.05 });
  const craneRed = new THREE.MeshStandardMaterial({ color: 0xc23329, roughness: 0.45, metalness: 0.55 });
  const whiteMat = new THREE.MeshStandardMaterial({ color: 0xedf2f7, roughness: 0.48 });
  const darkSteel = new THREE.MeshStandardMaterial({ color: 0x2a313a, roughness: 0.45, metalness: 0.8 });

  // Concrete quay & breakwater arms
  const mainQuay = new THREE.Mesh(new THREE.BoxGeometry(280, 10, 62), concreteMat);
  mainQuay.position.set(0, 2.5, 42);
  mainQuay.receiveShadow = true;
  port.add(mainQuay);

  for (const side of [-1, 1]) {
    const pier = new THREE.Mesh(new THREE.BoxGeometry(34, 7.5, 138), concreteMat);
    pier.position.set(side * 116, 1.5, -24);
    port.add(pier);
  }

  // 3 Detailed Steel-Truss Container Gantry Cranes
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

  // Stacked port container yard
  const colors = ['red', 'blue', 'orange', 'green', 'slate'];
  for (let i = 0; i < 14; i++) {
    const box = new THREE.Mesh(new THREE.BoxGeometry(6, 4.5, 13), getContainerMaterial(colors[i % colors.length]));
    box.position.set(-96 + i * 14.5, 9.8, 52);
    port.add(box);
  }

  // Striped Lighthouse Tower + Glowing Lantern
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

  // Harbor approach channel buoys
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
