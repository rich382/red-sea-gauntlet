// Physical Rayleigh/Mie Sky (Three.js Sky) + Procedural Layered Cloud Dome
// + PMREM Environment Map reflections + Distant Gulf of Aden Coastal Mountains.

import * as THREE from 'three';
import { Sky } from 'three/examples/jsm/objects/Sky.js';
import { getSunDirectionFromPreset } from '../data/vessels.js';

const CLOUD_VERT = /* glsl */ `
  varying vec3 vDir;
  void main() {
    vDir = normalize(position);
    gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
  }
`;

const CLOUD_FRAG = /* glsl */ `
  uniform float uTime;
  uniform vec3 uSunDir;
  uniform vec3 uCloudLight;
  uniform vec3 uCloudShadow;
  uniform float uCoverage;
  uniform float uIsNight;

  varying vec3 vDir;

  float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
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

  float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(0.8, 0.6, -0.6, 0.8);
    for (int i = 0; i < 4; i++) {
      v += a * noise(p);
      p = rot * p * 2.05;
      a *= 0.5;
    }
    return v;
  }

  vec3 safeSceneColor(vec3 c) {
    vec3 result = vec3(0.0);
    if (abs(c.r) <= 1000000.0) result.r = c.r;
    if (abs(c.g) <= 1000000.0) result.g = c.g;
    if (abs(c.b) <= 1000000.0) result.b = c.b;
    return result;
  }

  void main() {
    vec3 dir = normalize(vDir);
    if (dir.y < 0.01) discard;

    // Project onto curved cloud ceiling
    vec2 uv = dir.xz / (dir.y + 0.22) * 1.15;
    vec2 drift = vec2(uTime * 0.006, uTime * 0.003);

    float n1 = fbm(uv + drift);
    float n2 = fbm(uv * 2.3 - drift * 1.4);
    float density = n1 * 0.68 + n2 * 0.32;

    float threshold = 1.0 - uCoverage;
    float cloud = smoothstep(threshold, threshold + 0.18, density);
    float horizonFade = smoothstep(0.04, 0.22, dir.y);
    float alpha = cloud * horizonFade * (uIsNight > 0.5 ? 0.58 : 0.88);

    // Sunlit silver-lining on edges facing sun
    float sunAlign = max(dot(dir, normalize(uSunDir)), 0.0);
    float rim = pow(max(sunAlign, 0.0), 4.0) * 0.62 + (1.0 - cloud) * 0.18;
    vec3 col = mix(uCloudShadow, uCloudLight, clamp(0.38 + rim + n2 * 0.40, 0.0, 1.0));

    if (alpha < 0.01) discard;
    gl_FragColor = vec4(clamp(safeSceneColor(col), vec3(0.0), vec3(12.0)), alpha);
  }
`;

const MARITIME_SKY_VERT = /* glsl */ `
  varying vec3 vDir;
  void main() {
    vDir = normalize(position);
    gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
  }
`;

const MARITIME_SKY_FRAG = /* glsl */ `
  uniform vec3 uSunDir;
  uniform vec3 uZenith;
  uniform vec3 uHorizon;
  uniform vec3 uSunColor;
  uniform float uNight;
  varying vec3 vDir;

  vec3 safeSceneColor(vec3 c) {
    vec3 result = vec3(0.0);
    if (abs(c.r) <= 1000000.0) result.r = c.r;
    if (abs(c.g) <= 1000000.0) result.g = c.g;
    if (abs(c.b) <= 1000000.0) result.b = c.b;
    return result;
  }

  void main() {
    vec3 dir = normalize(vDir);
    float h = clamp(dir.y, 0.0, 1.0);
    // Keep the dome maritime blue; gold belongs only on the skyline.
    float horizonBand = pow(max(1.0 - h, 0.0), 16.0);
    vec3 col = mix(uZenith, uHorizon, horizonBand);

    vec3 sunFlat = normalize(vec3(uSunDir.x, 0.0, uSunDir.z) + vec3(1e-4));
    vec3 dirFlat = normalize(vec3(dir.x, 0.0, dir.z) + vec3(1e-4));
    float sunSide = pow(max(dot(dirFlat, sunFlat), 0.0), 4.2);
    float sunBand = pow(max(1.0 - h, 0.0), 11.0);
    col = mix(col, uSunColor, sunBand * sunSide * (uNight > 0.5 ? 0.0 : 0.22));

    float sun = max(dot(dir, normalize(uSunDir)), 0.0);
    float glow = pow(max(sun, 0.0), 28.0) * 0.10 + pow(max(sun, 0.0), 80.0) * 0.36;
    float disk = smoothstep(0.9994, 0.99985, sun);
    col += uSunColor * glow * (uNight > 0.5 ? 0.35 : 0.85);
    col += vec3(1.0, 0.96, 0.88) * disk * (uNight > 0.5 ? 0.8 : 1.8);

    // Keep luminance in a filmic range so bloom never washes the sky to white.
    col = min(col, vec3(1.35));
    gl_FragColor = vec4(clamp(safeSceneColor(col), vec3(0.0), vec3(12.0)), 1.0);
  }
`;

function createCoastalHorizon() {
  const group = new THREE.Group();
  const ridgeMat = new THREE.MeshStandardMaterial({
    color: 0x586270,
    roughness: 0.98,
    metalness: 0.0
  });

  // Distant arid Somali (starboard) & Yemeni (port) mountain ranges with smooth tapered ends
  for (const side of [-1, 1]) {
    const segs = 64;
    const len = 1900;
    const geo = new THREE.PlaneGeometry(len, 85, segs, 4);
    const pos = geo.attributes.position;
    for (let i = 0; i < pos.count; i++) {
      const x = pos.getX(i);
      const y = pos.getY(i);
      const edgeU = (x + len / 2) / len;
      const envelope = Math.pow(Math.sin(Math.max(0, Math.min(1, edgeU)) * Math.PI), 0.65);
      const t = (y + 42.5) / 85;
      if (t > 0.1) {
        const ridge =
          32 +
          Math.sin(x * 0.007 + side * 2.0) * 20 +
          Math.sin(x * 0.019 - side) * 12 +
          Math.cos(x * 0.043) * 6;
        pos.setY(i, -26 + ridge * t * envelope);
      } else {
        pos.setY(i, -26);
      }
    }
    geo.computeVertexNormals();
    const mesh = new THREE.Mesh(geo, ridgeMat);
    mesh.position.set(side * 680, 18, 0);
    mesh.rotation.y = side < 0 ? Math.PI / 2 : -Math.PI / 2;
    group.add(mesh);
  }
  return group;
}

export function createSkyAndLighting(scene, renderer, weatherPreset) {
  const sky = new Sky();
  sky.scale.setScalar(1800);
  sky.visible = false;
  scene.add(sky);

  const maritimeSkyMat = new THREE.ShaderMaterial({
    vertexShader: MARITIME_SKY_VERT,
    fragmentShader: MARITIME_SKY_FRAG,
    side: THREE.BackSide,
    depthWrite: false,
    uniforms: {
      uSunDir: { value: new THREE.Vector3(...getSunDirectionFromPreset(weatherPreset)) },
      uZenith: { value: new THREE.Color(weatherPreset.skyTop) },
      uHorizon: { value: new THREE.Color(weatherPreset.skyHorizon) },
      uSunColor: { value: new THREE.Color(weatherPreset.sunColor) },
      uNight: { value: weatherPreset.isNight ? 1.0 : 0.0 }
    }
  });
  const maritimeSky = new THREE.Mesh(new THREE.SphereGeometry(1680, 32, 20), maritimeSkyMat);
  maritimeSky.frustumCulled = false;
  maritimeSky.renderOrder = -2;
  scene.add(maritimeSky);

  // Night star dome (visible only during Moonlit Night Raid)
  const starCount = 450;
  const starPos = new Float32Array(starCount * 3);
  for (let i = 0; i < starCount; i++) {
    const theta = Math.random() * Math.PI * 2;
    const phi = Math.acos(0.1 + Math.random() * 0.9);
    const r = 820;
    starPos[i * 3] = r * Math.sin(phi) * Math.cos(theta);
    starPos[i * 3 + 1] = r * Math.cos(phi);
    starPos[i * 3 + 2] = r * Math.sin(phi) * Math.sin(theta);
  }
  const starGeo = new THREE.BufferGeometry();
  starGeo.setAttribute('position', new THREE.BufferAttribute(starPos, 3));
  const starMat = new THREE.PointsMaterial({ color: 0xdbeafe, size: 2.2, sizeAttenuation: false, transparent: true, opacity: 0.85 });
  const stars = new THREE.Points(starGeo, starMat);
  stars.visible = !!weatherPreset.isNight;
  scene.add(stars);

  // Procedural layered cloud dome
  const cloudGeo = new THREE.SphereGeometry(860, 32, 20);
  const cloudMat = new THREE.ShaderMaterial({
    vertexShader: CLOUD_VERT,
    fragmentShader: CLOUD_FRAG,
    side: THREE.BackSide,
    transparent: true,
    depthWrite: false,
    uniforms: {
      uTime: { value: 0 },
      uSunDir: { value: new THREE.Vector3(...getSunDirectionFromPreset(weatherPreset)) },
      uCloudLight: { value: new THREE.Color(...weatherPreset.cloudLight) },
      uCloudShadow: { value: new THREE.Color(...weatherPreset.cloudShadow) },
      uCoverage: { value: weatherPreset.cloudCoverage },
      uIsNight: { value: weatherPreset.isNight ? 1.0 : 0.0 }
    }
  });
  const cloudDome = new THREE.Mesh(cloudGeo, cloudMat);
  cloudDome.frustumCulled = false;
  scene.add(cloudDome);

  // Distant Gulf of Aden mountain ridges
  const coast = createCoastalHorizon();
  scene.add(coast);

  // Primary directional sun/moon light with soft shadows
  const sunLight = new THREE.DirectionalLight(weatherPreset.sunColor, weatherPreset.sunIntensity);
  sunLight.castShadow = true;
  sunLight.shadow.mapSize.width = 2048;
  sunLight.shadow.mapSize.height = 2048;
  sunLight.shadow.camera.near = 8;
  sunLight.shadow.camera.far = 280;
  const d = 48;
  sunLight.shadow.camera.left = -d;
  sunLight.shadow.camera.right = d;
  sunLight.shadow.camera.top = d;
  sunLight.shadow.camera.bottom = -d;
  sunLight.shadow.bias = -0.0005;
  scene.add(sunLight);
  scene.add(sunLight.target);

  const hemiLight = new THREE.HemisphereLight(
    weatherPreset.hemiSky,
    weatherPreset.hemiGround,
    weatherPreset.hemiIntensity
  );
  scene.add(hemiLight);

  // Soft fill from the shadow side so stern plates and boot-top paint stay readable.
  const fillLight = new THREE.DirectionalLight(0xd5e6f4, 0.72);
  fillLight.castShadow = false;
  scene.add(fillLight);
  scene.add(fillLight.target);

  // PMREM generator for genuine PBR metallic/glass reflections
  const pmrem = new THREE.PMREMGenerator(renderer);
  pmrem.compileEquirectangularShader();
  let envRT = null;

  const sunDirVec = new THREE.Vector3();

  function applyWeather(preset) {
    const dir = getSunDirectionFromPreset(preset);
    sunDirVec.set(dir[0], dir[1], dir[2]).normalize();

    const u = sky.material.uniforms;
    u['turbidity'].value = preset.turbidity;
    u['rayleigh'].value = preset.rayleigh;
    u['mieCoefficient'].value = preset.mieCoefficient;
    u['mieDirectionalG'].value = preset.mieDirectionalG;
    u['sunPosition'].value.copy(sunDirVec);

    maritimeSkyMat.uniforms.uSunDir.value.copy(sunDirVec);
    maritimeSkyMat.uniforms.uZenith.value.setHex(preset.skyTop);
    maritimeSkyMat.uniforms.uHorizon.value.setHex(preset.skyHorizon);
    maritimeSkyMat.uniforms.uSunColor.value.setHex(preset.sunColor);
    maritimeSkyMat.uniforms.uNight.value = preset.isNight ? 1.0 : 0.0;

    stars.visible = !!preset.isNight;

    cloudMat.uniforms.uSunDir.value.copy(sunDirVec);
    cloudMat.uniforms.uCloudLight.value.setRGB(...preset.cloudLight);
    cloudMat.uniforms.uCloudShadow.value.setRGB(...preset.cloudShadow);
    cloudMat.uniforms.uCoverage.value = preset.cloudCoverage;
    cloudMat.uniforms.uIsNight.value = preset.isNight ? 1.0 : 0.0;

    sunLight.color.setHex(preset.sunColor);
    sunLight.intensity = preset.sunIntensity;
    hemiLight.color.setHex(preset.hemiSky);
    hemiLight.groundColor.setHex(preset.hemiGround);
    hemiLight.intensity = (preset.hemiIntensity || 1.0) * 0.96;
    fillLight.color.setHex(preset.isNight ? 0x6f88aa : 0xc5d8ea);
    fillLight.intensity = preset.isNight ? 0.28 : 0.52;

    renderer.toneMappingExposure = preset.exposure || 0.74;
    scene.fog = new THREE.FogExp2(preset.fogColor, preset.fogDensity);

    // Rebuild PMREM environment map from the graded maritime sky
    const envScene = new THREE.Scene();
    const envSky = new THREE.Mesh(
      new THREE.SphereGeometry(80, 24, 16),
      maritimeSkyMat
    );
    envScene.add(envSky);

    if (envRT) envRT.dispose();
    envRT = pmrem.fromScene(envScene, 0.04);
    scene.environment = envRT.texture;
    scene.environmentIntensity = preset.envIntensity ?? 0.64;
  }

  applyWeather(weatherPreset);

  return {
    sky,
    sunLight,
    hemiLight,
    sunDirVec,
    applyWeather,
    update(time, focusPos) {
      cloudMat.uniforms.uTime.value = time;
      sky.position.copy(focusPos);
      maritimeSky.position.copy(focusPos);
      cloudDome.position.copy(focusPos);
      stars.position.copy(focusPos);
      coast.position.z = focusPos.z;
      sunLight.position.copy(focusPos).addScaledVector(sunDirVec, 170);
      sunLight.target.position.copy(focusPos);
      fillLight.position.set(
        focusPos.x - sunDirVec.x * 90,
        focusPos.y + 48,
        focusPos.z - sunDirVec.z * 90
      );
      fillLight.target.position.copy(focusPos);
    }
  };
}
