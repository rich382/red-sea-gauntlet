// Crisp 3D Combat & Ocean FX manager (bloom-ready high-luminance tracers, flares, fireballs,
// fine bow-spray mist, water splash columns, arcing water-cannon jets, barbed-wire sparks).

import * as THREE from 'three';
import { getMistSpriteTexture } from './textures.js';

export class FxManager {
  constructor(scene) {
    this.scene = scene;
    this.particles = [];
    this.projectiles = [];
    this.flares = [];

    this.sphereGeo = new THREE.SphereGeometry(1, 6, 6);
    this.boxGeo = new THREE.BoxGeometry(1, 1, 1);
    this.tracerGeo = new THREE.BoxGeometry(0.14, 0.14, 3.2);
    this.rocketGeo = new THREE.CylinderGeometry(0.13, 0.17, 1.6, 6);
    this.rocketGeo.rotateX(Math.PI / 2);

    // High-HDR colors (>1.0) trigger subtle UnrealBloom glow cleanly!
    this.mats = {
      mist: new THREE.MeshBasicMaterial({ color: 0xe6f4ff, transparent: true, opacity: 0.55 }),
      waterJet: new THREE.MeshBasicMaterial({ color: 0xa6e8ff, transparent: true, opacity: 0.72 }),
      smoke: new THREE.MeshBasicMaterial({ color: 0x262a2e, transparent: true, opacity: 0.48 }),
      fire: new THREE.MeshBasicMaterial({ color: new THREE.Color(2.6, 1.15, 0.22), transparent: true, opacity: 0.95 }),
      spark: new THREE.MeshBasicMaterial({ color: new THREE.Color(2.8, 2.3, 0.8), transparent: true, opacity: 0.95 }),
      flare: new THREE.MeshBasicMaterial({ color: new THREE.Color(3.2, 2.9, 2.1), transparent: true, opacity: 0.98 }),
      tracerFriendly: new THREE.MeshBasicMaterial({ color: new THREE.Color(2.8, 2.1, 0.6) }),
      tracerEnemy: new THREE.MeshBasicMaterial({ color: new THREE.Color(2.8, 0.65, 0.3) }),
      rocket: new THREE.MeshStandardMaterial({ color: 0x3b443b, emissive: new THREE.Color(2.4, 0.8, 0.15), emissiveIntensity: 1.0 })
    };
  }

  clear() {
    for (const p of this.particles) this.scene.remove(p.mesh);
    for (const pr of this.projectiles) this.scene.remove(pr.mesh);
    for (const fl of this.flares) this.scene.remove(fl.mesh);
    this.particles = [];
    this.projectiles = [];
    this.flares = [];
  }

  _spawnParticle(mesh, pos, vel, life, scaleStart, scaleEnd, gravity = 0, drag = 0.98, maxOpacity = 0.75) {
    if (this.particles.length > 360) {
      const oldest = this.particles.shift();
      this.scene.remove(oldest.mesh);
    }
    mesh.position.copy(pos);
    mesh.scale.setScalar(scaleStart);
    this.scene.add(mesh);
    this.particles.push({
      mesh,
      vel,
      life,
      maxLife: life,
      scaleStart,
      scaleEnd,
      gravity,
      drag,
      maxOpacity
    });
  }

  spawnBowSpray(pos, forward, scale = 1.0, lateralOffset = 1.6) {
    const right = new THREE.Vector3(-forward.z, 0, forward.x);
    const mistTex = getMistSpriteTexture();
    for (const side of [-1, 1]) {
      const spawnPos = pos.clone()
        .addScaledVector(right, side * lateralOffset)
        .add(new THREE.Vector3(0, 0.15, 0));
      const vel = right.clone().multiplyScalar(side * (3.2 + Math.random() * 2.2) * scale)
        .addScaledVector(forward, -1.5);
      vel.y = (2.4 + Math.random() * 1.8) * scale;
      const mat = new THREE.SpriteMaterial({
        map: mistTex,
        transparent: true,
        opacity: 0.52,
        depthWrite: false
      });
      const sp = new THREE.Sprite(mat);
      this._spawnParticle(sp, spawnPos, vel, 0.48, 0.75 * scale, 2.2 * scale, -8.5, 0.95, 0.48);
    }
  }

  spawnSmokePuff(pos, scale = 1.0, fiery = false) {
    const mat = fiery ? this.mats.fire.clone() : this.mats.smoke.clone();
    const m = new THREE.Mesh(this.sphereGeo, mat);
    const vel = new THREE.Vector3((Math.random() - 0.5) * 1.6, 3.0 + Math.random() * 2.0, (Math.random() - 0.5) * 1.6);
    this._spawnParticle(m, pos, vel, fiery ? 0.52 : 1.5, 0.42 * scale, 2.2 * scale, 0.35, 0.98, fiery ? 0.9 : 0.42);
  }

  spawnWaterSplash(pos, big = false) {
    const count = big ? 12 : 6;
    for (let i = 0; i < count; i++) {
      const m = new THREE.Mesh(this.sphereGeo, this.mats.mist.clone());
      const spread = big ? 4.2 : 1.8;
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * spread,
        (big ? 11.5 : 6.8) + Math.random() * (big ? 8 : 4),
        (Math.random() - 0.5) * spread
      );
      this._spawnParticle(m, pos, vel, big ? 0.95 : 0.6, big ? 0.45 : 0.24, big ? 1.8 : 0.85, -18, 0.98, 0.62);
    }
  }

  spawnWaterJet(origin, targetDir, speed = 44) {
    for (let i = 0; i < 4; i++) {
      const m = new THREE.Mesh(this.sphereGeo, this.mats.waterJet.clone());
      const vel = targetDir.clone().multiplyScalar(speed + Math.random() * 6);
      vel.y += 4.2 + Math.random() * 2.0;
      vel.x += (Math.random() - 0.5) * 2.2;
      vel.z += (Math.random() - 0.5) * 2.2;
      this._spawnParticle(m, origin, vel, 0.7, 0.26, 1.05, -12, 0.99, 0.68);
    }
  }

  spawnWireSparks(pos) {
    for (let i = 0; i < 6; i++) {
      const m = new THREE.Mesh(this.boxGeo, this.mats.spark.clone());
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * 9,
        3.5 + Math.random() * 5,
        (Math.random() - 0.5) * 9
      );
      this._spawnParticle(m, pos, vel, 0.36, 0.18, 0.03, -15, 0.96, 0.95);
    }
  }

  spawnMuzzleFlash(pos) {
    const m = new THREE.Mesh(this.sphereGeo, this.mats.spark.clone());
    this._spawnParticle(m, pos, new THREE.Vector3(0, 0.4, 0), 0.07, 0.62, 0.08, 0, 1, 0.95);
  }

  spawnExplosion(pos, scale = 1.0) {
    for (let i = 0; i < 18; i++) {
      const fiery = i < 11;
      const m = new THREE.Mesh(this.sphereGeo, fiery ? this.mats.fire.clone() : this.mats.smoke.clone());
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * 16 * scale,
        (4 + Math.random() * 12) * scale,
        (Math.random() - 0.5) * 16 * scale
      );
      this._spawnParticle(
        m,
        pos,
        vel,
        fiery ? 0.62 : 1.35,
        (fiery ? 0.8 : 1.0) * scale,
        (fiery ? 3.0 : 4.0) * scale,
        fiery ? -4 : 1.5,
        0.94,
        fiery ? 0.95 : 0.5
      );
    }
    this.spawnWaterSplash(pos, true);
  }

  spawnFlareBurst(origin, shipForward) {
    const right = new THREE.Vector3(-shipForward.z, 0, shipForward.x);
    for (let i = 0; i < 6; i++) {
      const side = i % 2 === 0 ? -1 : 1;
      const mesh = new THREE.Mesh(this.sphereGeo, this.mats.flare.clone());
      mesh.scale.setScalar(0.5);
      mesh.position.copy(origin);
      this.scene.add(mesh);
      const vel = right.clone().multiplyScalar(side * (9 + Math.random() * 8))
        .addScaledVector(shipForward, (Math.random() - 0.5) * 8);
      vel.y = 10 + Math.random() * 5;
      this.flares.push({ mesh, vel, life: 3.5, maxLife: 3.5 });
    }
  }

  spawnProjectile({ origin, velocity, owner, type = 'bullet', damage = 12 }) {
    const isRocket = type === 'rpg';
    const mesh = new THREE.Mesh(
      isRocket ? this.rocketGeo : this.tracerGeo,
      isRocket
        ? this.mats.rocket
        : owner === 'player' || owner === 'ally'
          ? this.mats.tracerFriendly
          : this.mats.tracerEnemy
    );
    mesh.position.copy(origin);
    mesh.lookAt(origin.clone().add(velocity));
    this.scene.add(mesh);
    this.projectiles.push({
      mesh,
      vel: velocity.clone(),
      owner,
      type,
      damage,
      life: isRocket ? 5.2 : 2.3,
      smokeTimer: 0
    });
  }

  update(dt, sampleWaveFn, time, waveScale, onProjectileHit) {
    for (let i = this.particles.length - 1; i >= 0; i--) {
      const p = this.particles[i];
      p.life -= dt;
      if (p.life <= 0) {
        this.scene.remove(p.mesh);
        this.particles.splice(i, 1);
        continue;
      }
      p.vel.y += p.gravity * dt;
      p.vel.multiplyScalar(Math.pow(p.drag, dt * 60));
      p.mesh.position.addScaledVector(p.vel, dt);
      const t = 1 - p.life / p.maxLife;
      const sc = p.scaleStart + (p.scaleEnd - p.scaleStart) * t;
      p.mesh.scale.setScalar(Math.max(0.01, sc));
      if (p.mesh.material && p.mesh.material.transparent) {
        p.mesh.material.opacity = Math.max(0, (1 - t) * p.maxOpacity);
      }
    }

    for (let i = this.flares.length - 1; i >= 0; i--) {
      const fl = this.flares[i];
      fl.life -= dt;
      if (fl.life <= 0) {
        this.scene.remove(fl.mesh);
        this.flares.splice(i, 1);
        continue;
      }
      fl.vel.y -= 5.2 * dt;
      fl.vel.multiplyScalar(0.985);
      fl.mesh.position.addScaledVector(fl.vel, dt);
      if (Math.random() < 0.45) {
        this.spawnSmokePuff(fl.mesh.position, 0.32, false);
      }
    }

    for (let i = this.projectiles.length - 1; i >= 0; i--) {
      const pr = this.projectiles[i];
      pr.life -= dt;
      if (pr.life <= 0) {
        this.scene.remove(pr.mesh);
        this.projectiles.splice(i, 1);
        continue;
      }
      pr.vel.y -= (pr.type === 'rpg' ? 2.4 : 3.0) * dt;
      pr.mesh.position.addScaledVector(pr.vel, dt);
      pr.mesh.lookAt(pr.mesh.position.clone().add(pr.vel));

      if (pr.type === 'rpg') {
        pr.smokeTimer += dt;
        if (pr.smokeTimer > 0.03) {
          pr.smokeTimer = 0;
          this.spawnSmokePuff(pr.mesh.position, 0.42, Math.random() < 0.38);
        }
        for (const fl of this.flares) {
          if (fl.mesh.position.distanceTo(pr.mesh.position) < 28) {
            pr.vel.x += (Math.random() - 0.5) * 45 * dt;
            pr.vel.y += 18 * dt;
          }
        }
      }

      const hitResult = onProjectileHit(pr);
      if (hitResult) {
        if (pr.type === 'rpg') this.spawnExplosion(pr.mesh.position, 1.15);
        else this.spawnWireSparks(pr.mesh.position);
        this.scene.remove(pr.mesh);
        this.projectiles.splice(i, 1);
        continue;
      }

      const waveY = sampleWaveFn(pr.mesh.position.x, pr.mesh.position.z, time, waveScale).height;
      if (pr.mesh.position.y <= waveY) {
        pr.mesh.position.y = waveY;
        if (pr.type === 'rpg') this.spawnExplosion(pr.mesh.position, 0.9);
        else this.spawnWaterSplash(pr.mesh.position, false);
        this.scene.remove(pr.mesh);
        this.projectiles.splice(i, 1);
      }
    }
  }
}
