// Packs Vite dist/ output into a single self-contained Cloudflare Worker (dist/worker.js)
// with proper Content-Type and caching headers. Binary GLB models are stored as base64.

import fs from 'node:fs';
import path from 'node:path';

const distDir = path.resolve('dist');
const assetsDir = path.join(distDir, 'assets');
const modelsDir = path.join(distDir, 'models');

const files = {};
const indexHtml = fs.readFileSync(path.join(distDir, 'index.html'), 'utf8');
files['/'] = { body: indexHtml, type: 'text/html; charset=utf-8' };
files['/index.html'] = { body: indexHtml, type: 'text/html; charset=utf-8' };

if (fs.existsSync(assetsDir)) {
  for (const name of fs.readdirSync(assetsDir)) {
    const full = path.join(assetsDir, name);
    if (!fs.statSync(full).isFile()) continue;
    const ext = path.extname(name).toLowerCase();
    const mime = ext === '.js'
      ? 'application/javascript; charset=utf-8'
      : ext === '.css'
        ? 'text/css; charset=utf-8'
        : 'application/octet-stream';
    files['/assets/' + name] = {
      body: fs.readFileSync(full, 'utf8'),
      type: mime
    };
  }
}

if (fs.existsSync(modelsDir)) {
  for (const name of fs.readdirSync(modelsDir)) {
    const full = path.join(modelsDir, name);
    if (!fs.statSync(full).isFile()) continue;
    files['/models/' + name] = {
      body: fs.readFileSync(full).toString('base64'),
      type: 'model/gltf-binary',
      encoding: 'base64'
    };
  }
}

const workerCode = `// Auto-generated Cloudflare Worker for RED SEA GAUNTLET
const ASSETS = ${JSON.stringify(files)};

function decodeBase64(b64) {
  const bin = atob(b64);
  const bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  return bytes;
}

export default {
  async fetch(request) {
    const url = new URL(request.url);
    let pathname = url.pathname;
    if (pathname === '' || pathname === '/') pathname = '/';
    const entry = ASSETS[pathname] || ASSETS['/'];
    const cacheable = pathname.startsWith('/assets/') || pathname.startsWith('/models/');
    const body = entry.encoding === 'base64' ? decodeBase64(entry.body) : entry.body;
    return new Response(body, {
      status: 200,
      headers: {
        'Content-Type': entry.type,
        'Cache-Control': cacheable
          ? 'public, max-age=31536000, immutable'
          : 'public, max-age=60'
      }
    });
  }
};
`;

const outPath = path.join(distDir, 'worker.js');
fs.writeFileSync(outPath, workerCode, 'utf8');
const kb = (Buffer.byteLength(workerCode, 'utf8') / 1024).toFixed(1);
console.log(`Built Cloudflare Worker bundle: ${outPath} (${kb} KB, ${Object.keys(files).length} routes)`);
