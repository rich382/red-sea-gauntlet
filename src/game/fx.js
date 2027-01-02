// Crisp 3D Combat & Ocean FX manager (bloom-ready high-luminance tracers, flares, fireballs,
// fine bow-spray mist, water splash columns, high-pressure arcing water-cannon jets, hit sparks).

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
    this.tracerGeo = new THREE.BoxGeometry(0.24, 0.24, 4.8);
    this.rocketGeo = new THREE.CylinderGeometry(0.16, 0.22, 2.0, 6);
    this.rocketGeo.rotateX(Math.PI / 2);

    // High-HDR colors (>1.0) trigger subtle UnrealBloom glow cleanly!
    this.mats = {
      mist: new THREE.MeshBasicMaterial({ color: 0xe6f4ff, transparent: true, opacity: 0.58 }),
      waterJet: new THREE.MeshBasicMaterial({ color: new THREE.Color(1.25, 1.85, 2.2), transparent: true, opacity: 0.86 }),
      waterFoam: new THREE.MeshBasicMaterial({ color: 0xf0fbff, transparent: true, opacity: 0.82 }),
      smoke: new THREE.MeshBasicMaterial({ color: 0x262a2e, transparent: true, opacity: 0.48 }),
      flareSmoke: new THREE.MeshBasicMaterial({ color: 0xd8e0e8, transparent: true, opacity: 0.58 }),
      fire: new THREE.MeshBasicMaterial({ color: new THREE.Color(2.9, 1.25, 0.25), transparent: true, opacity: 0.96 }),
      spark: new THREE.MeshBasicMaterial({ color: new THREE.Color(3.2, 2.4, 0.75), transparent: true, opacity: 0.98 }),
      flare: new THREE.MeshBasicMaterial({ color: new THREE.Color(4.0, 3.1, 1.7), transparent: true, opacity: 1.0 }),
      tracerFriendly: new THREE.MeshBasicMaterial({ color: new THREE.Color(3.6, 2.6, 0.75) }),
      tracerEnemy: new THREE.MeshBasicMaterial({ color: new THREE.Color(3.2, 0.62, 0.25) }),
      rocket: new THREE.MeshStandardMaterial({ color: 0x3b443b, emissive: new THREE.Color(3.0, 1.0, 0.2), emissiveIntensity: 1.15 })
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
    if (this.particles.length > 480) {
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
        opacity: 0.09,
        depthWrite: false
      });
      const sp = new THREE.Sprite(mat);
      this._spawnParticle(sp, spawnPos, vel, 0.42, 0.42 * scale, 1.15 * scale, -8.5, 0.95, 0.36);
    }
  }

  spawnSmokePuff(pos, scale = 1.0, fiery = false, light = false) {
    const mat = fiery
      ? this.mats.fire.clone()
      : light
        ? this.mats.flareSmoke.clone()
        : this.mats.smoke.clone();
    const m = new THREE.Mesh(this.sphereGeo, mat);
    const vel = new THREE.Vector3((Math.random() - 0.5) * 1.6, 3.0 + Math.random() * 2.0, (Math.random() - 0.5) * 1.6);
    this._spawnParticle(m, pos, vel, fiery ? 0.52 : 1.45, 0.42 * scale, 2.3 * scale, 0.35, 0.98, fiery ? 0.92 : light ? 0.54 : 0.42);
  }

  spawnWaterSplash(pos, big = false) {
    const count = big ? 14 : 7;
    for (let i = 0; i < count; i++) {
      const m = new THREE.Mesh(this.sphereGeo, (i % 2 === 0 ? this.mats.waterFoam : this.mats.mist).clone());
      const spread = big ? 5.0 : 2.2;
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * spread,
        (big ? 12.0 : 7.5) + Math.random() * (big ? 8 : 4.5),
        (Math.random() - 0.5) * spread
      );
      this._spawnParticle(m, pos, vel, big ? 0.95 : 0.62, big ? 0.5 : 0.28, big ? 1.9 : 0.95, -18, 0.98, 0.72);
    }
  }

  // Thick, unmistakable high-pressure arcing blue-white water cannon stream
  spawnWaterJet(origin, targetDir, speed = 52) {
    for (let i = 0; i < 6; i++) {
      const isCore = i < 4;
      const m = new THREE.Mesh(this.sphereGeo, (isCore ? this.mats.waterJet : this.mats.waterFoam).clone());
      const vel = targetDir.clone().multiplyScalar(speed * (0.88 + Math.random() * 0.24));
      vel.y += (6.2 + Math.random() * 2.6);
      vel.x += (Math.random() - 0.5) * 1.9;
      vel.z += (Math.random() - 0.5) * 1.9;
      this._spawnParticle(
        m,
        origin.clone().addScaledVector(targetDir, i * 0.45),
        vel,
        0.92,
        isCore ? 0.46 : 0.36,
        isCore ? 1.65 : 2.1,
        -13.5,
        0.992,
        isCore ? 0.85 : 0.72
      );
    }
  }

  spawnWireSparks(pos) {
    for (let i = 0; i < 8; i++) {
      const m = new THREE.Mesh(this.boxGeo, this.mats.spark.clone());
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * 11,
        4.0 + Math.random() * 6,
        (Math.random() - 0.5) * 11
      );
      this._spawnParticle(m, pos, vel, 0.42, 0.24, 0.04, -15, 0.96, 0.98);
    }
  }

  spawnMuzzleFlash(pos) {
    const m = new THREE.Mesh(this.sphereGeo, this.mats.spark.clone());
    this._spawnParticle(m, pos, new THREE.Vector3(0, 0.4, 0), 0.08, 0.78, 0.1, 0, 1, 0.98);
  }

  spawnExplosion(pos, scale = 1.0) {
    for (let i = 0; i < 22; i++) {
      const fiery = i < 14;
      const m = new THREE.Mesh(this.sphereGeo, fiery ? this.mats.fire.clone() : this.mats.smoke.clone());
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * 18 * scale,
        (5 + Math.random() * 14) * scale,
        (Math.random() - 0.5) * 18 * scale
      );
      this._spawnParticle(
        m,
        pos,
        vel,
        fiery ? 0.72 : 1.45,
        (fiery ? 0.95 : 1.1) * scale,
        (fiery ? 3.4 : 4.4) * scale,
        fiery ? -4 : 1.5,
        0.94,
        fiery ? 0.96 : 0.52
      );
    }
    this.spawnWaterSplash(pos, true);
  }

  spawnFlareBurst(origin, shipForward, deflectRadius = 40) {
    const right = new THREE.Vector3(-shipForward.z, 0, shipForward.x);
    for (let i = 0; i < 6; i++) {
      const side = i % 2 === 0 ? -1 : 1;
      const mesh = new THREE.Mesh(this.sphereGeo, this.mats.flare.clone());
      mesh.scale.setScalar(0.75);
      mesh.position.copy(origin);
      this.scene.add(mesh);
      const fan = (Math.floor(i / 2) - 1) * 7.5;
      const vel = right.clone().multiplyScalar(side * (12 + Math.random() * 9))
        .addScaledVector(shipForward, fan + (Math.random() - 0.5) * 5);
      vel.y = 13 + Math.random() * 6;
      this.flares.push({ mesh, vel, life: 3.6, maxLife: 3.6, deflectRadius });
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
      prevPos: origin.clone(),
      vel: velocity.clone(),
      owner,
      type,
      damage,
      life: isRocket ? 5.2 : 2.2,
      smokeTimer: 0
    });
  }

  update(dt, sampleWaveFn, time, waveScale, onProjectileHit, onRpgDeflected) {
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
      fl.vel.y -= 5.8 * dt;
      fl.vel.multiplyScalar(Math.pow(0.985, dt * 60));
      fl.mesh.position.addScaledVector(fl.vel, dt);
      const pulse = 0.68 + Math.sin(time * 28 + i * 2) * 0.16;
      fl.mesh.scale.setScalar(pulse * Math.min(1, fl.life / 0.6));
      if (Math.random() < 0.72) {
        this.spawnSmokePuff(fl.mesh.position, 0.45, Math.random() < 0.25, true);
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
      pr.prevPos.copy(pr.mesh.position);
      pr.vel.y -= (pr.type === 'rpg' ? 2.2 : 2.8) * dt;
      pr.mesh.position.addScaledVector(pr.vel, dt);
      pr.mesh.lookAt(pr.mesh.position.clone().add(pr.vel));

      if (pr.type === 'rpg') {
        pr.smokeTimer += dt;
        if (pr.smokeTimer > 0.028) {
          pr.smokeTimer = 0;
          this.spawnSmokePuff(pr.mesh.position, 0.48, Math.random() < 0.45);
        }
        // Active magnesium flares divert or airburst incoming enemy RPGs!
        if (pr.owner === 'enemy' && this.flares.length > 0) {
          let detonated = false;
          for (const fl of this.flares) {
            const rad = fl.deflectRadius || 40;
            const d = fl.mesh.position.distanceTo(pr.mesh.position);
            if (d < rad * 0.55) {
              this.spawnExplosion(pr.mesh.position, 0.95);
              this.scene.remove(pr.mesh);
              this.projectiles.splice(i, 1);
              if (onRpgDeflected) onRpgDeflected();
              detonated = true;
              break;
            } else if (d < rad) {
              const away = pr.mesh.position.clone().sub(fl.mesh.position).normalize();
              pr.vel.addScaledVector(away, 85 * dt);
              pr.vel.y += 26 * dt;
            }
          }
          if (detonated) continue;
        }
      }

      const hitResult = onProjectileHit(pr);
      if (hitResult) {
        if (pr.type === 'rpg') this.spawnExplosion(pr.mesh.position, 1.2);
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
