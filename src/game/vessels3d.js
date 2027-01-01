// Detailed 3D Cargo Ship (with visible dynamic upgrades), Pirate Fast Skiffs,
// and Destination Port Harbor with gantry cranes, lighthouse, and channel buoys.

import * as THREE from 'three';
import {
  getContainerMaterial,
  getHullSteelMaterial,
  getDeckMaterial,
  getWoodSkiffMaterial,
  getBridgeGlassMaterial
} from './textures.js';

export function createCargoShip(upgrades = {}, isNight = false, scale = 1.0) {
  const root = new THREE.Group();
  const hullDark = getHullSteelMaterial('#222b35');
  const hullRed = getHullSteelMaterial('#7d2420');
  const deckMat = getDeckMaterial();
  const whiteMat = new THREE.MeshStandardMaterial({ color: 0xe9eef2, roughness: 0.45, metalness: 0.15 });
  const darkMetal = new THREE.MeshStandardMaterial({ color: 0x2a3038, roughness: 0.45, metalness: 0.78 });
  const chromeMat = new THREE.MeshStandardMaterial({ color: 0xcfd8e0, roughness: 0.25, metalness: 0.9 });
  const accentOrange = new THREE.MeshStandardMaterial({ color: 0xe05a20, roughness: 0.5, metalness: 0.2 });

  // Lower red antifouling hull + upper dark steel hull (bow points along +Z)
  const lowerHull = new THREE.Mesh(new THREE.BoxGeometry(11.6, 2.2, 34), hullRed);
  lowerHull.position.set(0, -0.4, -1);
  lowerHull.castShadow = true;
  lowerHull.receiveShadow = true;
  root.add(lowerHull);

  const upperHull = new THREE.Mesh(new THREE.BoxGeometry(12.2, 3.2, 34.5), hullDark);
  upperHull.position.set(0, 2.1, -1);
  upperHull.castShadow = true;
  upperHull.receiveShadow = true;
  root.add(upperHull);

  // Flared pointed bow (+Z)
  const bowShape = new THREE.Shape();
  bowShape.moveTo(-6.1, 0);
  bowShape.lineTo(0, 9.5);
  bowShape.lineTo(6.1, 0);
  bowShape.closePath();

  const bowGeo = new THREE.ExtrudeGeometry(bowShape, { depth: 3.3, bevelEnabled: false });
  bowGeo.rotateX(Math.PI / 2);
  const bowMesh = new THREE.Mesh(bowGeo, hullDark);
  bowMesh.position.set(0, 3.7, 16.25);
  bowMesh.castShadow = true;
  bowMesh.receiveShadow = true;
  root.add(bowMesh);

  const bowRedGeo = new THREE.ExtrudeGeometry(bowShape, { depth: 2.2, bevelEnabled: false });
  bowRedGeo.rotateX(Math.PI / 2);
  const bowRedMesh = new THREE.Mesh(bowRedGeo, hullRed);
  bowRedMesh.position.set(0, 0.7, 15.8);
  bowRedMesh.scale.set(0.95, 1, 0.94);
  root.add(bowRedMesh);

  // Main deck + gunwale bulwarks
  const deck = new THREE.Mesh(new THREE.BoxGeometry(11.8, 0.35, 34), deckMat);
  deck.position.set(0, 3.85, -1);
  deck.receiveShadow = true;
  root.add(deck);

  const railGeo = new THREE.BoxGeometry(0.35, 0.9, 34);
  const leftRail = new THREE.Mesh(railGeo, whiteMat);
  leftRail.position.set(-5.9, 4.35, -1);
  const rightRail = new THREE.Mesh(railGeo, whiteMat);
  rightRail.position.set(5.9, 4.35, -1);
  root.add(leftRail, rightRail);

  // Multi-deck white bridge superstructure (aft)
  const bridgeBase = new THREE.Mesh(new THREE.BoxGeometry(10.4, 4.8, 8.2), whiteMat);
  bridgeBase.position.set(0, 6.2, -12.5);
  bridgeBase.castShadow = true;
  bridgeBase.receiveShadow = true;
  root.add(bridgeBase);

  const bridgeMid = new THREE.Mesh(new THREE.BoxGeometry(9.6, 3.2, 6.4), whiteMat);
  bridgeMid.position.set(0, 10.1, -12.7);
  bridgeMid.castShadow = true;
  root.add(bridgeMid);

  // Bridge wings + tinted wrap-around glass
  const bridgeTop = new THREE.Mesh(new THREE.BoxGeometry(12.6, 2.2, 4.8), whiteMat);
  bridgeTop.position.set(0, 12.6, -12.4);
  bridgeTop.castShadow = true;
  root.add(bridgeTop);

  const bridgeGlass = new THREE.Mesh(new THREE.BoxGeometry(11.8, 1.05, 5.05), getBridgeGlassMaterial());
  bridgeGlass.position.set(0, 12.75, -12.35);
  root.add(bridgeGlass);

  // Funnel / smokestack behind bridge
  const funnel = new THREE.Mesh(new THREE.BoxGeometry(2.8, 4.5, 3.2), accentOrange);
  funnel.position.set(0, 10.8, -16.8);
  funnel.castShadow = true;
  root.add(funnel);
  const funnelCap = new THREE.Mesh(new THREE.BoxGeometry(3.0, 0.9, 3.4), darkMetal);
  funnelCap.position.set(0, 13.3, -16.8);
  root.add(funnelCap);

  // Mast + spinning radar bar
  const mast = new THREE.Mesh(new THREE.CylinderGeometry(0.16, 0.28, 5.2, 8), whiteMat);
  mast.position.set(0, 16.0, -12.4);
  root.add(mast);

  const radarPivot = new THREE.Group();
  radarPivot.position.set(0, 18.2, -12.4);
  const radarBar = new THREE.Mesh(new THREE.BoxGeometry(3.8, 0.24, 0.35), whiteMat);
  radarPivot.add(radarBar);
  root.add(radarPivot);

  // Navigation lights (Port Red, Starboard Green, Mast White)
  const navRed = new THREE.Mesh(
    new THREE.SphereGeometry(0.28, 8, 8),
    new THREE.MeshBasicMaterial({ color: 0xff2222 })
  );
  navRed.position.set(-6.35, 13.4, -12.4);
  const navGreen = new THREE.Mesh(
    new THREE.SphereGeometry(0.28, 8, 8),
    new THREE.MeshBasicMaterial({ color: 0x22ff55 })
  );
  navGreen.position.set(6.35, 13.4, -12.4);
  root.add(navRed, navGreen);

  // Orange lifeboats on davits
  const boatGeo = new THREE.CapsuleGeometry(0.7, 2.2, 6, 8);
  boatGeo.rotateX(Math.PI / 2);
  const boatL = new THREE.Mesh(boatGeo, accentOrange);
  boatL.position.set(-5.7, 7.6, -12.4);
  const boatR = new THREE.Mesh(boatGeo, accentOrange);
  boatR.position.set(5.7, 7.6, -12.4);
  root.add(boatL, boatR);

  // Stacked Shipping Containers (forward deck)
  const colors = ['red', 'blue', 'orange', 'green', 'slate'];
  const containerGeo = new THREE.BoxGeometry(2.8, 2.5, 6.8);
  const zRows = [-4.2, 3.2, 10.6];
  const xCols = [-3.2, 0, 3.2];
  let cIdx = 0;
  for (let rz = 0; rz < zRows.length; rz++) {
    for (let cx = 0; cx < xCols.length; cx++) {
      const stackH = rz === 2 ? 1 : (cx === 1 ? 2 : 1 + ((rz + cx) % 2));
      for (let sy = 0; sy < stackH; sy++) {
        const mat = getContainerMaterial(colors[(cIdx++) % colors.length]);
        const box = new THREE.Mesh(containerGeo, mat);
        box.position.set(xCols[cx], 5.25 + sy * 2.55, zRows[rz]);
        box.castShadow = true;
        box.receiveShadow = true;
        root.add(box);
      }
    }
  }

  // Deck cargo crane
  const craneBase = new THREE.Mesh(new THREE.CylinderGeometry(0.6, 0.75, 4.5, 10), accentOrange);
  craneBase.position.set(0, 6.1, -0.5);
  root.add(craneBase);
  const craneBoom = new THREE.Mesh(new THREE.BoxGeometry(0.45, 0.45, 9.5), accentOrange);
  craneBoom.position.set(0, 9.6, 3.2);
  craneBoom.rotation.x = -0.35;
  root.add(craneBoom);

  // === DYNAMIC VISIBLE UPGRADES ===
  const turrets = [];

  // 1. Barbed / Razor Wire coils along port & starboard gunwales
  const wireLvl = upgrades.barbedWire || 0;
  if (wireLvl > 0) {
    const wireMat = new THREE.MeshStandardMaterial({
      color: 0xd5dfe6,
      roughness: 0.25,
      metalness: 0.95
    });
    const spacing = Math.max(1.3, 2.8 - wireLvl * 0.5);
    const coilGeo = new THREE.TorusGeometry(0.42 + wireLvl * 0.06, 0.055, 6, 12);
    for (const side of [-1, 1]) {
      for (let z = -15.5; z <= 15.5; z += spacing) {
        const coil = new THREE.Mesh(coilGeo, wireMat);
        coil.position.set(side * 6.08, 5.05, z);
        coil.rotation.y = Math.PI / 2 + (z % 2) * 0.22;
        root.add(coil);
      }
    }
  }

  // 2. Deck-Mounted .50 Cal Turrets (physically swivel toward target!)
  const turretCount = Math.max(1, upgrades.turrets || 1);
  const turretSpots = [
    [0, 4.4, 17.5],        // Bow mount
    [-5.5, 13.8, -11.5],   // Port bridge wing
    [5.5, 13.8, -11.5],    // Starboard bridge wing
    [0, 13.9, -10.8]       // Upper bridge roof
  ];
  for (let i = 0; i < Math.min(turretCount, turretSpots.length); i++) {
    const [tx, ty, tz] = turretSpots[i];
    const mount = new THREE.Group();
    mount.position.set(tx, ty, tz);

    const ped = new THREE.Mesh(new THREE.CylinderGeometry(0.42, 0.55, 0.8, 10), darkMetal);
    mount.add(ped);

    const swivel = new THREE.Group();
    swivel.position.y = 0.55;
    const shield = new THREE.Mesh(new THREE.BoxGeometry(1.35, 0.9, 0.14), darkMetal);
    shield.position.set(0, 0.2, 0.35);
    swivel.add(shield);

    const barrel = new THREE.Mesh(new THREE.CylinderGeometry(0.08, 0.1, 2.2, 8), chromeMat);
    barrel.rotation.x = Math.PI / 2;
    barrel.position.set(0, 0.25, 1.25);
    swivel.add(barrel);

    mount.add(swivel);
    root.add(mount);
    turrets.push({ mount, swivel, muzzleOffset: new THREE.Vector3(0, 0.25, 2.35) });
  }

  // 3. High-Pressure Water Cannons
  const waterMonitors = [];
  if ((upgrades.waterCannon || 0) > 0) {
    const redMonitorMat = new THREE.MeshStandardMaterial({ color: 0xd92626, roughness: 0.35, metalness: 0.65 });
    const monitorSpots = [
      [-5.6, 5.2, 6.5],
      [5.6, 5.2, 6.5],
      [-5.6, 5.2, -5.5],
      [5.6, 5.2, -5.5]
    ];
    const count = Math.min(4, (upgrades.waterCannon || 0) + 1);
    for (let i = 0; i < count; i++) {
      const [mx, my, mz] = monitorSpots[i];
      const mGroup = new THREE.Group();
      mGroup.position.set(mx, my, mz);
      const base = new THREE.Mesh(new THREE.CylinderGeometry(0.28, 0.35, 0.85, 8), redMonitorMat);
      const nozzle = new THREE.Mesh(new THREE.CylinderGeometry(0.11, 0.18, 1.1, 8), chromeMat);
      nozzle.rotation.z = mx < 0 ? Math.PI / 2.6 : -Math.PI / 2.6;
      nozzle.position.set(mx < 0 ? -0.4 : 0.4, 0.45, 0);
      mGroup.add(base, nozzle);
      root.add(mGroup);
      waterMonitors.push(mGroup);
    }
  }

  // 4. Reinforced Hull Armor Plates
  if ((upgrades.hullArmor || 0) > 0) {
    const armorMat = new THREE.MeshStandardMaterial({ color: 0x3b444f, roughness: 0.42, metalness: 0.85 });
    const platesPerSide = 2 + (upgrades.hullArmor || 0);
    for (const side of [-1, 1]) {
      for (let i = 0; i < platesPerSide; i++) {
        const z = -12 + (i * 26) / Math.max(1, platesPerSide - 1);
        const plate = new THREE.Mesh(new THREE.BoxGeometry(0.32, 2.5, 4.2), armorMat);
        plate.position.set(side * 6.24, 2.2, z);
        root.add(plate);
      }
    }
  }

  // 5. LRAD Acoustic Cannon Dish
  let lradRing = null;
  if ((upgrades.lrad || 0) > 0) {
    const lradGroup = new THREE.Group();
    lradGroup.position.set(0, 14.3, -10.1);
    const dish = new THREE.Mesh(new THREE.CylinderGeometry(0.95, 0.65, 0.35, 16), whiteMat);
    dish.rotation.x = Math.PI / 2;
    lradGroup.add(dish);
    lradRing = new THREE.Mesh(
      new THREE.RingGeometry(1.1, 1.45, 24),
      new THREE.MeshBasicMaterial({ color: 0x66e0ff, side: THREE.DoubleSide, transparent: true, opacity: 0.0 })
    );
    lradRing.position.z = 0.4;
    lradGroup.add(lradRing);
    root.add(lradGroup);
  }

  // 6. Flare / Chaff Countermeasure Pods
  if ((upgrades.flares || 0) > 0) {
    for (const side of [-1, 1]) {
      const pod = new THREE.Mesh(new THREE.BoxGeometry(0.65, 0.55, 0.9), darkMetal);
      pod.position.set(side * 6.2, 13.7, -13.2);
      pod.rotation.z = side * -0.4;
      root.add(pod);
    }
  }

  // 7. Armed Security Team silhouettes
  const secLvl = upgrades.securityTeam || 0;
  if (secLvl > 0) {
    const vestMat = new THREE.MeshStandardMaterial({ color: 0x20272e, roughness: 0.7 });
    const headMat = new THREE.MeshStandardMaterial({ color: 0xc99c7b, roughness: 0.6 });
    const spots = [
      [-5.1, 4.7, 11], [5.1, 4.7, 11],
      [-5.1, 4.7, -4], [5.1, 4.7, -4],
      [-4.4, 9.1, -9.8], [4.4, 9.1, -9.8]
    ];
    for (let i = 0; i < Math.min(secLvl * 2, spots.length); i++) {
      const [sx, sy, sz] = spots[i];
      const guard = new THREE.Group();
      guard.position.set(sx, sy, sz);
      const body = new THREE.Mesh(new THREE.CapsuleGeometry(0.28, 0.85, 4, 6), vestMat);
      const head = new THREE.Mesh(new THREE.SphereGeometry(0.22, 8, 8), headMat);
      head.position.y = 0.75;
      guard.add(body, head);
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
      pivot.position.set(side * 5.2, 13.7, -10.5);
      const spot = new THREE.SpotLight(0xdff2ff, 110, 140, Math.PI / 6.5, 0.45, 1.3);
      spot.position.set(0, 0, 0);
      const target = new THREE.Object3D();
      target.position.set(side * 18, -12, 48);
      pivot.add(target);
      spot.target = target;
      pivot.add(spot);

      const coneGeo = new THREE.ConeGeometry(8.5, 58, 16, 1, true);
      coneGeo.translate(0, -29, 0);
      coneGeo.rotateX(-Math.PI / 2);
      const cone = new THREE.Mesh(coneGeo, coneMat);
      cone.lookAt(target.position);
      pivot.add(cone);

      root.add(pivot);
      searchlights.push({ pivot, side });
    }
  }

  root.scale.setScalar(scale);

  return {
    root,
    radarPivot,
    turrets,
    waterMonitors,
    lradRing,
    searchlights,
    funnelOffset: new THREE.Vector3(0, 14.0 * scale, -16.8 * scale),
    length: 44 * scale,
    beam: 12.6 * scale
  };
}

export function createPirateSkiff(upgrades = {}, variant = 'enemy') {
  const root = new THREE.Group();
  const hullTint = variant === 'player' ? '#4f5d6b' : variant === 'wingman' ? '#3d6352' : '#6b4f3a';
  const hullMat = getWoodSkiffMaterial(hullTint);
  const innerMat = new THREE.MeshStandardMaterial({ color: 0x2c3035, roughness: 0.8 });
  const motorMat = new THREE.MeshStandardMaterial({ color: 0x1a1e24, roughness: 0.4, metalness: 0.75 });
  const crewMat = new THREE.MeshStandardMaterial({ color: variant === 'player' ? 0x223344 : 0x3b2c22, roughness: 0.8 });
  const skinMat = new THREE.MeshStandardMaterial({ color: 0x704a32, roughness: 0.7 });

  // Open hull body (bow points +Z)
  const hull = new THREE.Mesh(new THREE.BoxGeometry(2.3, 0.95, 6.2), hullMat);
  hull.position.set(0, 0.45, 0);
  hull.castShadow = true;
  root.add(hull);

  // Pointed fast bow
  const bowGeo = new THREE.ConeGeometry(1.45, 3.0, 4);
  bowGeo.rotateY(Math.PI / 4);
  bowGeo.rotateX(Math.PI / 2);
  const bow = new THREE.Mesh(bowGeo, hullMat);
  bow.scale.set(1.08, 0.62, 1.0);
  bow.position.set(0, 0.55, 4.5);
  bow.castShadow = true;
  root.add(bow);

  // Open cockpit recess
  const recess = new THREE.Mesh(new THREE.BoxGeometry(1.85, 0.4, 4.8), innerMat);
  recess.position.set(0, 0.8, 0.2);
  root.add(recess);

  // Twin or single outboard motors
  const outLvl = upgrades.outboards || 1;
  const motorCount = outLvl >= 2 ? 2 : 1;
  for (let i = 0; i < motorCount; i++) {
    const mx = motorCount === 2 ? (i === 0 ? -0.52 : 0.52) : 0;
    const motor = new THREE.Mesh(new THREE.BoxGeometry(0.45, 1.05, 0.65), motorMat);
    motor.position.set(mx, 0.55, -3.35);
    root.add(motor);
  }

  // Crew silhouettes (helmsman + bow gunner)
  const addCrew = (x, z) => {
    const g = new THREE.Group();
    g.position.set(x, 1.15, z);
    const body = new THREE.Mesh(new THREE.CapsuleGeometry(0.24, 0.65, 4, 6), crewMat);
    const head = new THREE.Mesh(new THREE.SphereGeometry(0.2, 8, 8), skinMat);
    head.position.y = 0.62;
    g.add(body, head);
    root.add(g);
  };
  addCrew(0, -1.7);
  addCrew(0.15, 1.5);

  // Bow-mounted HMG swivel
  const gunPivot = new THREE.Group();
  gunPivot.position.set(0, 1.35, 2.55);
  const gunBarrel = new THREE.Mesh(
    new THREE.CylinderGeometry(0.06, 0.08, 1.6, 6),
    motorMat
  );
  gunBarrel.rotation.x = Math.PI / 2;
  gunBarrel.position.z = 0.7;
  gunPivot.add(gunBarrel);
  root.add(gunPivot);

  // Reinforced hull ribs if upgraded
  if ((upgrades.skiffHull || 0) > 0) {
    const ribMat = new THREE.MeshStandardMaterial({ color: 0x4b5563, roughness: 0.4, metalness: 0.85 });
    for (const side of [-1, 1]) {
      const strip = new THREE.Mesh(new THREE.BoxGeometry(0.16, 0.5, 5.8), ribMat);
      strip.position.set(side * 1.2, 0.62, 0);
      root.add(strip);
    }
  }

  // Boarding ladder on side if grapples upgraded
  if ((upgrades.grapples || 0) > 0) {
    const ladMat = new THREE.MeshStandardMaterial({ color: 0xd0d7de, roughness: 0.35, metalness: 0.85 });
    const ladder = new THREE.Mesh(new THREE.BoxGeometry(0.12, 0.45, 3.6), ladMat);
    ladder.position.set(-1.18, 0.95, 0.4);
    root.add(ladder);
  }

  return { root, gunPivot };
}

export function createDestinationPort(distanceZ) {
  const port = new THREE.Group();
  port.position.set(0, 0, distanceZ + 95);

  const concreteMat = new THREE.MeshStandardMaterial({ color: 0x8f8c82, roughness: 0.9, metalness: 0.05 });
  const craneRed = new THREE.MeshStandardMaterial({ color: 0xc9352b, roughness: 0.5, metalness: 0.45 });
  const whiteMat = new THREE.MeshStandardMaterial({ color: 0xf0f4f8, roughness: 0.5 });

  // Main quay & breakwater piers framing the harbor channel
  const mainQuay = new THREE.Mesh(new THREE.BoxGeometry(260, 10, 55), concreteMat);
  mainQuay.position.set(0, 2.5, 40);
  mainQuay.receiveShadow = true;
  port.add(mainQuay);

  const pierL = new THREE.Mesh(new THREE.BoxGeometry(36, 7, 130), concreteMat);
  pierL.position.set(-112, 1.5, -25);
  const pierR = new THREE.Mesh(new THREE.BoxGeometry(36, 7, 130), concreteMat);
  pierR.position.set(112, 1.5, -25);
  port.add(pierL, pierR);

  // 3 Towering Container Gantry Cranes
  for (const cx of [-68, 0, 68]) {
    const crane = new THREE.Group();
    crane.position.set(cx, 7.5, 22);
    const legGeo = new THREE.BoxGeometry(2.2, 34, 2.2);
    const l1 = new THREE.Mesh(legGeo, craneRed); l1.position.set(-7, 17, 0);
    const l2 = new THREE.Mesh(legGeo, craneRed); l2.position.set(7, 17, 0);
    const cross = new THREE.Mesh(new THREE.BoxGeometry(17, 2.4, 3.2), craneRed); cross.position.set(0, 26, 0);
    const boom = new THREE.Mesh(new THREE.BoxGeometry(3.2, 2.6, 48), whiteMat); boom.position.set(0, 28, -14);
    crane.add(l1, l2, cross, boom);
    port.add(crane);
  }

  // Stacked port containers
  const colors = ['red', 'blue', 'orange', 'green', 'slate'];
  for (let i = 0; i < 12; i++) {
    const box = new THREE.Mesh(new THREE.BoxGeometry(6, 4.5, 13), getContainerMaterial(colors[i % colors.length]));
    box.position.set(-85 + i * 15, 9.8, 48);
    port.add(box);
  }

  // Lighthouse on starboard breakwater with rotating beacon
  const lhBase = new THREE.Mesh(new THREE.CylinderGeometry(3.4, 4.8, 28, 14), whiteMat);
  lhBase.position.set(112, 18, -82);
  const lhBand = new THREE.Mesh(new THREE.CylinderGeometry(3.7, 4.1, 7, 14), craneRed);
  lhBand.position.set(112, 22, -82);
  const lhLamp = new THREE.Mesh(
    new THREE.SphereGeometry(2.4, 12, 12),
    new THREE.MeshBasicMaterial({ color: 0xffe999 })
  );
  lhLamp.position.set(112, 33.5, -82);
  port.add(lhBase, lhBand, lhLamp);

  const beaconLight = new THREE.PointLight(0xffe088, 180, 240, 1.4);
  beaconLight.position.set(112, 34, -82);
  port.add(beaconLight);

  // Harbor approach channel buoys (Port Red / Starboard Green)
  const buoys = [];
  for (let i = 0; i < 3; i++) {
    const bz = -115 - i * 48;
    for (const side of [-1, 1]) {
      const b = new THREE.Group();
      b.position.set(side * 46, 0.5, bz);
      const col = side < 0 ? 0xff3333 : 0x22ee66;
      const body = new THREE.Mesh(new THREE.CylinderGeometry(1.1, 1.5, 2.8, 10), new THREE.MeshStandardMaterial({ color: col, roughness: 0.5 }));
      const bulb = new THREE.Mesh(new THREE.SphereGeometry(0.65, 8, 8), new THREE.MeshBasicMaterial({ color: col }));
      bulb.position.y = 2.1;
      b.add(body, bulb);
      port.add(b);
      buoys.push(b);
    }
  }

  return { root: port, lhLamp, beaconLight, buoys };
}
