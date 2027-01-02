// Photographic Gerstner Wave Ocean Shader with 4-Octave Scrolling Micro-Wave Normals,
// Deep Sapphire-to-Turquoise Subsurface Scattering, Schlick Fresnel Sky Reflection,
// Crisp Dual-Lobe Sun Glitter, and Lacy Wind-Streaked Whitecap Foam.

import * as THREE from 'three';
import { getSunDirectionFromPreset } from '../data/vessels.js';

// 5 multi-directional open-ocean Gerstner swells: [dirX, dirZ, steepness, wavelength, speed]
export const WAVE_DEFS = [
  [0.84, 0.54, 0.075, 64.0, 1.02],
  [0.28, 0.96, 0.065, 42.0, 1.18],
  [-0.74, 0.67, 0.052, 26.0, 1.38],
  [0.93, -0.36, 0.042, 16.0, 1.58],
  [-0.38, -0.92, 0.032, 10.5, 1.85]
];

export function sampleWave(x, z, time, waveScale = 1.0) {
  let y = 0;
  let dYdX = 0;
  let dYdZ = 0;

  for (let i = 0; i < WAVE_DEFS.length; i++) {
    const [dx, dz, steepness, wavelength, speedMult] = WAVE_DEFS[i];
    const k = (Math.PI * 2) / wavelength;
    const c = Math.sqrt(9.81 / k) * speedMult;
    const a = (steepness / k) * waveScale;
    const phase = k * (dx * x + dz * z - c * time);
    const sinP = Math.sin(phase);
    const cosP = Math.cos(phase);

    y += a * sinP;
    const slope = a * k * cosP;
    dYdX += slope * dx;
    dYdZ += slope * dz;
  }

  const nx = -dYdX;
  const ny = 1.0;
  const nz = -dYdZ;
  const invLen = 1.0 / Math.hypot(nx, ny, nz);
  return {
    height: y,
    normalX: nx * invLen,
    normalY: ny * invLen,
    normalZ: nz * invLen
  };
}

const VERTEX_SHADER = /* glsl */ `
  uniform float uTime;
  uniform float uWaveScale;

  varying vec3 vWorldPos;
  varying vec3 vNormal;
  varying float vFoam;
  varying float vCrest;

  void addGerstner(
    vec2 pos, vec2 dir, float steepness, float wavelength, float speedMult,
    inout vec3 disp, inout vec3 tangent, inout vec3 binormal, inout float foam
  ) {
    float k = 6.2831853 / wavelength;
    float c = sqrt(9.81 / k) * speedMult;
    float a = (steepness / k) * uWaveScale;
    float f = k * (dot(dir, pos) - c * uTime);
    float sinF = sin(f);
    float cosF = cos(f);

    float q = steepness * uWaveScale;
    disp.x += dir.x * (a * cosF);
    disp.y += a * sinF;
    disp.z += dir.y * (a * cosF);

    tangent += vec3(
      -dir.x * dir.x * (q * sinF),
      dir.x * (q * cosF),
      -dir.x * dir.y * (q * sinF)
    );
    binormal += vec3(
      -dir.x * dir.y * (q * sinF),
      dir.y * (q * cosF),
      -dir.y * dir.y * (q * sinF)
    );

    foam += max(0.0, sinF) * steepness;
  }

  void main() {
    vec3 baseWorld = (modelMatrix * vec4(position, 1.0)).xyz;
    vec2 xz = baseWorld.xz;

    vec3 disp = vec3(0.0);
    vec3 tangent = vec3(1.0, 0.0, 0.0);
    vec3 binormal = vec3(0.0, 0.0, 1.0);
    float foam = 0.0;

    addGerstner(xz, vec2(0.84, 0.54), 0.075, 64.0, 1.02, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(0.28, 0.96), 0.065, 42.0, 1.18, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(-0.74, 0.67), 0.052, 26.0, 1.38, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(0.93, -0.36), 0.042, 16.0, 1.58, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(-0.38, -0.92), 0.032, 10.5, 1.85, disp, tangent, binormal, foam);

    vec3 displacedWorld = baseWorld + disp;
    vWorldPos = displacedWorld;
    vNormal = normalize(cross(binormal, tangent));
    vFoam = foam;
    vCrest = disp.y;

    gl_Position = projectionMatrix * viewMatrix * vec4(displacedWorld, 1.0);
  }
`;

const FRAGMENT_SHADER = /* glsl */ `
  uniform float uTime;
  uniform vec3 uSunDir;
  uniform vec3 uSunColor;
  uniform vec3 uSkyTop;
  uniform vec3 uSkyHorizon;
  uniform vec3 uFogColor;
  uniform float uFogDensity;
  uniform vec3 uDeepColor;
  uniform vec3 uShallowColor;

  varying vec3 vWorldPos;
  varying vec3 vNormal;
  varying float vFoam;
  varying float vCrest;

  float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
  }

  float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
  }

  // 4-octave smooth scrolling capillary wave height (silky real-ocean micro-ripples, zero sandy grain)
  float microWaveHeight(vec2 p, float t) {
    float h = 0.0;
    h += noise(p * 0.28 + vec2(t * 0.42, t * 0.25)) * 0.48;
    h += noise(p * 0.68 - vec2(t * 0.36, -t * 0.48)) * 0.28;
    h += noise(p * 1.45 + vec2(-t * 0.58, t * 0.52)) * 0.15;
    h += noise(p * 2.35 - vec2(t * 0.72, t * 0.41)) * 0.08;
    h += sin(dot(p, vec2(2.1, 1.4)) - t * 2.4) * 0.045 + sin(dot(p, vec2(-1.7, 2.3)) - t * 2.8) * 0.045;
    return h;
  }

  vec3 safeSceneColor(vec3 c) {
    vec3 result = vec3(0.0);
    if (abs(c.r) <= 1000000.0) result.r = c.r;
    if (abs(c.g) <= 1000000.0) result.g = c.g;
    if (abs(c.b) <= 1000000.0) result.b = c.b;
    return result;
  }

  void main() {
    vec3 toCam = cameraPosition - vWorldPos;
    float dist = length(toCam);
    vec3 V = toCam / max(dist, 0.001);
    vec3 L = normalize(uSunDir);

    // Smooth distance-attenuated micro-wave normals
    float detailFade = 1.0 - smoothstep(22.0, 190.0, dist);
    float eps = 0.32;
    vec2 xz = vWorldPos.xz;
    float hC = microWaveHeight(xz, uTime);
    float hX = microWaveHeight(xz + vec2(eps, 0.0), uTime);
    float hZ = microWaveHeight(xz + vec2(0.0, eps), uTime);
    vec3 microN = vec3((hC - hX) * 0.52, 0.0, (hC - hZ) * 0.52) * (0.18 + 0.82 * detailFade);

    vec3 N = normalize(vNormal + microN);

    // Realistic Schlick Fresnel (F0 = 0.02 for seawater)
    float NdotV = clamp(dot(N, V), 0.0, 1.0);
    float fresnel = 0.025 + 0.975 * pow(max(1.0 - NdotV, 0.0), 4.4);

    // True sky reflection gradient based on reflected ray elevation.
    // Keep the reflected sky maritime-blue so troughs never pick up muddy haze.
    vec3 R = reflect(-V, N);
    float rElev = clamp(R.y, 0.0, 1.0);
    vec3 skyRefl = mix(uSkyHorizon, uSkyTop, pow(max(rElev, 0.0), 0.52));
    skyRefl = mix(skyRefl, uSkyTop, 0.18);
    float rSun = pow(max(dot(R, L), 0.0), 28.0);
    skyRefl += uSunColor * rSun * 0.38;

    // Deep sapphire troughs + emerald-turquoise subsurface scattering on backlit crests
    float crestNorm = clamp((vCrest + 1.2) * 0.36, 0.0, 1.0);
    vec3 waterBody = mix(uDeepColor, uShallowColor, crestNorm * 0.62);

    float sss = pow(max(dot(V, normalize(-L + N * 0.55)), 0.0), 3.6) * clamp(vCrest * 0.55 + 0.35, 0.0, 1.0);
    waterBody += uShallowColor * sss * 0.88;

    float NdotL = max(dot(N, L), 0.0);
    waterBody *= (0.50 + 0.58 * NdotL);

    // Blend refracted water body and Fresnel sky reflection
    vec3 col = mix(waterBody, skyRefl, clamp(fresnel * 0.48, 0.02, 0.58));

    // Crisp dual-lobe sun specular glitter dancing on the micro-ripples
    vec3 halfVector = L + V;
    vec3 H = dot(halfVector, halfVector) > 1e-8 ? normalize(halfVector) : N;
    float NdotH = max(dot(N, H), 0.0);
    float glitter = pow(max(NdotH, 0.0), 480.0) * 5.6;
    float sunPath = pow(max(NdotH, 0.0), 46.0) * 0.28;
    col += vec3(0.92, 0.96, 1.0) * glitter;
    col += uSunColor * sunPath;

    // Fine wind-streaked whitecaps. Large noise blobs read as painted foam patches.
    vec2 foamUv = xz * 0.92 + vec2(uTime * 0.38, uTime * 0.16);
    float streak = noise(vec2(foamUv.x * 0.35, foamUv.y * 1.8));
    float lacy = noise(foamUv) * 0.42 + noise(foamUv * 2.6 - uTime * 0.42) * 0.34 + noise(foamUv * 7.2) * 0.24;
    float crestMask = smoothstep(0.30, 0.52, vFoam * 1.22 + streak * 0.10);
    float foamAlpha = crestMask * smoothstep(0.58, 0.86, lacy) * (0.28 + 0.72 * detailFade);
    vec3 foamCol = mix(vec3(0.70, 0.84, 0.90), vec3(0.94, 0.98, 1.0), 0.46 + 0.54 * NdotL);
    col = mix(col, foamCol, clamp(foamAlpha * 0.52, 0.0, 0.48));

    // Seamless atmospheric horizon haze
    float fogFactor = 1.0 - exp(-pow(max(dist * uFogDensity, 0.0), 2.0));
    col = mix(col, uFogColor, clamp(fogFactor, 0.0, 1.0));

    gl_FragColor = vec4(clamp(safeSceneColor(col), vec3(0.0), vec3(12.0)), 1.0);
  }
`;

export function createOcean(weatherPreset, waveScale = 1.0) {
  const size = 1800;
  const segments = 220;
  const geo = new THREE.PlaneGeometry(size, size, segments, segments);
  geo.rotateX(-Math.PI / 2);

  const sunDir = new THREE.Vector3(...getSunDirectionFromPreset(weatherPreset)).normalize();
  const mat = new THREE.ShaderMaterial({
    vertexShader: VERTEX_SHADER,
    fragmentShader: FRAGMENT_SHADER,
    uniforms: {
      uTime: { value: 0 },
      uWaveScale: { value: waveScale },
      uSunDir: { value: sunDir },
      uSunColor: { value: new THREE.Color(weatherPreset.sunColor) },
      uSkyTop: { value: new THREE.Color(weatherPreset.oceanSkyTop || weatherPreset.skyTop) },
      uSkyHorizon: { value: new THREE.Color(weatherPreset.oceanSkyHorizon || weatherPreset.skyHorizon) },
      uFogColor: { value: new THREE.Color(weatherPreset.fogColor) },
      uFogDensity: { value: weatherPreset.fogDensity },
      uDeepColor: { value: new THREE.Color(...weatherPreset.oceanDeep) },
      uShallowColor: { value: new THREE.Color(...weatherPreset.oceanShallow) }
    }
  });

  const mesh = new THREE.Mesh(geo, mat);
  mesh.frustumCulled = false;

  const gridSnap = size / segments;

  return {
    mesh,
    material: mat,
    waveScale,
    applyWeather(preset, newWaveScale = 1.0) {
      this.waveScale = newWaveScale;
      mat.uniforms.uWaveScale.value = newWaveScale;
      mat.uniforms.uSunDir.value.set(...getSunDirectionFromPreset(preset)).normalize();
      mat.uniforms.uSunColor.value.setHex(preset.sunColor);
      mat.uniforms.uSkyTop.value.setHex(preset.oceanSkyTop || preset.skyTop);
      mat.uniforms.uSkyHorizon.value.setHex(preset.oceanSkyHorizon || preset.skyHorizon);
      mat.uniforms.uFogColor.value.setHex(preset.fogColor);
      mat.uniforms.uFogDensity.value = preset.fogDensity;
      mat.uniforms.uDeepColor.value.setRGB(...preset.oceanDeep);
      mat.uniforms.uShallowColor.value.setRGB(...preset.oceanShallow);
    },
    update(time, focusX, focusZ) {
      mat.uniforms.uTime.value = time;
      mesh.position.x = Math.round(focusX / gridSnap) * gridSnap;
      mesh.position.z = Math.round(focusZ / gridSnap) * gridSnap;
    }
  };
}
