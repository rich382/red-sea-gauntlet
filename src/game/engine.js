// Main 3D WebGL Game Engine for RED SEA GAUNTLET
// Features EffectComposer + UnrealBloomPass + OutputPass, Three-Quarter Naval Chase Camera
// with mouse-wheel zoom & recoil shake, dynamic Pirate speed FOV, and live wake ribbons.

import * as THREE from 'three';
import { EffectComposer } from 'three/examples/jsm/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/examples/jsm/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/examples/jsm/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/examples/jsm/postprocessing/OutputPass.js';
import { WEATHER_PRESETS } from '../data/vessels.js';
import { computeCaptainStats, computePirateStats } from '../data/upgrades.js';
import { createOcean, sampleWave } from './ocean.js';
import { createSkyAndLighting } from './sky.js';
import { createCargoShip, createPirateSkiff, createDestinationPort, seatWakeOnWater } from './vessels3d.js';
import { FxManager } from './fx.js';

// Branches avoid propagating NaN; mix() would evaluate both of its inputs.
const SAFE_HDR_GLSL = "vec3 safeHdr(vec3 c) {\n  vec3 result = vec3(0.0);\n  if (abs(c.r) <= 1000000.0) result.r = clamp(c.r, 0.0, 12.0);\n  if (abs(c.g) <= 1000000.0) result.g = clamp(c.g, 0.0, 12.0);\n  if (abs(c.b) <= 1000000.0) result.b = clamp(c.b, 0.0, 12.0);\n  return result;\n}";

function patchShader(material, pattern, replacement) {
  const source = material.fragmentShader;
  if (!pattern.test(source) || !/void\s+main\s*\(/.test(source)) throw new Error('Could not add HDR safety guard to ' + material.name);
  pattern.lastIndex = 0;
  material.fragmentShader = source
    .replace(pattern, replacement)
    .replace(/void\s+main\s*\(/, SAFE_HDR_GLSL + '\nvoid main(');
  material.needsUpdate = true;
}

export class GameEngine {
  constructor(canvas, radarCanvas, soundEngine, callbacks = {}) {
    this.canvas = canvas;
    this.radarCanvas = radarCanvas;
    this.radarCtx = radarCanvas ? radarCanvas.getContext('2d') : null;
    this.sound = soundEngine;
    this.callbacks = callbacks;

    this.renderer = new THREE.WebGLRenderer({
      canvas,
      antialias: true,
      powerPreference: 'high-performance',
      preserveDrawingBuffer: true
    });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
    this.renderer.setSize(window.innerWidth, window.innerHeight);
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 0.74;
    this.renderer.shadowMap.enabled = true;
    this.renderer.shadowMap.type = THREE.PCFSoftShadowMap;

    this.scene = new THREE.Scene();
    this.camera = new THREE.PerspectiveCamera(52, window.innerWidth / window.innerHeight, 0.5, 2200);
    this.camera.position.set(34, 18, -36);

    // Post-processing pipeline: Render -> subtle crisp UnrealBloom -> ACES OutputPass
    this.composer = new EffectComposer(this.renderer);
    this.composer.addPass(new RenderPass(this.scene, this.camera));
    this.bloomPass = new UnrealBloomPass(
      new THREE.Vector2(window.innerWidth, window.innerHeight),
      0.16, // restrained specular bloom so the sky stays maritime blue
      0.26, // tight radius
      1.48  // HDR threshold keeps hull paint and sky stable while catching chrome, glass, and tracers
    );
    patchShader(this.bloomPass.materialHighPassFilter, /vec4\s+texel\s*=\s*texture2D\(\s*tDiffuse\s*,\s*vUv\s*\)\s*;/, '$& texel.rgb = safeHdr(texel.rgb);');
    patchShader(this.bloomPass.compositeMaterial, /texture2D\(\s*blurTexture[1-5]\s*,\s*vUv\s*\)/g, 'vec4(safeHdr($&.rgb), 1.0)');
    this.composer.addPass(this.bloomPass);
    this.outputPass = new OutputPass();
    patchShader(this.outputPass.material, /gl_FragColor\s*=\s*texture2D\(\s*tDiffuse\s*,\s*vUv\s*\)\s*;/, '$& gl_FragColor.rgb = safeHdr(gl_FragColor.rgb);');
    this.composer.addPass(this.outputPass);

    const initialWeather = WEATHER_PRESETS.sunset;
    this.weather = initialWeather;
    this.waveScale = 1.05;
    this.sky = createSkyAndLighting(this.scene, this.renderer, initialWeather);
    this.ocean = createOcean(initialWeather, this.waveScale);
    this.scene.add(this.ocean.mesh);

    this.fx = new FxManager(this.scene);

    // Runtime state
    this.mode = 'menu';
    this.paused = false;
    this.time = 0;
    this.cameraZoom = 1.0;
    this.cameraShake = 0;
    this.missionEntities = new THREE.Group();
    this.scene.add(this.missionEntities);

    // Input state
    this.keys = new Set();
    this.mouseNdc = new THREE.Vector2(0, 0);
    this.mouseDown = false;
    this.rightMouseDown = false;
    this.raycaster = new THREE.Raycaster();
    this.aimPlane = new THREE.Plane(new THREE.Vector3(0, 1, 0), -1.4);
    this.aimPoint = new THREE.Vector3(0, 1.4, 60);
    this.lockedTarget = null;
    this.primaryBurstTimer = 0;
    this._setupAimIndicators();

    this.showcase = null;
    this.mission = null;
    this.hudAccumulator = 0;
    this.lastFrame = performance.now();

    this._bindInputs();
    this._setupMenuShowcase();
    this._animate();
  }

  _bindInputs() {
    window.addEventListener('resize', () => {
      const w = window.innerWidth;
      const h = window.innerHeight;
      this.camera.aspect = w / h;
      this.camera.updateProjectionMatrix();
      this.renderer.setSize(w, h);
      this.composer.setSize(w, h);
    });

    window.addEventListener('wheel', (e) => {
      if (this.mode === 'menu') return;
      this.cameraZoom = THREE.MathUtils.clamp(this.cameraZoom + e.deltaY * 0.0008, 0.68, 1.45);
    }, { passive: true });

    window.addEventListener('keydown', (e) => {
      const code = e.code;
      this.keys.add(code);
      if (code === 'KeyM' && !e.repeat) {
        const muted = this.sound.toggleMute();
        if (this.callbacks.onMuteChange) this.callbacks.onMuteChange(muted);
      }
      if (code === 'KeyF' && !e.repeat && this.mode === 'captain' && !this.paused) {
        this.triggerFlares();
      }
      if (code === 'KeyQ' && !e.repeat && !this.paused) {
        if (this.mode === 'captain') this.triggerWaterCannon();
        else if (this.mode === 'pirate') this.triggerPirateRpg();
      }
      if (code === 'Escape' && !e.repeat && this.mode !== 'menu') {
        this.setPaused(!this.paused);
      }
    });

    window.addEventListener('keyup', (e) => {
      this.keys.delete(e.code);
    });

    window.addEventListener('mousemove', (e) => {
      this.mouseNdc.x = (e.clientX / window.innerWidth) * 2 - 1;
      this.mouseNdc.y = -(e.clientY / window.innerHeight) * 2 + 1;
    });

    this.canvas.addEventListener('mousedown', (e) => {
      this.sound.init();
      if (e.button === 0) this.mouseDown = true;
      if (e.button === 2) {
        this.rightMouseDown = true;
        if (!this.paused) {
          if (this.mode === 'captain') this.triggerWaterCannon();
          else if (this.mode === 'pirate') this.triggerPirateRpg();
        }
      }
    });

    window.addEventListener('mouseup', (e) => {
      if (e.button === 0) this.mouseDown = false;
      if (e.button === 2) this.rightMouseDown = false;
    });

    window.addEventListener('contextmenu', (e) => {
      if (this.mode !== 'menu') e.preventDefault();
    });
  }

  _setupAimIndicators() {
    // 3D water-surface aim reticle (ring + 4 crosshair ticks + center dot)
    this.aimReticle = new THREE.Group();
    const ringGeo = new THREE.RingGeometry(2.3, 2.85, 32);
    ringGeo.rotateX(-Math.PI / 2);
    this.aimReticleMat = new THREE.MeshBasicMaterial({
      color: new THREE.Color(0.35, 2.2, 2.6),
      transparent: true,
      opacity: 0.9,
      side: THREE.DoubleSide,
      depthWrite: false
    });
    const outerRing = new THREE.Mesh(ringGeo, this.aimReticleMat);
    const dotGeo = new THREE.CircleGeometry(0.45, 16);
    dotGeo.rotateX(-Math.PI / 2);
    const dot = new THREE.Mesh(dotGeo, this.aimReticleMat);
    this.aimReticle.add(outerRing, dot);
    const tickGeo = new THREE.PlaneGeometry(0.32, 1.45);
    tickGeo.rotateX(-Math.PI / 2);
    for (let i = 0; i < 4; i++) {
      const a = (i * Math.PI) / 2;
      const tick = new THREE.Mesh(tickGeo, this.aimReticleMat);
      tick.position.set(Math.sin(a) * 3.8, 0.02, Math.cos(a) * 3.8);
      tick.rotation.y = a;
      this.aimReticle.add(tick);
    }
    this.aimReticle.renderOrder = 6;
    this.aimReticle.visible = false;
    this.scene.add(this.aimReticle);

    // Glowing target-lock ring around locked skiff / target vessel
    this.lockRing = new THREE.Group();
    const lockGeo = new THREE.RingGeometry(4.6, 5.4, 36);
    lockGeo.rotateX(-Math.PI / 2);
    this.lockRingMat = new THREE.MeshBasicMaterial({
      color: new THREE.Color(3.0, 0.85, 0.25),
      transparent: true,
      opacity: 0.92,
      side: THREE.DoubleSide,
      depthWrite: false
    });
    const lockMesh = new THREE.Mesh(lockGeo, this.lockRingMat);
    this.lockRing.add(lockMesh);
    this.lockRing.renderOrder = 6;
    this.lockRing.visible = false;
    this.scene.add(this.lockRing);
  }

  _emitCallout(text, tone = 'info') {
    if (this.callbacks.onCallout) this.callbacks.onCallout(text, tone);
  }

  projectToScreen(worldPos) {
    const v = worldPos.clone().project(this.camera);
    const visible = v.z >= -1 && v.z <= 1;
    return {
      x: (v.x * 0.5 + 0.5) * window.innerWidth,
      y: (-v.y * 0.5 + 0.5) * window.innerHeight,
      ndcX: v.x,
      ndcY: v.y,
      visible
    };
  }

  _closestPointOnSegment(a, b, p) {
    const ab = b.clone().sub(a);
    const lenSq = ab.lengthSq();
    if (lenSq < 1e-6) return a.clone();
    const t = THREE.MathUtils.clamp(p.clone().sub(a).dot(ab) / lenSq, 0, 1);
    return a.clone().addScaledVector(ab, t);
  }

  setPaused(flag) {
    this.paused = !!flag;
    if (this.callbacks.onPauseChange) this.callbacks.onPauseChange(this.paused);
  }

  _addShake(amount) {
    this.cameraShake = Math.min(2.2, this.cameraShake + amount);
  }

  _clearMissionScene() {
    while (this.missionEntities.children.length > 0) {
      this.missionEntities.remove(this.missionEntities.children[0]);
    }
    this.fx.clear();
    this.showcase = null;
    this.mission = null;
    this.lockedTarget = null;
    this.primaryBurstTimer = 0;
    if (this.aimReticle) this.aimReticle.visible = false;
    if (this.lockRing) this.lockRing.visible = false;
    this.camera.fov = 52;
    this.camera.updateProjectionMatrix();
  }

  _setupMenuShowcase(upgrades = { turrets: 2, barbedWire: 1, waterCannon: 1, hullArmor: 1 }) {
    this._clearMissionScene();
    this.mode = 'menu';
    this.paused = false;
    this.weather = WEATHER_PRESETS.sunset;
    this.waveScale = 1.0;
    this.sky.applyWeather(this.weather);
    this.ocean.applyWeather(this.weather, this.waveScale);

    const ship = createCargoShip(upgrades, false, 1.0);
    this.missionEntities.add(ship.root);

    // Add 2 dramatic flanking pirate skiffs for the Title Screen showcase!
    const sk1 = createPirateSkiff({ outboards: 2, grapples: 1 }, 'enemy');
    const sk2 = createPirateSkiff({ outboards: 2 }, 'enemy');
    this.missionEntities.add(sk1.root, sk2.root);

    this.showcase = {
      main: ship,
      flankers: [
        { model: sk1, offset: new THREE.Vector3(24, 0, -4), heading: 0.18 },
        { model: sk2, offset: new THREE.Vector3(-28, 0, 10), heading: 0.34 }
      ],
      isSkiff: false
    };
    this.sound.updateEngine(0, false, false);
  }

  showPortPreview(career) {
    this._clearMissionScene();
    this.mode = 'menu';
    this.paused = false;
    this.weather = career.role === 'pirate' ? WEATHER_PRESETS.sunset : WEATHER_PRESETS.noon;
    this.waveScale = 0.85;
    this.sky.applyWeather(this.weather);
    this.ocean.applyWeather(this.weather, this.waveScale);

    if (career.role === 'pirate') {
      const skiff = createPirateSkiff(career.upgrades, 'player');
      skiff.root.scale.setScalar(2.3);
      this.missionEntities.add(skiff.root);
      this.showcase = { main: skiff, flankers: [], isSkiff: true };
    } else {
      const ship = createCargoShip(career.upgrades, false, 1.0);
      this.missionEntities.add(ship.root);
      this.showcase = { main: ship, flankers: [], isSkiff: false };
    }
    this.sound.updateEngine(0, false, false);
  }

  startCaptainMission(career, contract) {
    this.sound.init();
    this._clearMissionScene();
    this.mode = 'captain';
    this.paused = false;
    this.cameraZoom = 1.0;

    const preset = WEATHER_PRESETS[contract.weather] || WEATHER_PRESETS.noon;
    this.weather = preset;
    this.waveScale = contract.waveHeightScale || 1.0;
    this.sky.applyWeather(preset);
    this.ocean.applyWeather(preset, this.waveScale);

    const effectiveUpgrades = {
      ...career.upgrades,
      waterCannon: Math.max(1, career.upgrades.waterCannon || 0)
    };
    const stats = computeCaptainStats(effectiveUpgrades);
    const shipModel = createCargoShip(effectiveUpgrades, preset.isNight, 1.0);
    this.missionEntities.add(shipModel.root);

    const port = createDestinationPort(contract.distance);
    this.missionEntities.add(port.root);

    // Position camera immediately in dramatic 3/4 naval chase view
    this.camera.position.set(22, 18, -44);
    this.camera.lookAt(0, 3.4, 14);

    this.mission = {
      role: 'captain',
      contract,
      stats,
      ship: {
        model: shipModel,
        pos: new THREE.Vector3(0, 0, 0),
        heading: 0,
        speed: stats.maxSpeed * 0.65,
        hp: Math.max(25, Math.min(stats.maxHp, career.hullHp)),
        maxHp: stats.maxHp,
        turretCooldown: 0,
        securityCooldown: 0,
        waterCooldown: 0,
        waterCooldownMax: stats.waterCooldownMax,
        waterActiveTimer: 0,
        waterSprayTick: 0,
        lradTimer: 0,
        flareCharges: stats.flareCharges,
        flareCooldown: 0,
        flareCooldownMax: stats.flareCooldown,
        flareActiveTimer: 0,
        smokeTimer: 0,
        sprayTimer: 0
      },
      port,
      skiffs: [],
      waveIndex: 0,
      waveTimer: 0,
      clearTimer: 0,
      harasserPacks: 0,
      pendingUnits: [],
      waveLog: [],
      skiffsDefeated: 0,
      boardingProgress: 0,
      statsCounters: { shotsFired: 0, hits: 0, waterCannonUses: 0, flaresLaunched: 0, rpgsDeflected: 0 },
      ended: false
    };

    this._updateWaveDirector(0);
  }

  startPirateMission(career, contract) {
    this.sound.init();
    this._clearMissionScene();
    this.mode = 'pirate';
    this.paused = false;
    this.cameraZoom = 1.0;

    const preset = WEATHER_PRESETS[contract.weather] || WEATHER_PRESETS.sunset;
    this.weather = preset;
    this.waveScale = contract.waveHeightScale || 1.0;
    this.sky.applyWeather(preset);
    this.ocean.applyWeather(preset, this.waveScale);

    const stats = computePirateStats(career.upgrades);
    const playerSkiff = createPirateSkiff(career.upgrades, 'player');
    this.missionEntities.add(playerSkiff.root);

    const targetShipModel = createCargoShip(contract.targetUpgrades, preset.isNight, contract.targetScale || 1.0);
    this.missionEntities.add(targetShipModel.root);

    const port = createDestinationPort(contract.escapeDistance);
    this.missionEntities.add(port.root);

    const wingmen = [];
    for (let i = 0; i < stats.wingmanCount; i++) {
      const wmModel = createPirateSkiff({ outboards: 2, hmg: 2 }, 'wingman');
      this.missionEntities.add(wmModel.root);
      const side = i % 2 === 0 ? -1 : 1;
      wingmen.push({
        model: wmModel,
        pos: new THREE.Vector3(side * (24 + i * 10), 0, -20 - i * 12),
        heading: 0,
        speed: 22,
        hp: 95,
        maxHp: 95,
        fireCooldown: 0.5 + Math.random(),
        sprayTimer: 0,
        side
      });
    }

    const targetStats = computeCaptainStats(contract.targetUpgrades);

    this.camera.position.set(-46, 8.5, -50);
    this.camera.lookAt(-12, 4, 25);

    this.mission = {
      role: 'pirate',
      contract,
      stats,
      player: {
        model: playerSkiff,
        pos: new THREE.Vector3(-38, 0, -34),
        heading: 0.28,
        speed: stats.maxSpeed * 0.65,
        knockbackVel: new THREE.Vector3(),
        hp: Math.max(20, Math.min(stats.maxHp, career.hullHp)),
        maxHp: stats.maxHp,
        fireCooldown: 0,
        rpgCooldown: 0,
        sprayTimer: 0
      },
      target: {
        model: targetShipModel,
        stats: targetStats,
        pos: new THREE.Vector3(0, 0, 52),
        heading: 0,
        speed: contract.targetSpeed,
        hp: contract.targetHp,
        maxHp: contract.targetHp,
        turretCooldown: 1.0,
        waterCooldown: 0,
        lradTimer: 0,
        suppressedTimer: 0,
        smokeTimer: 0,
        sprayTimer: 0
      },
      wingmen,
      port,
      captureProgress: 0,
      escorts: [],
      escortCalled: false,
      escortTimer: 0,
      statsCounters: { shotsFired: 0, hits: 0, rpgsFired: 0 },
      ended: false
    };
  }

  triggerPrimaryBurst() {
    if (this.mode === 'menu' || !this.mission || this.mission.ended || this.paused) return;
    this.sound.init();
    this.primaryBurstTimer = 0.45;
  }

  triggerFlares() {
    if (this.mode !== 'captain' || !this.mission || this.mission.ended || this.paused) return;
    this.sound.init();
    const s = this.mission.ship;
    if (s.flareCharges <= 0) {
      this._emitCallout('No flares left — upgrade Flare Pods in Armory', 'warn');
      return false;
    }
    if (s.flareCooldown > 0) return false;
    s.flareCharges -= 1;
    s.flareCooldown = this.mission.stats.flareCooldown;
    s.flareCooldownMax = this.mission.stats.flareCooldown;
    s.flareActiveTimer = 3.6;
    const fwd = new THREE.Vector3(Math.sin(s.heading), 0, Math.cos(s.heading));
    const origin = s.pos.clone().add(new THREE.Vector3(0, 12.5, 0));
    this.fx.spawnFlareBurst(origin, fwd, this.mission.stats.flareRadius || 40);
    this.sound.playFlare();
    this.mission.statsCounters.flaresLaunched += 1;
    this._emitCallout(`FLARES DEPLOYED! (${s.flareCharges} left)`, 'amber');
    this._emitHud();
    return true;
  }

  triggerWaterCannon() {
    if (this.mode !== 'captain' || !this.mission || this.mission.ended || this.paused) return false;
    this.sound.init();
    const s = this.mission.ship;
    const st = this.mission.stats;
    if (st.waterLevel <= 0) return false;
    if (s.waterCooldown > 0 && s.waterActiveTimer <= 0) return false;
    if (s.waterActiveTimer > 0) return true;
    s.waterActiveTimer = st.waterDuration || 1.75;
    s.waterCooldown = st.waterCooldownMax || 4.2;
    s.waterCooldownMax = st.waterCooldownMax || 4.2;
    s.waterSprayTick = 0;
    this.mission.statsCounters.waterCannonUses += 1;
    this.sound.playWaterCannon();
    this._emitCallout('WATER CANNON ENGAGED!', 'cyan');
    this._emitHud();
    return true;
  }

  triggerWaterCannonPulse() {
    return this.triggerWaterCannon();
  }

  triggerPirateRpg() {
    if (this.mode !== 'pirate' || !this.mission || this.mission.ended || this.paused) return false;
    this.sound.init();
    const p = this.mission.player;
    const t = this.mission.target;
    const st = this.mission.stats;
    if (st.rpgLevel <= 0) {
      this._emitCallout('RPG-7 not owned — buy in Pirate Hideout', 'warn');
      return false;
    }
    if (p.rpgCooldown > 0) return false;
    p.rpgCooldown = st.rpgCooldown;
    const origin = p.pos.clone().add(new THREE.Vector3(0, 2.2, 0));
    // Smart aim: aim straight at target cargo hull if locked or cursor is close
    const targetPoint = this.lockedTarget === t
      ? t.pos.clone().add(new THREE.Vector3(0, 3.6, 0))
      : this.aimPoint.clone().setY(Math.max(2.6, this.aimPoint.y));
    const speed = 72;
    const toTarget = targetPoint.clone().sub(origin);
    const flightT = toTarget.length() / speed;
    toTarget.y += 0.5 * 2.2 * flightT * flightT;
    const dir = toTarget.normalize();
    for (let i = 0; i < st.rpgSalvo; i++) {
      const spread = new THREE.Vector3((Math.random() - 0.5) * 0.03, (Math.random() - 0.5) * 0.015, (Math.random() - 0.5) * 0.03);
      const vel = dir.clone().add(spread).normalize().multiplyScalar(speed);
      this.fx.spawnProjectile({
        origin,
        velocity: vel,
        owner: 'player',
        type: 'rpg',
        damage: st.rpgDamage
      });
    }
    this.mission.statsCounters.rpgsFired += st.rpgSalvo;
    this._addShake(0.45);
    this.sound.playRpgLaunch();
    this._emitCallout('RPG-7 LAUNCHED!', 'amber');
    this._emitHud();
    return true;
  }

  _archetypeStats(type, contract) {
    const tier = contract.threatLevel || 1;
    const hpTable = {
      raider: [68, 92, 118, 142],
      rusher: [56, 78, 98, 118],
      rpg: [62, 88, 112, 138],
      heavy: [90, 140, 190, 245],
      scout: [48, 64, 82, 100]
    };
    const speedTable = {
      raider: 23,
      rusher: 32,
      rpg: 18,
      heavy: 19,
      scout: 28
    };
    const hp = (hpTable[type] || hpTable.raider)[Math.min(3, tier - 1)];
    const speed = (speedTable[type] || 23) + (contract.skiffSpeedBonus || 0);
    return { hp, speed };
  }

  _spawnSkiff(type, side, opts = {}) {
    const m = this.mission;
    const contract = m.contract;
    const stats = this._archetypeStats(type, contract);
    const spawnDist = (opts.spawnDist || 105) + Math.random() * 40;
    const ahead = opts.ahead == null ? 40 + Math.random() * 55 : opts.ahead;
    const sx = m.ship.pos.x + side * spawnDist;
    const sz = m.ship.pos.z + ahead;
    const visual = type === 'scout' ? 'raider' : type;
    const skiffModel = createPirateSkiff({ outboards: type === 'rusher' || type === 'scout' ? 2 : 1 }, visual);
    this.missionEntities.add(skiffModel.root);
    m.skiffs.push({
      model: skiffModel,
      type,
      pos: new THREE.Vector3(sx, 0, sz),
      heading: Math.atan2(m.ship.pos.x - sx, m.ship.pos.z - sz),
      speed: stats.speed,
      knockbackVel: new THREE.Vector3(),
      hp: stats.hp,
      maxHp: stats.hp,
      side,
      weavePhase: Math.random() * Math.PI * 2,
      fireCooldown: 0.8 + Math.random() * 1.1,
      rpgCooldown: type === 'rpg' || type === 'heavy' ? 3.2 + Math.random() * 2 : 99,
      rpgWindup: 0,
      hasRpg: type === 'rpg' || type === 'heavy',
      sprayTimer: 0,
      orbitDir: side >= 0 ? 1 : -1
    });
  }

  _spawnCaptainWave(wave, harasser = false) {
    const m = this.mission;
    if (!m || m.role !== 'captain') return;
    const units = wave.units || ['raider', 'raider'];
    const cap = (m.contract.maxActiveSkiffs || 3) + 1;
    const leftover = [];
    units.forEach((type, i) => {
      if (m.skiffs.length >= cap) {
        leftover.push(type);
        return;
      }
      const side = i % 2 === 0 ? 1 : -1;
      this._spawnSkiff(type, side, harasser ? { spawnDist: 80, ahead: 30 } : {});
    });
    if (leftover.length) m.pendingUnits.push(...leftover);
    if (!harasser) {
      m.waveIndex += 1;
      const progress = m.ship.pos.z / m.contract.distance;
      m.waveLog.push({
        kind: 'wave',
        wave: m.waveIndex,
        progress: Number(progress.toFixed(3)),
        types: units.slice(),
        callout: wave.callout
      });
      this._emitCallout(wave.callout || ('WAVE ' + m.waveIndex + '/' + m.contract.waveSchedule.length), 'amber');
      this.sound.playWaveAlert();
    } else {
      m.harasserPacks += 1;
      m.waveLog.push({
        kind: 'harasser',
        wave: m.waveIndex,
        progress: Number((m.ship.pos.z / m.contract.distance).toFixed(3)),
        types: units.slice()
      });
      this._emitCallout('HARASSER PAIR — FAST SCOUTS FLANKING!', 'warn');
      this.sound.playWaveAlert();
    }
    this._emitHud();
  }

  _updateWaveDirector(dt) {
    const m = this.mission;
    if (!m || m.role !== 'captain' || m.ended) return;
    const activeCap = (m.contract.maxActiveSkiffs || 3) + 1;
    if (m.pendingUnits && m.pendingUnits.length && m.skiffs.length < activeCap) {
      const type = m.pendingUnits.shift();
      const side = m.skiffs.length % 2 === 0 ? 1 : -1;
      this._spawnSkiff(type, side);
    }

    const schedule = m.contract.waveSchedule || [];
    const progress = m.ship.pos.z / m.contract.distance;
    while (m.waveIndex < schedule.length && progress + 1e-6 >= schedule[m.waveIndex].at) {
      this._spawnCaptainWave(schedule[m.waveIndex], false);
    }

    if (m.skiffs.length === 0 && m.waveIndex > 0 && progress < 0.95) m.clearTimer += dt;
    else m.clearTimer = 0;

    const next = schedule[m.waveIndex];
    const speed = Math.max(5, m.ship.speed);
    const secondsToNext = next
      ? Math.max(0, (next.at - progress) * m.contract.distance) / speed
      : Infinity;

    if (m.clearTimer >= 5 && secondsToNext > 10) {
      if (next && secondsToNext <= 16) {
        this._spawnCaptainWave(next, false);
      } else {
        const tier = m.contract.threatLevel || 1;
        const units = tier >= 3 ? ['scout', 'rusher'] : ['scout', 'scout'];
        this._spawnCaptainWave({ units }, true);
      }
      m.clearTimer = 0;
    }
  }

  // 5-point upper-envelope buoyancy so swells NEVER clip through cargo deck or skiff cockpit!
  _applyBuoyancy(obj, x, z, heading, pitchScale = 0.55, rollScale = 0.65, yOffset = 0, halfLen = 4.0, halfBeam = 1.4) {
    const sinH = Math.sin(heading);
    const cosH = Math.cos(heading);
    const mid = sampleWave(x, z, this.time, this.waveScale);
    const bow = sampleWave(x + sinH * halfLen, z + cosH * halfLen, this.time, this.waveScale);
    const stern = sampleWave(x - sinH * halfLen, z - cosH * halfLen, this.time, this.waveScale);
    const port = sampleWave(x - cosH * halfBeam, z + sinH * halfBeam, this.time, this.waveScale);
    const stbd = sampleWave(x + cosH * halfBeam, z - sinH * halfBeam, this.time, this.waveScale);

    const avgY = (mid.height * 2 + bow.height + stern.height + port.height + stbd.height) / 6;
    const maxY = Math.max(mid.height, bow.height, stern.height, port.height, stbd.height);
    // Ride the mean swell, with only a small crest bias so decks stay dry without hovering.
    const envelopeY = avgY * 0.94 + maxY * 0.06;
    obj.position.set(x, envelopeY + yOffset, z);

    const pitchAngle = Math.atan2(stern.height - bow.height, halfLen * 2);
    const rollAngle = Math.atan2(port.height - stbd.height, halfBeam * 2);

    obj.rotation.order = 'YXZ';
    obj.rotation.y = heading;
    obj.rotation.x = THREE.MathUtils.lerp(obj.rotation.x, pitchAngle * pitchScale, 0.14);
    obj.rotation.z = THREE.MathUtils.lerp(obj.rotation.z, rollAngle * rollScale, 0.14);
  }

  _updateAimPoint() {
    this.raycaster.setFromCamera(this.mouseNdc, this.camera);
    const originPos = this.mode === 'captain' && this.mission
      ? this.mission.ship.pos
      : this.mode === 'pirate' && this.mission
        ? this.mission.player.pos
        : new THREE.Vector3();

    const hit = new THREE.Vector3();
    const intersected = this.raycaster.ray.intersectPlane(this.aimPlane, hit);
    if (intersected && hit.distanceTo(this.camera.position) < 420) {
      this.aimPoint.copy(hit);
    } else {
      // Aiming near or above horizon: project forward 125m along camera ray
      this.aimPoint.copy(this.camera.position).addScaledVector(this.raycaster.ray.direction, 125);
      this.aimPoint.y = 1.6;
    }

    // Clamp max range from vessel so reticle stays useful
    const offset = this.aimPoint.clone().sub(originPos);
    offset.y = 0;
    if (offset.length() > 190) {
      offset.setLength(190);
      this.aimPoint.x = originPos.x + offset.x;
      this.aimPoint.z = originPos.z + offset.z;
    }

    // Smart target-lock / generous aim-assist cone
    this.lockedTarget = null;
    if (this.mode === 'captain' && this.mission && this.mission.skiffs.length > 0) {
      let bestSkiff = null;
      let bestScore = Infinity;
      for (const sk of this.mission.skiffs) {
        const skCenter = new THREE.Vector3(sk.pos.x, sk.model.root.position.y + 1.35, sk.pos.z);
        const proj = this.projectToScreen(skCenter);
        if (!proj.visible) continue;
        const ndcDist = Math.hypot(proj.ndcX - this.mouseNdc.x, proj.ndcY - this.mouseNdc.y);
        const rayDist = this.raycaster.ray.distanceToPoint(skCenter);
        const hitDist = Math.hypot(sk.pos.x - this.aimPoint.x, sk.pos.z - this.aimPoint.z);
        if (ndcDist < 0.22 || rayDist < 14 || hitDist < 15) {
          const score = ndcDist * 100 + rayDist * 0.6;
          if (score < bestScore) {
            bestScore = score;
            bestSkiff = sk;
          }
        }
      }
      if (bestSkiff) {
        this.lockedTarget = bestSkiff;
        const leadDist = bestSkiff.pos.distanceTo(originPos);
        const leadT = Math.min(0.65, leadDist / 155);
        const skFwd = new THREE.Vector3(Math.sin(bestSkiff.heading), 0, Math.cos(bestSkiff.heading));
        this.aimPoint.set(
          bestSkiff.pos.x + skFwd.x * bestSkiff.speed * leadT * 0.45,
          bestSkiff.model.root.position.y + 1.35,
          bestSkiff.pos.z + skFwd.z * bestSkiff.speed * leadT * 0.45
        );
      }
    } else if (this.mode === 'pirate' && this.mission) {
      const t = this.mission.target;
      const tCenter = new THREE.Vector3(t.pos.x, t.model.root.position.y + 3.4, t.pos.z);
      const proj = this.projectToScreen(tCenter);
      if (proj.visible) {
        const ndcDist = Math.hypot(proj.ndcX - this.mouseNdc.x, proj.ndcY - this.mouseNdc.y);
        const rayDist = this.raycaster.ray.distanceToPoint(tCenter);
        if (ndcDist < 0.28 || rayDist < 22) {
          this.lockedTarget = t;
          this.aimPoint.copy(tCenter);
        }
      }
    }

    // Update 3D water-surface aim reticle & target-lock ring
    if (this.mode !== 'menu' && this.mission && !this.mission.ended) {
      const waveY = sampleWave(this.aimPoint.x, this.aimPoint.z, this.time, this.waveScale).height;
      this.aimReticle.visible = true;
      this.aimReticle.position.set(this.aimPoint.x, waveY + 0.45, this.aimPoint.z);
      this.aimReticle.rotation.y = this.time * 1.4;
      const locked = !!this.lockedTarget;
      this.aimReticleMat.color.setRGB(locked ? 3.2 : 0.35, locked ? 0.95 : 2.3, locked ? 0.25 : 2.6);

      if (locked) {
        const targetPos = this.lockedTarget.pos;
        const tWaveY = sampleWave(targetPos.x, targetPos.z, this.time, this.waveScale).height;
        this.lockRing.visible = true;
        this.lockRing.position.set(targetPos.x, tWaveY + 0.55, targetPos.z);
        const ringScale = this.mode === 'pirate' ? 2.4 : 1.0 + Math.sin(this.time * 8) * 0.08;
        this.lockRing.scale.setScalar(ringScale);
      } else {
        this.lockRing.visible = false;
      }
    } else {
      this.aimReticle.visible = false;
      this.lockRing.visible = false;
    }
  }

  _applyCameraShake(dt) {
    if (this.cameraShake > 0.01) {
      this.camera.position.x += (Math.random() - 0.5) * this.cameraShake * 0.9;
      this.camera.position.y += (Math.random() - 0.5) * this.cameraShake * 0.7;
      this.cameraShake = Math.max(0, this.cameraShake - dt * 3.8);
    }
  }

  _updateCaptain(dt) {
    const m = this.mission;
    const s = m.ship;
    const st = m.stats;

    const fwdInput = (this.keys.has('KeyW') || this.keys.has('ArrowUp') ? 1 : 0) -
                     (this.keys.has('KeyS') || this.keys.has('ArrowDown') ? 1 : 0);
    const turnInput = (this.keys.has('KeyA') || this.keys.has('ArrowLeft') ? 1 : 0) -
                      (this.keys.has('KeyD') || this.keys.has('ArrowRight') ? 1 : 0);

    const targetSpeed = fwdInput > 0
      ? st.maxSpeed
      : fwdInput < 0
        ? st.maxSpeed * 0.28
        : st.maxSpeed * 0.72;
    s.speed = THREE.MathUtils.lerp(s.speed, targetSpeed, dt * 1.4);
    s.heading += turnInput * st.turnRate * dt;
    s.heading = THREE.MathUtils.clamp(s.heading, -1.05, 1.05);

    const fwd = new THREE.Vector3(Math.sin(s.heading), 0, Math.cos(s.heading));
    const right = new THREE.Vector3(Math.cos(s.heading), 0, -Math.sin(s.heading));
    s.pos.addScaledVector(fwd, s.speed * dt);
    s.pos.x = THREE.MathUtils.clamp(s.pos.x, -160, 160);

    this._applyBuoyancy(s.model.root, s.pos.x, s.pos.z, s.heading, 0.55, 0.65, -0.78, 18.0, 6.0);

    if (s.model.radarPivot) s.model.radarPivot.rotation.y += dt * 2.6;
    if (s.model.wake) s.model.wake.tex.offset.y -= dt * (s.speed * 0.085);
    seatWakeOnWater(s.model, sampleWave(s.pos.x, s.pos.z, this.time, this.waveScale).height);
    for (const sl of s.model.searchlights) {
      sl.pivot.rotation.y = Math.sin(this.time * 0.7 + sl.side) * 0.45;
    }

    // Fine bow spray & funnel diesel exhaust
    s.sprayTimer += dt;
    if (s.sprayTimer > 0.1) {
      s.sprayTimer = 0;
      const bow = s.pos.clone().addScaledVector(fwd, 25);
      this.fx.spawnBowSpray(bow, fwd, 1.15, 4.2);
    }
    s.smokeTimer += dt;
    if (s.smokeTimer > 0.24) {
      s.smokeTimer = 0;
      const funnelWorld = s.model.funnelOffset.clone().applyAxisAngle(new THREE.Vector3(0, 1, 0), s.heading).add(s.pos);
      this.fx.spawnSmokePuff(funnelWorld, 0.85, false);
      if (s.hp < s.maxHp * 0.55) {
        const dmgSpot = s.pos.clone().add(new THREE.Vector3((Math.random() - 0.5) * 6, 5.5, (Math.random() - 0.5) * 14));
        this.fx.spawnSmokePuff(dmgSpot, 1.15, s.hp < s.maxHp * 0.3);
      }
    }

    // Dramatic elevated 3/4 naval chase camera (starboard-aft quarter looking past containers & bow!)
    const zScale = this.cameraZoom;
    const camTargetPos = s.pos.clone()
      .addScaledVector(fwd, -44 * zScale)
      .addScaledVector(right, 22 * zScale)
      .add(new THREE.Vector3(0, 18 * zScale, 0));
    this.camera.position.lerp(camTargetPos, 1 - Math.exp(-4.5 * dt));
    this._applyCameraShake(dt);
    const lookTarget = s.pos.clone().addScaledVector(fwd, 14).add(new THREE.Vector3(0, 3.4, 0));
    this.camera.lookAt(lookTarget);

    this._updateAimPoint();

    // Swivel all deck turrets toward cursor
    for (const t of s.model.turrets) {
      const worldPos = new THREE.Vector3();
      t.mount.getWorldPosition(worldPos);
      const dx = this.aimPoint.x - worldPos.x;
      const dz = this.aimPoint.z - worldPos.z;
      t.swivel.rotation.y = Math.atan2(dx, dz) - s.heading;
    }

    // Player primary fire (.50 cal turrets) — true 3D ballistics with gravity compensation
    s.turretCooldown = Math.max(0, s.turretCooldown - dt);
    this.primaryBurstTimer = Math.max(0, this.primaryBurstTimer - dt);
    const firingPrimary = this.mouseDown || this.keys.has('Space') || this.primaryBurstTimer > 0;
    if (firingPrimary && s.turretCooldown <= 0) {
      s.turretCooldown = 1 / st.turretFireRate;
      const projSpeed = 155;
      for (const t of s.model.turrets) {
        const muzzleWorld = t.muzzleOffset.clone();
        t.swivel.localToWorld(muzzleWorld);
        const targetVec = this.aimPoint.clone().sub(muzzleWorld);
        const dist = Math.max(1, targetVec.length());
        const flightTime = dist / projSpeed;
        // Compensate for bullet gravity drop (2.8 m/s^2 in fx.js)
        targetVec.y += 0.5 * 2.8 * flightTime * flightTime;
        const dir = targetVec.normalize();
        dir.x += (Math.random() - 0.5) * 0.014;
        dir.y += (Math.random() - 0.5) * 0.008;
        dir.z += (Math.random() - 0.5) * 0.014;
        dir.normalize();
        this.fx.spawnMuzzleFlash(muzzleWorld);
        this.fx.spawnProjectile({
          origin: muzzleWorld,
          velocity: dir.multiplyScalar(projSpeed),
          owner: 'player',
          type: 'bullet',
          damage: st.turretDamage
        });
        m.statsCounters.shotsFired += 1;
      }
      this._addShake(0.09);
      this.sound.playGunshot(true);
    }

    // High-Pressure Water Cannon (Q / RMB / HUD button -> 1.75s+ unmistakable pressurized stream)
    s.waterCooldown = Math.max(0, s.waterCooldown - dt);
    if ((this.rightMouseDown || this.keys.has('KeyQ')) && s.waterCooldown <= 0 && s.waterActiveTimer <= 0 && st.waterLevel > 0) {
      this.triggerWaterCannon();
    }
    if (s.waterActiveTimer > 0) {
      s.waterActiveTimer = Math.max(0, s.waterActiveTimer - dt);
      s.waterSprayTick -= dt;
      // Pick best target: closest skiff within extended range, else aimPoint
      let jetTarget = this.aimPoint.clone();
      let closestSkiff = null;
      let closestDist = st.waterRange + 35;
      for (const sk of m.skiffs) {
        const d = sk.pos.distanceTo(s.pos);
        if (d < closestDist) { closestDist = d; closestSkiff = sk; }
      }
      if (closestSkiff) jetTarget.copy(closestSkiff.pos);

      if (s.waterSprayTick <= 0) {
        s.waterSprayTick = 0.055;
        const origins = [];
        if (s.model.waterMonitors && s.model.waterMonitors.length > 0) {
          for (const mon of s.model.waterMonitors) {
            const origin = new THREE.Vector3();
            mon.getWorldPosition(origin);
            origins.push(origin);
          }
        } else {
          origins.push(
            s.pos.clone().addScaledVector(right, 6.0).add(new THREE.Vector3(0, 5.4, 0)),
            s.pos.clone().addScaledVector(right, -6.0).add(new THREE.Vector3(0, 5.4, 0))
          );
        }
        for (const origin of origins) {
          const dir = jetTarget.clone().sub(origin);
          dir.y = 0;
          if (dir.lengthSq() > 0.1) {
            dir.normalize();
            this.fx.spawnWaterJet(origin, dir, 54);
          }
        }
        // Foaming impact splash on water / target
        const splashDist = Math.min(st.waterRange, Math.max(16, jetTarget.distanceTo(s.pos)));
        const splashDir = jetTarget.clone().sub(s.pos);
        splashDir.y = 0;
        if (splashDir.lengthSq() > 0.1) {
          splashDir.normalize();
          const splashPos = s.pos.clone().addScaledVector(splashDir, splashDist);
          splashPos.y = sampleWave(splashPos.x, splashPos.z, this.time, this.waveScale).height + 0.2;
          if (Math.random() < 0.65) this.fx.spawnWaterSplash(splashPos, false);
        }
      }

      // Strong physical knockback, boarding reduction & spray damage to skiffs in range
      const hadHighBoarding = m.boardingProgress > 18;
      let pushedAny = false;
      for (const sk of m.skiffs) {
        const toSkiff = sk.pos.clone().sub(s.pos);
        toSkiff.y = 0;
        const d = toSkiff.length();
        if (d < st.waterRange + 12) {
          toSkiff.normalize();
          sk.knockbackVel.addScaledVector(toSkiff, st.waterForce * 1.45 * dt * 8);
          sk.hp -= 14 * st.waterLevel * dt;
          pushedAny = true;
        }
      }
      if (pushedAny && m.boardingProgress > 0) {
        m.boardingProgress = Math.max(0, m.boardingProgress - 32 * dt);
        if (hadHighBoarding && m.boardingProgress <= 18) {
          this._emitCallout('BOARDING REPELLED!', 'green');
        }
      }
    }

    // Armed Security Team auto-fire
    s.securityCooldown = Math.max(0, s.securityCooldown - dt);
    if (st.securityLevel > 0 && s.securityCooldown <= 0 && m.skiffs.length > 0) {
      let nearest = null;
      let bestD = 95;
      for (const sk of m.skiffs) {
        const d = sk.pos.distanceTo(s.pos);
        if (d < bestD) { bestD = d; nearest = sk; }
      }
      if (nearest) {
        s.securityCooldown = 1 / st.securityFireRate;
        const origin = s.pos.clone().add(new THREE.Vector3(0, 7.5, 0));
        const dir = nearest.pos.clone().sub(origin).normalize();
        this.fx.spawnProjectile({
          origin,
          velocity: dir.multiplyScalar(108),
          owner: 'ally',
          type: 'bullet',
          damage: st.securityDamage
        });
        this.sound.playGunshot(false);
      }
    }

    if (st.lradLevel > 0 && s.model.lradRing) {
      s.lradTimer = (s.lradTimer + dt) % 2.4;
      const p = s.lradTimer / 2.4;
      s.model.lradRing.scale.setScalar(1 + p * 8);
      s.model.lradRing.material.opacity = Math.max(0, (1 - p) * 0.55);
    }

    s.flareCooldown = Math.max(0, s.flareCooldown - dt);
    s.flareActiveTimer = Math.max(0, s.flareActiveTimer - dt);

    this._updateWaveDirector(dt);

    let anyBoarding = false;
    for (let i = m.skiffs.length - 1; i >= 0; i--) {
      const sk = m.skiffs[i];
      if (sk.hp <= 0) {
        this.fx.spawnExplosion(sk.pos, 1.25);
        this._addShake(0.65);
        this.sound.playExplosion();
        this.missionEntities.remove(sk.model.root);
        m.skiffs.splice(i, 1);
        m.skiffsDefeated += 1;
        if (this.lockedTarget === sk) this.lockedTarget = null;
        this._emitCallout(`SKIFF SUNK! +${m.contract.skiffBonus.toLocaleString()}`, 'green');
        continue;
      }

      const toShip = s.pos.clone().sub(sk.pos);
      toShip.y = 0;
      const dist = toShip.length();
      const inLrad = st.lradLevel > 0 && dist < st.lradRange;
      const slowFactor = inLrad ? (1 - st.lradSlow) : 1.0;

      const type = sk.type || 'raider';
      let goal;
      if (type === 'rpg') {
        // Stand off at medium range and orbit the ship.
        const orbitR = 72;
        const tangent = new THREE.Vector3(-toShip.z, 0, toShip.x).normalize();
        if (dist > 92) {
          goal = s.pos.clone().addScaledVector(right, sk.side * 58);
        } else if (dist < 54) {
          goal = sk.pos.clone().addScaledVector(toShip, -28).addScaledVector(tangent, sk.orbitDir * 18);
        } else {
          goal = sk.pos.clone().addScaledVector(tangent, sk.orbitDir * 26);
          const radial = sk.pos.clone().sub(s.pos);
          radial.y = 0;
          if (radial.length() > 1) {
            radial.setLength(orbitR);
            goal.lerp(s.pos.clone().add(radial), 0.35);
          }
        }
      } else if (type === 'rusher') {
        goal = s.pos.clone().addScaledVector(right, sk.side * 8.2);
      } else if (type === 'heavy') {
        const weave = Math.sin(this.time * 1.3 + sk.weavePhase) * (dist > 36 ? 6 : 1.5);
        goal = s.pos.clone()
          .addScaledVector(right, sk.side * 12)
          .addScaledVector(fwd, weave * 0.3);
      } else {
        const weaveAmp = type === 'scout' ? 16 : 13;
        const weave = Math.sin(this.time * (type === 'scout' ? 3.1 : 2.4) + sk.weavePhase) * (dist > 28 ? weaveAmp : 3);
        goal = s.pos.clone()
          .addScaledVector(right, sk.side * 9.8)
          .addScaledVector(fwd, weave);
      }

      const toGoal = goal.sub(sk.pos);
      const desiredHeading = Math.atan2(toGoal.x, toGoal.z);
      let diff = desiredHeading - sk.heading;
      while (diff > Math.PI) diff -= Math.PI * 2;
      while (diff < -Math.PI) diff += Math.PI * 2;
      sk.heading += THREE.MathUtils.clamp(diff, -2.4 * dt, 2.4 * dt);

      const skFwd = new THREE.Vector3(Math.sin(sk.heading), 0, Math.cos(sk.heading));
      let moveSpeed = (dist < 14 ? Math.max(s.speed * 1.05, 14) : sk.speed) * slowFactor;
      if (sk.type === 'rusher' && dist > 16) moveSpeed *= 1.12;
      if (sk.type === 'rpg' && dist < 90 && dist > 55) moveSpeed *= 0.82;
      sk.pos.addScaledVector(skFwd, moveSpeed * dt);
      sk.pos.addScaledVector(sk.knockbackVel, dt);
      sk.knockbackVel.multiplyScalar(Math.pow(0.88, dt * 60));

      if (dist < 9.5 && dist > 0.1) {
        sk.pos.addScaledVector(toShip.normalize(), -(9.5 - dist));
      }

      this._applyBuoyancy(sk.model.root, sk.pos.x, sk.pos.z, sk.heading, 0.75, 0.80, -0.42, 3.6, 1.3);
      if (sk.model.wake) sk.model.wake.tex.offset.y -= dt * (moveSpeed * 0.14);
      seatWakeOnWater(sk.model, sampleWave(sk.pos.x, sk.pos.z, this.time, this.waveScale).height);

      sk.sprayTimer += dt;
      if (sk.sprayTimer > 0.12) {
        sk.sprayTimer = 0;
        this.fx.spawnBowSpray(sk.pos.clone().addScaledVector(skFwd, 2.2), skFwd, 0.55, 1.75);
      }

      sk.fireCooldown -= dt;
      const fireRange = sk.type === 'rpg' ? 120 : 110;
      if (dist < fireRange && sk.fireCooldown <= 0) {
        const cadence = m.contract.enemyFireInterval || 1.4;
        const heavyMult = sk.type === 'heavy' ? 0.72 : sk.type === 'rpg' ? 1.25 : 1;
        sk.fireCooldown = (inLrad ? cadence + 0.7 : cadence) * heavyMult + Math.random() * 0.45;
        const aimDir = s.pos.clone().add(new THREE.Vector3(0, 4.5, 0)).sub(sk.pos).normalize();
        const err = inLrad ? 0.16 : 0.08;
        aimDir.x += (Math.random() - 0.5) * err;
        aimDir.z += (Math.random() - 0.5) * err;
        this.fx.spawnProjectile({
          origin: sk.pos.clone().add(new THREE.Vector3(0, 1.7, 0)),
          velocity: aimDir.normalize().multiplyScalar(84),
          owner: 'enemy',
          type: 'bullet',
          damage: (m.contract.enemyBulletDamage || 6) * (sk.type === 'heavy' ? 1.35 : 1)
        });
      }

      if (sk.hasRpg) {
        if (sk.rpgWindup > 0) {
          sk.rpgWindup -= dt;
          if (sk.rpgWindup <= 0) {
            const aimDir = s.pos.clone().add(new THREE.Vector3(0, 5.5, 0)).sub(sk.pos).normalize();
            this.fx.spawnProjectile({
              origin: sk.pos.clone().add(new THREE.Vector3(0, 2.0, 0)),
              velocity: aimDir.multiplyScalar(52),
              owner: 'enemy',
              type: 'rpg',
              damage: m.contract.enemyRpgDamage || 24
            });
            this.sound.playRpgLaunch();
            sk.rpgCooldown = (sk.type === 'heavy' ? 8.5 : 6.4) + Math.random() * 2.2;
          }
        } else {
          sk.rpgCooldown -= dt;
          if (dist > 32 && dist < 125 && sk.rpgCooldown <= 0) {
            sk.rpgWindup = 1.35;
            this._emitCallout('RPG INCOMING — DEPLOY FLARES!', 'warn');
            this.sound.playWaveAlert();
          }
        }
      }

      if (dist < 16.5) {
        anyBoarding = true;
        const wireSlow = Math.max(0.2, 1 - st.wireBoardSlow);
        const secSlow = Math.max(0.35, 1 - st.securityLevel * 0.18);
        const rushMult = sk.type === 'rusher' ? 1.75 : sk.type === 'heavy' ? 1.2 : 1;
        m.boardingProgress = Math.min(100, m.boardingProgress + (m.contract.boardingRate || 7.2) * rushMult * wireSlow * secSlow * dt);
        if (st.wireDps > 0) {
          sk.hp -= st.wireDps * dt;
          if (Math.random() < 0.25) {
            this.fx.spawnWireSparks(sk.pos.clone().add(new THREE.Vector3(0, 2.6, 0)));
          }
        }
      }
    }

    if (anyBoarding) this.sound.playBoardingAlarm();
    else m.boardingProgress = Math.max(0, m.boardingProgress - 6.5 * dt);

    this.fx.update(dt, sampleWave, this.time, this.waveScale, (pr) => {
      if (pr.owner === 'player' || pr.owner === 'ally') {
        for (const sk of m.skiffs) {
          const skCenter = new THREE.Vector3(sk.pos.x, sk.model.root.position.y + 1.35, sk.pos.z);
          const closest = this._closestPointOnSegment(pr.prevPos, pr.mesh.position, skCenter);
          const horizDist = Math.hypot(closest.x - skCenter.x, closest.z - skCenter.z);
          const vertDist = Math.abs(closest.y - skCenter.y);
          if (horizDist < 6.4 && vertDist < 4.6) {
            sk.hp -= pr.damage;
            if (pr.owner === 'player') {
              m.statsCounters.hits += 1;
              if (this.callbacks.onHitFeedback) {
                const proj = this.projectToScreen(skCenter.clone().add(new THREE.Vector3(0, 1.8, 0)));
                this.callbacks.onHitFeedback({
                  x: proj.x,
                  y: proj.y,
                  damage: Math.round(pr.damage),
                  isKill: sk.hp <= 0
                });
              }
            }
            this.sound.playHullHit();
            return true;
          }
        }
      } else {
        const dx = pr.mesh.position.x - s.pos.x;
        const dz = pr.mesh.position.z - s.pos.z;
        if (Math.hypot(dx, dz) < 12.5 && pr.mesh.position.y < 15) {
          const mitigated = pr.damage * (1 - st.damageReduction);
          s.hp = Math.max(0, s.hp - mitigated);
          if (pr.type === 'rpg') this._addShake(0.8);
          this.sound.playHullHit();
          return true;
        }
      }
      return false;
    }, () => {
      m.statsCounters.rpgsDeflected += 1;
      this._emitCallout('FLARES DEPLOYED — RPG DEFLECTED!', 'amber');
    });

    // Update projected 2D skiff health bars
    if (this.callbacks.onOverlayUpdate) {
      const bars = [];
      for (const sk of m.skiffs) {
        const top = new THREE.Vector3(sk.pos.x, sk.model.root.position.y + 3.4, sk.pos.z);
        const proj = this.projectToScreen(top);
        if (proj.visible) {
          bars.push({
            x: proj.x,
            y: proj.y,
            hp: Math.max(0, sk.hp),
            maxHp: sk.maxHp,
            locked: this.lockedTarget === sk
          });
        }
      }
      this.callbacks.onOverlayUpdate(bars);
    }

    this.sound.updateEngine(s.speed / st.maxSpeed, false, true);

    const distRemaining = Math.max(0, m.contract.distance - s.pos.z);
    if (distRemaining <= 0) {
      const cargoBonus = Math.round((s.hp / s.maxHp) * m.contract.basePayout * 0.35);
      const repelBonus = m.skiffsDefeated * m.contract.skiffBonus;
      const totalPayout = m.contract.basePayout + cargoBonus + repelBonus;
      this._finishMission({
        victory: true,
        contractName: m.contract.name,
        basePayout: m.contract.basePayout,
        bonusA: { label: 'Cargo Integrity Bonus', amount: cargoBonus },
        bonusB: { label: `Skiffs Repelled (${m.skiffsDefeated})`, amount: repelBonus },
        totalPayout,
        remainingHp: s.hp,
        skiffsDefeated: m.skiffsDefeated
      });
    } else if (s.hp <= 0) {
      this._finishMission({
        victory: false,
        contractName: m.contract.name,
        reason: 'Vessel hull breached by pirate fire'
      });
    } else if (m.boardingProgress >= 100) {
      this._finishMission({
        victory: false,
        contractName: m.contract.name,
        reason: 'Pirates boarded and seized the bridge'
      });
    }
  }

  _updatePirate(dt) {
    const m = this.mission;
    const p = m.player;
    const t = m.target;
    const st = m.stats;

    const tFwd = new THREE.Vector3(Math.sin(t.heading), 0, Math.cos(t.heading));
    const speedFactor = t.hp < t.maxHp * 0.35 ? 0.72 : 1.0;
    t.pos.addScaledVector(tFwd, t.speed * speedFactor * dt);
    this._applyBuoyancy(t.model.root, t.pos.x, t.pos.z, t.heading, 0.55, 0.65, -0.78, 18.0, 6.0);
    if (t.model.radarPivot) t.model.radarPivot.rotation.y += dt * 2.4;
    if (t.model.wake) t.model.wake.tex.offset.y -= dt * (t.speed * 0.085);
    seatWakeOnWater(t.model, sampleWave(t.pos.x, t.pos.z, this.time, this.waveScale).height);
    for (const sl of t.model.searchlights) {
      sl.pivot.rotation.y = Math.sin(this.time * 0.8 + sl.side) * 0.5;
    }

    t.sprayTimer += dt;
    if (t.sprayTimer > 0.12) {
      t.sprayTimer = 0;
      this.fx.spawnBowSpray(t.pos.clone().addScaledVector(tFwd, 22), tFwd, 1.1, 4.2);
    }
    t.smokeTimer += dt;
    if (t.smokeTimer > 0.25) {
      t.smokeTimer = 0;
      this.fx.spawnSmokePuff(t.model.funnelOffset.clone().add(t.pos), 0.9, false);
      if (t.hp < t.maxHp * 0.6) {
        this.fx.spawnSmokePuff(t.pos.clone().add(new THREE.Vector3(0, 6, 0)), 1.25, t.hp < t.maxHp * 0.35);
      }
    }

    const fwdInput = (this.keys.has('KeyW') || this.keys.has('ArrowUp') ? 1 : 0) -
                     (this.keys.has('KeyS') || this.keys.has('ArrowDown') ? 1 : 0);
    const turnInput = (this.keys.has('KeyA') || this.keys.has('ArrowLeft') ? 1 : 0) -
                      (this.keys.has('KeyD') || this.keys.has('ArrowRight') ? 1 : 0);

    const distToTarget = p.pos.distanceTo(t.pos);
    const inTargetLrad = t.stats.lradLevel > 0 && distToTarget < t.stats.lradRange;
    const lradMult = inTargetLrad ? (1 - t.stats.lradSlow) : 1.0;

    const targetSpeed = (fwdInput > 0 ? st.maxSpeed : fwdInput < 0 ? st.maxSpeed * 0.2 : st.maxSpeed * 0.62) * lradMult;
    p.speed = THREE.MathUtils.lerp(p.speed, targetSpeed, dt * 3.0);
    p.heading += turnInput * st.turnRate * dt;

    const pFwd = new THREE.Vector3(Math.sin(p.heading), 0, Math.cos(p.heading));
    p.pos.addScaledVector(pFwd, p.speed * dt);
    p.pos.addScaledVector(p.knockbackVel, dt);
    p.knockbackVel.multiplyScalar(Math.pow(0.86, dt * 60));

    const toTarget = t.pos.clone().sub(p.pos);
    toTarget.y = 0;
    const dNow = toTarget.length();
    if (dNow < 10.5 && dNow > 0.1) {
      p.pos.addScaledVector(toTarget.normalize(), -(10.5 - dNow));
    }

    this._applyBuoyancy(p.model.root, p.pos.x, p.pos.z, p.heading, 0.75, 0.80, -0.42, 3.6, 1.3);
    if (p.model.wake) p.model.wake.tex.offset.y -= dt * (p.speed * 0.16);
    seatWakeOnWater(p.model, sampleWave(p.pos.x, p.pos.z, this.time, this.waveScale).height);

    p.sprayTimer += dt;
    if (p.sprayTimer > 0.08 && p.speed > 12) {
      p.sprayTimer = 0;
      this.fx.spawnBowSpray(p.pos.clone().addScaledVector(pFwd, 2.2), pFwd, 0.68, 1.75);
    }

    // Dynamic low, fast over-the-shoulder chase cam with speed FOV boost!
    const desiredFov = 52 + Math.min(12, (p.speed / st.maxSpeed) * 10);
    this.camera.fov = THREE.MathUtils.lerp(this.camera.fov, desiredFov, dt * 3.5);
    this.camera.updateProjectionMatrix();

    const zScale = this.cameraZoom;
    const camOffset = new THREE.Vector3(-Math.sin(p.heading) * 16.8 * zScale, 16.4 * zScale, -Math.cos(p.heading) * 16.8 * zScale);
    this.camera.position.lerp(p.pos.clone().add(camOffset), 1 - Math.exp(-6.0 * dt));
    this._applyCameraShake(dt);
    const lookBlend = p.pos.clone().lerp(t.pos, 0.18);
    lookBlend.y = 0.85;
    this.camera.lookAt(lookBlend);

    this._updateAimPoint();

    const aimAngle = Math.atan2(this.aimPoint.x - p.pos.x, this.aimPoint.z - p.pos.z);
    p.model.gunPivot.rotation.y = aimAngle - p.heading;

    p.fireCooldown = Math.max(0, p.fireCooldown - dt);
    p.rpgCooldown = Math.max(0, p.rpgCooldown - dt);
    this.primaryBurstTimer = Math.max(0, this.primaryBurstTimer - dt);
    if ((this.mouseDown || this.keys.has('Space') || this.primaryBurstTimer > 0) && p.fireCooldown <= 0) {
      p.fireCooldown = 1 / st.fireRate;
      const origin = p.pos.clone().add(new THREE.Vector3(0, 2.0, 0));
      const projSpeed = 145;
      const targetPt = this.lockedTarget === t
        ? t.pos.clone().add(new THREE.Vector3(0, 3.6, 0))
        : this.aimPoint.clone().setY(Math.max(2.2, this.aimPoint.y));
      const toT = targetPt.sub(origin);
      const flightT = Math.max(0.01, toT.length() / projSpeed);
      toT.y += 0.5 * 2.8 * flightT * flightT;
      const dir = toT.normalize();
      dir.x += (Math.random() - 0.5) * 0.018;
      dir.z += (Math.random() - 0.5) * 0.018;
      dir.normalize();
      this.fx.spawnMuzzleFlash(origin);
      this.fx.spawnProjectile({
        origin,
        velocity: dir.multiplyScalar(projSpeed),
        owner: 'player',
        type: 'bullet',
        damage: st.bulletDamage
      });
      m.statsCounters.shotsFired += 1;
      this._addShake(0.06);
      this.sound.playGunshot(false);
    }

    let wingmenBoarding = 0;
    for (let i = m.wingmen.length - 1; i >= 0; i--) {
      const wm = m.wingmen[i];
      if (wm.hp <= 0) {
        this.fx.spawnExplosion(wm.pos, 0.9);
        this.missionEntities.remove(wm.model.root);
        m.wingmen.splice(i, 1);
        continue;
      }
      const goal = t.pos.clone().add(new THREE.Vector3(wm.side * 15, 0, Math.sin(this.time + i * 2) * 14));
      const toG = goal.sub(wm.pos);
      wm.heading = Math.atan2(toG.x, toG.z);
      const wf = new THREE.Vector3(Math.sin(wm.heading), 0, Math.cos(wm.heading));
      const wSpeed = Math.min(25, Math.max(t.speed * 1.1, toG.length() * 1.2));
      wm.pos.addScaledVector(wf, wSpeed * dt);
      this._applyBuoyancy(wm.model.root, wm.pos.x, wm.pos.z, wm.heading, 0.7, 0.8, -0.42);
      if (wm.model.wake) wm.model.wake.tex.offset.y -= dt * (wSpeed * 0.14);
      seatWakeOnWater(wm.model, sampleWave(wm.pos.x, wm.pos.z, this.time, this.waveScale).height);

      const d = wm.pos.distanceTo(t.pos);
      if (d < 22) wingmenBoarding += 0.35;
      wm.fireCooldown -= dt;
      if (d < 90 && wm.fireCooldown <= 0) {
        wm.fireCooldown = 1.1 + Math.random() * 0.5;
        const dir = t.pos.clone().add(new THREE.Vector3(0, 4, 0)).sub(wm.pos).normalize();
        this.fx.spawnProjectile({
          origin: wm.pos.clone().add(new THREE.Vector3(0, 1.7, 0)),
          velocity: dir.multiplyScalar(94),
          owner: 'ally',
          type: 'bullet',
          damage: 8
        });
      }
    }

    const escortCount = m.contract.escortCount || 0;
    if (escortCount > 0 && !m.escortCalled) {
      m.escortTimer += dt;
      if (m.escortTimer > 14 || dNow < 48 || m.captureProgress > 8) {
        m.escortCalled = true;
        for (let i = 0; i < escortCount; i++) {
          const side = i % 2 === 0 ? -1 : 1;
          const model = createPirateSkiff({ outboards: 2 }, 'escort');
          this.missionEntities.add(model.root);
          const hp = m.contract.escortHp || 120;
          m.escorts.push({
            model,
            pos: t.pos.clone().add(new THREE.Vector3(side * (28 + i * 8), 0, -36 - i * 10)),
            heading: 0,
            hp,
            maxHp: hp,
            fireCooldown: 0.6 + i * 0.3,
            sprayTimer: 0
          });
        }
        this._emitCallout('ESCORT PATROL GUNBOATS INBOUND!', 'warn');
        this.sound.playWaveAlert();
      }
    }

    for (let i = m.escorts.length - 1; i >= 0; i--) {
      const es = m.escorts[i];
      if (es.hp <= 0) {
        this.fx.spawnExplosion(es.pos, 1.0);
        this.missionEntities.remove(es.model.root);
        m.escorts.splice(i, 1);
        this._emitCallout('ESCORT GUNBOAT SUNK!', 'green');
        continue;
      }
      const toPlayer = p.pos.clone().sub(es.pos);
      toPlayer.y = 0;
      const ed = toPlayer.length();
      const desired = Math.atan2(toPlayer.x, toPlayer.z);
      let diff = desired - es.heading;
      while (diff > Math.PI) diff -= Math.PI * 2;
      while (diff < -Math.PI) diff += Math.PI * 2;
      es.heading += THREE.MathUtils.clamp(diff, -2.2 * dt, 2.2 * dt);
      const ef = new THREE.Vector3(Math.sin(es.heading), 0, Math.cos(es.heading));
      const chase = ed > 16 ? 26 : 12;
      es.pos.addScaledVector(ef, chase * dt);
      this._applyBuoyancy(es.model.root, es.pos.x, es.pos.z, es.heading, 0.7, 0.8, -0.42);
      seatWakeOnWater(es.model, sampleWave(es.pos.x, es.pos.z, this.time, this.waveScale).height);
      es.fireCooldown -= dt;
      if (ed < 95 && es.fireCooldown <= 0) {
        es.fireCooldown = 0.85 + Math.random() * 0.4;
        const dir = p.pos.clone().add(new THREE.Vector3(0, 1.2, 0)).sub(es.pos).normalize();
        dir.x += (Math.random() - 0.5) * 0.06;
        dir.z += (Math.random() - 0.5) * 0.06;
        this.fx.spawnProjectile({
          origin: es.pos.clone().add(new THREE.Vector3(0, 1.7, 0)),
          velocity: dir.normalize().multiplyScalar(100),
          owner: 'enemy',
          type: 'bullet',
          damage: m.contract.escortDamage || 10
        });
      }
    }

    t.suppressedTimer = Math.max(0, t.suppressedTimer - dt);
    t.turretCooldown -= dt;
    if (t.turretCooldown <= 0 && t.suppressedTimer <= 0) {
      let targetObj = p;
      let bestD = p.pos.distanceTo(t.pos);
      for (const wm of m.wingmen) {
        const wd = wm.pos.distanceTo(t.pos);
        if (wd < bestD * 0.95) { bestD = wd; targetObj = wm; }
      }
      if (bestD < 130) {
        const tier = m.contract.threatLevel || 1;
        t.turretCooldown = Math.max(0.32, (tier >= 3 ? 1.15 : 1.55) - t.stats.turretCount * 0.18);
        const tur = t.model.turrets[Math.floor(Math.random() * t.model.turrets.length)];
        const origin = new THREE.Vector3();
        tur.mount.getWorldPosition(origin);
        const dir = targetObj.pos.clone().add(new THREE.Vector3(0, 1.2, 0)).sub(origin).normalize();
        dir.x += (Math.random() - 0.5) * 0.08;
        dir.z += (Math.random() - 0.5) * 0.08;
        this.fx.spawnProjectile({
          origin,
          velocity: dir.normalize().multiplyScalar(96),
          owner: 'enemy',
          type: 'bullet',
          damage: (m.contract.threatLevel >= 4 ? 13 : m.contract.threatLevel >= 3 ? 11 : 7) + t.stats.securityLevel * 2
        });
      }
    }

    t.waterCooldown -= dt;
    if (t.stats.waterLevel > 0 && dNow < t.stats.waterRange && t.waterCooldown <= 0 && t.suppressedTimer <= 0) {
      t.waterCooldown = 0.22;
      const pushDir = p.pos.clone().sub(t.pos);
      pushDir.y = 0;
      pushDir.normalize();
      this.fx.spawnWaterJet(t.pos.clone().add(new THREE.Vector3(0, 5.5, 0)), pushDir, 38);
      const waterMult = (m.contract.threatLevel || 1) >= 3 ? 0.85 : 0.45;
      p.knockbackVel.addScaledVector(pushDir, t.stats.waterForce * waterMult * (1 - st.knockbackResist));
    }

    const boardingNow = dNow < 22;
    if (boardingNow) {
      const hullDmgBonus = 1 + (1 - t.hp / t.maxHp) * 0.8;
      const wirePenalty = Math.max(0.35, 1 - t.stats.wireBoardSlow * (1 - st.wireDmgResist));
      const rate = (100 / m.contract.captureTimeBase) * st.captureSpeedMult * hullDmgBonus * wirePenalty * (1 + wingmenBoarding);
      m.captureProgress = Math.min(100, m.captureProgress + rate * dt);

      if (t.stats.wireDps > 0) {
        p.hp = Math.max(0, p.hp - t.stats.wireDps * 0.45 * (1 - st.wireDmgResist) * dt);
        if (Math.random() < 0.22) this.fx.spawnWireSparks(p.pos.clone().add(new THREE.Vector3(0, 1.8, 0)));
      }
    } else if (wingmenBoarding > 0) {
      m.captureProgress = Math.min(100, m.captureProgress + wingmenBoarding * 2.5 * dt);
    } else {
      m.captureProgress = Math.max(0, m.captureProgress - 3.5 * dt);
    }

    this.fx.update(dt, sampleWave, this.time, this.waveScale, (pr) => {
      if (pr.owner === 'player' || pr.owner === 'ally') {
        for (const es of m.escorts) {
          if (pr.mesh.position.distanceTo(es.pos) < 5.4) {
            es.hp -= pr.damage;
            return true;
          }
        }
        const tCenter = new THREE.Vector3(t.pos.x, t.model.root.position.y + 4.0, t.pos.z);
        const closest = this._closestPointOnSegment(pr.prevPos, pr.mesh.position, tCenter);
        if (Math.hypot(closest.x - t.pos.x, closest.z - t.pos.z) < 15.5 && closest.y < 16) {
          t.hp = Math.max(10, t.hp - pr.damage);
          if (pr.owner === 'player') {
            m.statsCounters.hits += 1;
            if (this.callbacks.onHitFeedback) {
              const proj = this.projectToScreen(closest.clone().add(new THREE.Vector3(0, 2.5, 0)));
              this.callbacks.onHitFeedback({
                x: proj.x,
                y: proj.y,
                damage: Math.round(pr.damage),
                isKill: false,
                isRpg: pr.type === 'rpg'
              });
            }
          }
          if (pr.type === 'rpg') {
            t.suppressedTimer = 4.0;
            this._addShake(0.7);
            this.sound.playExplosion();
            this._emitCallout('RPG DIRECT HIT! TURRETS SUPPRESSED', 'amber');
          } else {
            this.sound.playHullHit();
          }
          return true;
        }
      } else {
        if (pr.mesh.position.distanceTo(p.pos) < 3.6) {
          p.hp = Math.max(0, p.hp - pr.damage);
          this._addShake(0.35);
          this.sound.playHullHit();
          return true;
        }
        for (const wm of m.wingmen) {
          if (pr.mesh.position.distanceTo(wm.pos) < 3.6) {
            wm.hp -= pr.damage;
            return true;
          }
        }
      }
      return false;
    });

    if (this.callbacks.onOverlayUpdate) {
      const top = new THREE.Vector3(t.pos.x, t.model.root.position.y + 11.5, t.pos.z);
      const proj = this.projectToScreen(top);
      this.callbacks.onOverlayUpdate(proj.visible ? [{
        x: proj.x, y: proj.y, hp: Math.max(0, t.hp), maxHp: t.maxHp, locked: this.lockedTarget === t, large: true
      }] : []);
    }
    this.sound.updateEngine(p.speed / st.maxSpeed, true, true);

    const targetDistToPort = Math.max(0, m.contract.escapeDistance - t.pos.z);
    if (m.captureProgress >= 100) {
      const intactBonus = Math.round((t.hp / t.maxHp) * m.contract.ransomPayout * 0.25);
      const totalPayout = m.contract.ransomPayout + intactBonus;
      this._finishMission({
        victory: true,
        contractName: m.contract.name,
        basePayout: m.contract.ransomPayout,
        bonusA: { label: 'Vessel Condition Ransom Bonus', amount: intactBonus },
        bonusB: { label: 'Wingmen Survived', amount: m.wingmen.length * 1500 },
        totalPayout: totalPayout + m.wingmen.length * 1500,
        remainingHp: p.hp
      });
    } else if (p.hp <= 0) {
      this._finishMission({
        victory: false,
        contractName: m.contract.name,
        reason: 'Your skiff was sunk by merchant defenses'
      });
    } else if (targetDistToPort <= 0) {
      this._finishMission({
        victory: false,
        contractName: m.contract.name,
        reason: 'Target vessel escaped into the protected harbor'
      });
    }
  }

  _finishMission(outcome) {
    if (!this.mission || this.mission.ended) return;
    this.mission.ended = true;
    this.sound.updateEngine(0, false, false);
    this.sound.playFanfare(outcome.victory);
    if (this.callbacks.onMissionEnd) {
      this.callbacks.onMissionEnd(outcome);
    }
  }

  _drawRadar() {
    if (!this.radarCtx || !this.mission) return;
    const ctx = this.radarCtx;
    const w = this.radarCanvas.width;
    const h = this.radarCanvas.height;
    const cx = w / 2;
    const cy = h / 2;
    const r = w * 0.45;
    const range = 180;

    ctx.clearRect(0, 0, w, h);
    ctx.fillStyle = 'rgba(7, 22, 32, 0.86)';
    ctx.beginPath();
    ctx.arc(cx, cy, r, 0, Math.PI * 2);
    ctx.fill();

    ctx.strokeStyle = 'rgba(72, 214, 172, 0.25)';
    ctx.lineWidth = 1;
    for (const frac of [0.33, 0.66, 1.0]) {
      ctx.beginPath();
      ctx.arc(cx, cy, r * frac, 0, Math.PI * 2);
      ctx.stroke();
    }
    ctx.beginPath();
    ctx.moveTo(cx - r, cy); ctx.lineTo(cx + r, cy);
    ctx.moveTo(cx, cy - r); ctx.lineTo(cx, cy + r);
    ctx.stroke();

    const sweep = (this.time * 2.2) % (Math.PI * 2);
    ctx.strokeStyle = 'rgba(72, 245, 192, 0.65)';
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(sweep) * r, cy + Math.sin(sweep) * r);
    ctx.stroke();

    const origin = this.mission.role === 'captain' ? this.mission.ship.pos : this.mission.player.pos;
    const plot = (pos, color, size = 3.5) => {
      const dx = (pos.x - origin.x) / range * r;
      const dz = -(pos.z - origin.z) / range * r;
      const dist = Math.hypot(dx, dz);
      const scale = dist > r - 4 ? (r - 4) / dist : 1;
      ctx.fillStyle = color;
      ctx.beginPath();
      ctx.arc(cx + dx * scale, cy + dz * scale, size, 0, Math.PI * 2);
      ctx.fill();
    };

    plot(this.mission.port.root.position, '#38bdf8', 4.5);

    if (this.mission.role === 'captain') {
      for (const sk of this.mission.skiffs) plot(sk.pos, '#ff4d4d', 3.5);
    } else {
      plot(this.mission.target.pos, '#f59e0b', 5.0);
      for (const wm of this.mission.wingmen) plot(wm.pos, '#4ade80', 3.0);
      for (const es of this.mission.escorts || []) plot(es.pos, '#f97316', 3.5);
    }

    ctx.fillStyle = '#4ade80';
    ctx.beginPath();
    ctx.arc(cx, cy, 4, 0, Math.PI * 2);
    ctx.fill();
  }

  _emitHud() {
    if (!this.mission || !this.callbacks.onHudUpdate) return;
    const m = this.mission;
    if (m.role === 'captain') {
      const s = m.ship;
      this.callbacks.onHudUpdate({
        role: 'captain',
        hp: Math.round(s.hp),
        maxHp: s.maxHp,
        speedKts: Math.round(s.speed * 1.45),
        distanceRemaining: Math.max(0, Math.round(m.contract.distance - s.pos.z)),
        totalDistance: m.contract.distance,
        meterLabel: 'BOARDING THREAT',
        meterValue: Math.round(m.boardingProgress),
        meterDanger: m.boardingProgress > 40,
        activeThreats: m.skiffs.length,
        skiffsDefeated: m.skiffsDefeated,
        waveIndex: m.waveIndex,
        totalWaves: (m.contract.waveSchedule || []).length,
        flareCharges: s.flareCharges,
        flareCooldown: s.flareCooldown,
        flareCooldownMax: s.flareCooldownMax || m.stats.flareCooldown,
        flareActiveTimer: s.flareActiveTimer || 0,
        waterLevel: m.stats.waterLevel,
        waterCooldown: s.waterCooldown,
        waterCooldownMax: s.waterCooldownMax || m.stats.waterCooldownMax,
        waterActiveTimer: s.waterActiveTimer || 0,
        firingPrimary: this.mouseDown || this.keys.has('Space') || this.primaryBurstTimer > 0
      });
    } else {
      const p = m.player;
      const t = m.target;
      this.callbacks.onHudUpdate({
        role: 'pirate',
        hp: Math.round(p.hp),
        maxHp: p.maxHp,
        targetHp: Math.round(t.hp),
        targetMaxHp: t.maxHp,
        speedKts: Math.round(p.speed * 1.15),
        distanceRemaining: Math.max(0, Math.round(m.contract.escapeDistance - t.pos.z)),
        totalDistance: m.contract.escapeDistance,
        meterLabel: 'CAPTURE PROGRESS',
        meterValue: Math.round(m.captureProgress),
        meterDanger: false,
        distToTarget: Math.round(p.pos.distanceTo(t.pos)),
        rpgLevel: m.stats.rpgLevel,
        rpgCooldown: p.rpgCooldown,
        rpgCooldownMax: m.stats.rpgCooldown,
        firingPrimary: this.mouseDown || this.keys.has('Space') || this.primaryBurstTimer > 0,
        wingmenAlive: m.wingmen.length
      });
    }
  }

  _animate() {
    requestAnimationFrame(() => this._animate());
    const now = performance.now();
    const dt = Math.min(0.05, (now - this.lastFrame) / 1000);
    this.lastFrame = now;

    if (this.paused) {
      if (!this.holdRender) {
        this.sky.update(this.time, this.camera.position);
        this.composer.render();
      }
      return;
    }

    if (!this.paused) {
      this.time += dt;

      if (this.mode === 'menu' && this.showcase) {
        const main = this.showcase.main;
        this._applyBuoyancy(main.root, 0, 0, 0.25, 0.28, 0.4, this.showcase.isSkiff ? -0.42 : -0.78);
        if (main.radarPivot) main.radarPivot.rotation.y += dt * 1.8;
        if (main.wake) main.wake.tex.offset.y -= dt * 1.2;
        seatWakeOnWater(main, sampleWave(0, 0, this.time, this.waveScale).height);

        for (const fl of this.showcase.flankers) {
          const zBob = Math.sin(this.time * 0.9 + fl.offset.x) * 3;
          this._applyBuoyancy(fl.model.root, fl.offset.x, fl.offset.z + zBob, fl.heading, 0.65, 0.75, -0.42);
          if (fl.model.wake) fl.model.wake.tex.offset.y -= dt * 2.2;
          seatWakeOnWater(fl.model, sampleWave(fl.offset.x, fl.offset.z + zBob, this.time, this.waveScale).height);
        }

        const angle = 0.65 + this.time * 0.12;
        const radius = this.showcase.isSkiff ? 26 : 52;
        this.camera.position.set(
          Math.sin(angle) * radius,
          this.showcase.isSkiff ? 10.5 : 16.5,
          Math.cos(angle) * radius
        );
        this.camera.lookAt(0, this.showcase.isSkiff ? 2.5 : 6.5, 2);
        this.ocean.update(this.time, 0, 0);
        this.sky.update(this.time, this.camera.position);
      } else if (this.mode === 'captain' && this.mission && !this.mission.ended) {
        this._updateCaptain(dt);
        this.ocean.update(this.time, this.mission.ship.pos.x, this.mission.ship.pos.z);
        this.sky.update(this.time, this.mission.ship.pos);
        this._drawRadar();
      } else if (this.mode === 'pirate' && this.mission && !this.mission.ended) {
        this._updatePirate(dt);
        this.ocean.update(this.time, this.mission.player.pos.x, this.mission.player.pos.z);
        this.sky.update(this.time, this.mission.player.pos);
        this._drawRadar();
      }

      this.hudAccumulator += dt;
      if (this.hudAccumulator >= 0.08) {
        this.hudAccumulator = 0;
        this._emitHud();
      }
    }

    this.composer.render();
  }
}
