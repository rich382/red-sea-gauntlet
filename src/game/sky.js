// Procedural atmospheric sky dome + dynamic scene lighting for all 4 weather presets.

import * as THREE from 'three';

const SKY_VERT = /* glsl */ `
  varying vec3 vWorldDir;
  void main() {
    vec4 wp = modelMatrix * vec4(position, 1.0);
    vWorldDir = normalize(position);
    gl_Position = projectionMatrix * viewMatrix * wp;
  }
`;

const SKY_FRAG = /* glsl */ `
  uniform vec3 uTopColor;
  uniform vec3 uHorizonColor;
  uniform vec3 uSunDir;
  uniform vec3 uSunGlow;
  uniform float uIsNight;
  uniform float uTime;

  varying vec3 vWorldDir;

  float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
  }

  float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(
      mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x),
      mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x),
      f.y
    );
  }

  void main() {
    vec3 dir = normalize(vWorldDir);
    float h = clamp(dir.y, 0.0, 1.0);
    vec3 col = mix(uHorizonColor, uTopColor, pow(h, 0.52));

    // Soft atmospheric cloud wisps
    if (dir.y > 0.03) {
      vec2 cloudUv = dir.xz / (dir.y + 0.18) * 1.4 + vec2(uTime * 0.008, uTime * 0.004);
      float c = noise(cloudUv) * 0.6 + noise(cloudUv * 2.3) * 0.4;
      float cloudMask = smoothstep(0.52, 0.85, c) * smoothstep(0.03, 0.28, dir.y);
      vec3 cloudCol = mix(uHorizonColor * 1.15, uSunGlow, 0.35);
      col = mix(col, cloudCol, cloudMask * (uIsNight > 0.5 ? 0.18 : 0.38));
    }

    // Sun / Moon disc & atmospheric halo
    vec3 sunDir = normalize(uSunDir);
    float sunDot = max(dot(dir, sunDir), 0.0);
    float halo = pow(sunDot, 14.0) * 0.45 + pow(sunDot, 180.0) * 1.25;
    float disc = smoothstep(0.9985, 0.9994, sunDot) * 2.2;
    col += uSunGlow * (halo + disc);

    // Subtle stars on Moonlit Night Raid
    if (uIsNight > 0.5 && dir.y > 0.12) {
      vec2 starGrid = floor(dir.xz / (dir.y + 0.2) * 90.0);
      float s = hash(starGrid);
      if (s > 0.992) {
        col += vec3(0.8, 0.9, 1.0) * (0.4 + 0.6 * sin(uTime * 2.0 + s * 40.0));
      }
    }

    gl_FragColor = vec4(col, 1.0);
  }
`;

export function createSkyAndLighting(scene, weatherPreset) {
  const skyGeo = new THREE.SphereGeometry(950, 32, 20);
  const skyMat = new THREE.ShaderMaterial({
    vertexShader: SKY_VERT,
    fragmentShader: SKY_FRAG,
    side: THREE.BackSide,
    depthWrite: false,
    uniforms: {
      uTopColor: { value: new THREE.Color(weatherPreset.skyTop) },
      uHorizonColor: { value: new THREE.Color(weatherPreset.skyHorizon) },
      uSunDir: { value: new THREE.Vector3(...weatherPreset.sunDir).normalize() },
      uSunGlow: { value: new THREE.Color(weatherPreset.sunGlow) },
      uIsNight: { value: weatherPreset.isNight ? 1.0 : 0.0 },
      uTime: { value: 0 }
    }
  });
  const skyMesh = new THREE.Mesh(skyGeo, skyMat);
  skyMesh.frustumCulled = false;
  scene.add(skyMesh);

  const sunLight = new THREE.DirectionalLight(weatherPreset.sunColor, weatherPreset.sunIntensity);
  sunLight.castShadow = true;
  sunLight.shadow.mapSize.width = 2048;
  sunLight.shadow.mapSize.height = 2048;
  sunLight.shadow.camera.near = 10;
  sunLight.shadow.camera.far = 360;
  const d = 110;
  sunLight.shadow.camera.left = -d;
  sunLight.shadow.camera.right = d;
  sunLight.shadow.camera.top = d;
  sunLight.shadow.camera.bottom = -d;
  sunLight.shadow.bias = -0.0006;
  scene.add(sunLight);
  scene.add(sunLight.target);

  const hemiLight = new THREE.HemisphereLight(
    weatherPreset.hemiSky,
    weatherPreset.hemiGround,
    weatherPreset.hemiIntensity
  );
  scene.add(hemiLight);

  scene.fog = new THREE.FogExp2(weatherPreset.fogColor, weatherPreset.fogDensity);

  const sunDirVec = new THREE.Vector3(...weatherPreset.sunDir).normalize();

  return {
    skyMesh,
    sunLight,
    hemiLight,
    applyWeather(preset) {
      skyMat.uniforms.uTopColor.value.setHex(preset.skyTop);
      skyMat.uniforms.uHorizonColor.value.setHex(preset.skyHorizon);
      sunDirVec.set(...preset.sunDir).normalize();
      skyMat.uniforms.uSunDir.value.copy(sunDirVec);
      skyMat.uniforms.uSunGlow.value.setHex(preset.sunGlow);
      skyMat.uniforms.uIsNight.value = preset.isNight ? 1.0 : 0.0;

      sunLight.color.setHex(preset.sunColor);
      sunLight.intensity = preset.sunIntensity;
      hemiLight.color.setHex(preset.hemiSky);
      hemiLight.groundColor.setHex(preset.hemiGround);
      hemiLight.intensity = preset.hemiIntensity;

      scene.fog = new THREE.FogExp2(preset.fogColor, preset.fogDensity);
    },
    update(time, focusPos) {
      skyMat.uniforms.uTime.value = time;
      skyMesh.position.copy(focusPos);
      sunLight.position.copy(focusPos).addScaledVector(sunDirVec, 160);
      sunLight.target.position.copy(focusPos);
    }
  };
}
