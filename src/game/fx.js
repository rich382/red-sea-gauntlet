// 3D Combat & Ocean FX manager:
// Bow spray, V-wake foam, funnel smoke, tracers, muzzle flashes, water splash columns,
// RPG smoke trails & fiery explosions, arcing water cannon jets, barbed-wire sparks, flares.

import * as THREE from 'three';

export class FxManager {
  constructor(scene) {
    this.scene = scene;
    this.particles = [];
    this.projectiles = [];
    this.flares = [];

    // Shared geometries & materials for high FPS
    this.sphereGeo = new THREE.SphereGeometry(1, 6, 6);
    this.boxGeo = new THREE.BoxGeometry(1, 1, 1);
    this.tracerGeo = new THREE.BoxGeometry(0.18, 0.18, 2.4);
    this.rocketGeo = new THREE.CylinderGeometry(0.14, 0.18, 1.5, 6);
    this.rocketGeo.rotateX(Math.PI / 2);

    this.mats = {
      foam: new THREE.MeshBasicMaterial({ color: 0xebf6ff, transparent: true, opacity: 0.72 }),
      waterJet: new THREE.MeshBasicMaterial({ color: 0x8be2ff, transparent: true, opacity: 0.78 }),
      smoke: new THREE.MeshBasicMaterial({ color: 0x2a2d30, transparent: true, opacity: 0.55 }),
      fire: new THREE.MeshBasicMaterial({ color: 0xff7b22, transparent: true, opacity: 0.92 }),
      spark: new THREE.MeshBasicMaterial({ color: 0xffe47a, transparent: true, opacity: 0.95 }),
      flare: new THREE.MeshBasicMaterial({ color: 0xfff7d6, transparent: true, opacity: 0.98 }),
      tracerFriendly: new THREE.MeshBasicMaterial({ color: 0xffd255 }),
      tracerEnemy: new THREE.MeshBasicMaterial({ color: 0xff5a36 }),
      rocket: new THREE.MeshStandardMaterial({ color: 0x3b443b, emissive: 0xff5500, emissiveIntensity: 0.8 })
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

  _spawnParticle(mesh, pos, vel, life, scaleStart, scaleEnd, gravity = 0, drag = 0.98) {
    if (this.particles.length > 340) {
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
      drag
    });
  }

  spawnWake(pos, forward, width = 1.6, speed = 10) {
    const right = new THREE.Vector3(-forward.z, 0, forward.x);
    for (const side of [-1, 1]) {
      const p = pos.clone()
        .addScaledVector(right, side * width * (0.4 + Math.random() * 0.4))
        .add(new THREE.Vector3(0, 0.15, 0));
      const vel = right.clone().multiplyScalar(side * (1.5 + Math.random() * 2.2))
        .addScaledVector(forward, -speed * 0.18);
      vel.y = 0.4 + Math.random() * 0.6;
      const m = new THREE.Mesh(this.sphereGeo, this.mats.foam.clone());
      this._spawnParticle(m, p, vel, 0.9 + Math.random() * 0.5, 0.55, 2.2, -1.2, 0.96);
    }
  }

  spawnBowSpray(pos, forward, scale = 1.0) {
    const right = new THREE.Vector3(-forward.z, 0, forward.x);
    for (let i = 0; i < 2; i++) {
      const side = i === 0 ? -1 : 1;
      const vel = right.clone().multiplyScalar(side * (2.5 + Math.random() * 2.5) * scale)
        .addScaledVector(forward, 1.5);
      vel.y = (3.0 + Math.random() * 2.5) * scale;
      const m = new THREE.Mesh(this.sphereGeo, this.mats.foam.clone());
      this._spawnParticle(m, pos, vel, 0.65, 0.45 * scale, 1.45 * scale, -11, 0.97);
    }
  }

  spawnSmokePuff(pos, scale = 1.0, fiery = false) {
    const mat = fiery ? this.mats.fire.clone() : this.mats.smoke.clone();
    const m = new THREE.Mesh(this.sphereGeo, mat);
    const vel = new THREE.Vector3((Math.random() - 0.5) * 1.8, 3.2 + Math.random() * 2.2, (Math.random() - 0.5) * 1.8);
    this._spawnParticle(m, pos, vel, fiery ? 0.55 : 1.45, 0.5 * scale, 2.4 * scale, 0.4, 0.98);
  }

  spawnWaterSplash(pos, big = false) {
    const count = big ? 10 : 5;
    for (let i = 0; i < count; i++) {
      const m = new THREE.Mesh(this.sphereGeo, this.mats.foam.clone());
      const spread = big ? 4.5 : 2.0;
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * spread,
        (big ? 11 : 6.5) + Math.random() * (big ? 8 : 4),
        (Math.random() - 0.5) * spread
      );
      this._spawnParticle(m, pos, vel, big ? 1.0 : 0.65, big ? 0.65 : 0.35, big ? 2.1 : 1.0, -18, 0.98);
    }
  }

  spawnWaterJet(origin, targetDir, speed = 42) {
    for (let i = 0; i < 3; i++) {
      const m = new THREE.Mesh(this.sphereGeo, this.mats.waterJet.clone());
      const vel = targetDir.clone().multiplyScalar(speed + Math.random() * 6);
      vel.y += 4.5 + Math.random() * 2.0;
      vel.x += (Math.random() - 0.5) * 2.5;
      vel.z += (Math.random() - 0.5) * 2.5;
      this._spawnParticle(m, origin, vel, 0.72, 0.42, 1.35, -12, 0.99);
    }
  }

  spawnWireSparks(pos) {
    for (let i = 0; i < 5; i++) {
      const m = new THREE.Mesh(this.boxGeo, this.mats.spark.clone());
      const vel = new THREE.Vector3(
        (Math.random() - 0.5) * 8,
        3 + Math.random() * 5,
        (Math.random() - 0.5) * 8
      );
      this._spawnParticle(m, pos, vel, 0.38, 0.22, 0.04, -15, 0.96);
    }
  }

  spawnMuzzleFlash(pos) {
    const m = new THREE.Mesh(this.sphereGeo, this.mats.spark.clone());
    this._spawnParticle(m, pos, new THREE.Vector3(0, 0.5, 0), 0.08, 0.75, 0.1, 0, 1);
  }

  spawnExplosion(pos, scale = 1.0) {
    for (let i = 0; i < 16; i++) {
      const fiery = i < 10;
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
        fiery ? 0.65 : 1.35,
        (fiery ? 0.9 : 1.2) * scale,
        (fiery ? 3.2 : 4.2) * scale,
        fiery ? -4 : 1.5,
        0.94
      );
    }
    this.spawnWaterSplash(pos, true);
  }

  spawnFlareBurst(origin, shipForward) {
    const right = new THREE.Vector3(-shipForward.z, 0, shipForward.x);
    for (let i = 0; i < 6; i++) {
      const side = i % 2 === 0 ? -1 : 1;
      const mesh = new THREE.Mesh(this.sphereGeo, this.mats.flare.clone());
      mesh.scale.setScalar(0.55);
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
    const targetLook = origin.clone().add(velocity);
    mesh.lookAt(targetLook);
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
    // Update particles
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
        p.mesh.material.opacity = Math.max(0, (1 - t) * 0.85);
      }
    }

    // Update flares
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
        this.spawnSmokePuff(fl.mesh.position, 0.35, false);
      }
    }

    // Update projectiles
    for (let i = this.projectiles.length - 1; i >= 0; i--) {
      const pr = this.projectiles[i];
      pr.life -= dt;
      if (pr.life <= 0) {
        this.scene.remove(pr.mesh);
        this.projectiles.splice(i, 1);
        continue;
      }
      pr.vel.y -= (pr.type === 'rpg' ? 2.4 : 3.2) * dt;
      pr.mesh.position.addScaledVector(pr.vel, dt);
      pr.mesh.lookAt(pr.mesh.position.clone().add(pr.vel));

      if (pr.type === 'rpg') {
        pr.smokeTimer += dt;
        if (pr.smokeTimer > 0.03) {
          pr.smokeTimer = 0;
          this.spawnSmokePuff(pr.mesh.position, 0.45, Math.random() < 0.35);
        }
        // Deflect RPG if near active flares!
        for (const fl of this.flares) {
          if (fl.mesh.position.distanceTo(pr.mesh.position) < 28) {
            pr.vel.x += (Math.random() - 0.5) * 45 * dt;
            pr.vel.y += 18 * dt;
          }
        }
      }

      // Check vessel hit callback
      const hitResult = onProjectileHit(pr);
      if (hitResult) {
        if (pr.type === 'rpg') this.spawnExplosion(pr.mesh.position, 1.15);
        else this.spawnWireSparks(pr.mesh.position);
        this.scene.remove(pr.mesh);
        this.projectiles.splice(i, 1);
        continue;
      }

      // Check ocean surface hit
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
