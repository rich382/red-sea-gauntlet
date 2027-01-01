// Custom GLSL Gerstner Wave Ocean Shader + matching CPU wave sampler
// so vessels physically heave, pitch, and roll on the real waves.

import * as THREE from 'three';

// 5 multi-directional Gerstner wave components: [dirX, dirZ, steepness, wavelength, speed]
export const WAVE_DEFS = [
  [0.86, 0.51, 0.19, 44.0, 1.05],
  [0.32, 0.95, 0.16, 29.0, 1.25],
  [-0.72, 0.69, 0.14, 19.0, 1.45],
  [0.95, -0.31, 0.11, 13.0, 1.70],
  [-0.41, -0.91, 0.08, 8.5, 2.05]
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

  // Approximate surface normal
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
  uniform vec2 uOriginOffset;

  varying vec3 vWorldPos;
  varying vec3 vNormal;
  varying float vFoam;
  varying float vCrest;

  struct WaveResult {
    vec3 disp;
    vec3 tangent;
    vec3 binormal;
    float foam;
  };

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

    addGerstner(xz, vec2(0.86, 0.51), 0.19, 44.0, 1.05, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(0.32, 0.95), 0.16, 29.0, 1.25, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(-0.72, 0.69), 0.14, 19.0, 1.45, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(0.95, -0.31), 0.11, 13.0, 1.70, disp, tangent, binormal, foam);
    addGerstner(xz, vec2(-0.41, -0.91), 0.08, 8.5, 2.05, disp, tangent, binormal, foam);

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
  uniform vec3 uSkyColor;
  uniform vec3 uFogColor;
  uniform float uFogDensity;
  uniform vec3 uDeepColor;
  uniform vec3 uShallowColor;
  uniform float uSpecPower;

  varying vec3 vWorldPos;
  varying vec3 vNormal;
  varying float vFoam;
  varying float vCrest;

  // Lightweight procedural detail normal + foam noise
  float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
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

  void main() {
    vec3 V = normalize(cameraPosition - vWorldPos);
    vec3 L = normalize(uSunDir);

    // Fine capillary wave ripples for sparkling water surface
    vec2 uv1 = vWorldPos.xz * 0.22 + vec2(uTime * 0.35, uTime * 0.21);
    vec2 uv2 = vWorldPos.xz * 0.48 - vec2(uTime * 0.28, -uTime * 0.42);
    float r1 = noise(uv1) - 0.5;
    float r2 = noise(uv2) - 0.5;
    vec3 N = normalize(vNormal + vec3((r1 + r2 * 0.6) * 0.16, 0.0, (r2 - r1 * 0.6) * 0.16));

    // Schlick Fresnel reflection
    float NdotV = max(dot(N, V), 0.0);
    float fresnel = 0.04 + 0.96 * pow(1.0 - NdotV, 4.2);

    // Deep-to-shallow ocean base + sunlit subsurface scattering on wave crests
    float crestFactor = clamp((vCrest + 1.4) * 0.35, 0.0, 1.0);
    vec3 waterCol = mix(uDeepColor, uShallowColor, crestFactor * 0.65);

    // Subsurface turquoise glow when looking through backlit wave crests
    float sss = pow(max(dot(V, -L + N * 0.45), 0.0), 3.0) * clamp(vCrest * 0.55 + 0.35, 0.0, 1.0);
    waterCol += uShallowColor * uSunColor * sss * 0.55;

    // Diffuse sunlight wrap
    float NdotL = max(dot(N, L), 0.0);
    waterCol *= (0.52 + 0.68 * NdotL);

    // Sky reflection blended by Fresnel
    vec3 col = mix(waterCol, uSkyColor * 0.92, clamp(fresnel * 0.85, 0.0, 0.88));

    // Crisp sun specular path + broader glint
    vec3 H = normalize(L + V);
    float specSharp = pow(max(dot(N, H), 0.0), uSpecPower) * 2.4;
    float specBroad = pow(max(dot(N, H), 0.0), 22.0) * 0.28;
    col += uSunColor * (specSharp + specBroad);

    // Whitecap foam on steep wave crests
    float foamNoise = noise(vWorldPos.xz * 0.42 + uTime * 0.4) * 0.55 + noise(vWorldPos.xz * 1.15 - uTime * 0.5) * 0.45;
    float foamMask = smoothstep(0.38, 0.72, vFoam * 0.85 + foamNoise * 0.35);
    vec3 foamColor = mix(vec3(0.75, 0.85, 0.92), vec3(0.98, 0.99, 1.0), NdotL) * (0.45 + 0.55 * length(uSunColor) * 0.58);
    col = mix(col, foamColor, foamMask * 0.72);

    // Exponential squared fog into horizon haze
    float dist = length(cameraPosition - vWorldPos);
    float fogFactor = 1.0 - exp(-pow(dist * uFogDensity, 2.0));
    col = mix(col, uFogColor, clamp(fogFactor, 0.0, 1.0));

    gl_FragColor = vec4(col, 1.0);
  }
`;

export function createOcean(weatherPreset, waveScale = 1.0) {
  const size = 1400;
  const segments = 190;
  const geo = new THREE.PlaneGeometry(size, size, segments, segments);
  geo.rotateX(-Math.PI / 2);

  const sunDir = new THREE.Vector3(...weatherPreset.sunDir).normalize();
  const mat = new THREE.ShaderMaterial({
    vertexShader: VERTEX_SHADER,
    fragmentShader: FRAGMENT_SHADER,
    uniforms: {
      uTime: { value: 0 },
      uWaveScale: { value: waveScale },
      uOriginOffset: { value: new THREE.Vector2(0, 0) },
      uSunDir: { value: sunDir },
      uSunColor: { value: new THREE.Color(weatherPreset.sunColor) },
      uSkyColor: { value: new THREE.Color(weatherPreset.skyHorizon) },
      uFogColor: { value: new THREE.Color(weatherPreset.fogColor) },
      uFogDensity: { value: weatherPreset.fogDensity },
      uDeepColor: { value: new THREE.Color(...weatherPreset.oceanDeep) },
      uShallowColor: { value: new THREE.Color(...weatherPreset.oceanShallow) },
      uSpecPower: { value: weatherPreset.specularPower }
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
      mat.uniforms.uSunDir.value.set(...preset.sunDir).normalize();
      mat.uniforms.uSunColor.value.setHex(preset.sunColor);
      mat.uniforms.uSkyColor.value.setHex(preset.skyHorizon);
      mat.uniforms.uFogColor.value.setHex(preset.fogColor);
      mat.uniforms.uFogDensity.value = preset.fogDensity;
      mat.uniforms.uDeepColor.value.setRGB(...preset.oceanDeep);
      mat.uniforms.uShallowColor.value.setRGB(...preset.oceanShallow);
      mat.uniforms.uSpecPower.value = preset.specularPower;
    },
    update(time, focusX, focusZ) {
      mat.uniforms.uTime.value = time;
      // Snap ocean plane to vertex grid around player so waves stay seamless forever
      mesh.position.x = Math.round(focusX / gridSnap) * gridSnap;
      mesh.position.z = Math.round(focusZ / gridSnap) * gridSnap;
    }
  };
}
