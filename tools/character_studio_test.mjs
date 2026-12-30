#!/usr/bin/env node
/**
 * Golden Parabola — Fast Headless Chromium WebGL2 Smoke Test for Character Studio
 *
 * Default mode (~10-15s, zero screenshots):
 *   1. Loads /character/index.html, verifies Wasm/WebGL2 init, zero WebGL/HTTP/console/page errors,
 *      zero pointer lock, non-overlapping 3-pane layout, and dynamic C++ roster parity.
 *   2. Switches characters cleanly (`anime_straight_drop` -> `nocturne_cord` -> `coser_neko_idol` -> `succubus_anomaly`).
 *   3. Tweaks live shader, custom (`bandeau_top_y`), and overlap skin compression (`tightness`, `side`, `bulge_span_scale`)
 *      controls + verifies JSON preset export/import & Copy C++ output + Reset.
 *
 * Optional visual capture:
 *   Pass `--capture` (or `--capture-dir <outDir>`) to save key screenshots.
 *
 * Usage:
 *   node tools/character_studio_test.mjs [webDirOrUrl] [--capture] [--capture-dir <outDir>]
 */

import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PW_CORE_PATH || 'playwright-core');

const args = process.argv.slice(2);
let targetArg = 'build-web';
let captureEnabled = false;
let captureDir = '';
for (let i = 0; i < args.length; ++i) {
  if (args[i] === '--capture') {
    captureEnabled = true;
  } else if (args[i] === '--capture-dir' && args[i + 1]) {
    captureEnabled = true;
    captureDir = path.resolve(args[++i]);
  } else if (!args[i].startsWith('--')) {
    targetArg = args[i];
  }
}
if (captureEnabled) {
  if (!captureDir) captureDir = path.resolve('build-web/visual-frames');
  fs.mkdirSync(captureDir, { recursive: true });
}

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'application/javascript; charset=utf-8',
  '.wasm': 'application/wasm',
  '.data': 'application/octet-stream',
  '.txt': 'text/plain; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.ttf': 'font/ttf',
};

function startServer(rootDir) {
  return new Promise((resolve) => {
    const server = http.createServer((req, res) => {
      let urlPath = (req.url || '/').split('?')[0];
      if (urlPath === '/dev' || urlPath === '/dev/') urlPath = '/';
      else if (urlPath.startsWith('/dev/')) urlPath = urlPath.slice(4);
      if (urlPath === '/character' || urlPath === '/character/') urlPath = '/character/index.html';

      const rel = urlPath === '/' ? 'index.html' : urlPath.replace(/^\/+/, '');
      const fullPath = path.join(rootDir, rel);
      if (!fullPath.startsWith(rootDir) || !fs.existsSync(fullPath) || fs.statSync(fullPath).isDirectory()) {
        res.writeHead(404, { 'Content-Type': 'text/plain' });
        res.end('Not found: ' + rel);
        return;
      }
      const ext = path.extname(fullPath).toLowerCase();
      res.writeHead(200, { 'Content-Type': MIME[ext] || 'application/octet-stream' });
      fs.createReadStream(fullPath).pipe(res);
    });
    server.listen(0, '127.0.0.1', () => resolve({ server, port: server.address().port }));
  });
}

function findChrome() {
  const candidates = [
    process.env.CHROME_PATH,
    '/usr/bin/google-chrome',
    '/usr/bin/google-chrome-stable',
    '/usr/bin/chromium',
    '/usr/bin/chromium-browser',
    'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe',
  ].filter(Boolean);
  for (const p of candidates) {
    if (fs.existsSync(p)) return p;
  }
  return undefined;
}

async function waitFrames(page, count = 3) {
  await page.evaluate((n) => new Promise((resolve) => {
    let left = n;
    function step() {
      if (--left <= 0) resolve();
      else requestAnimationFrame(step);
    }
    requestAnimationFrame(step);
  }), count);
}

async function maybeCapture(page, filename) {
  if (!captureEnabled || !captureDir || !filename) return;
  const out = path.join(captureDir, filename);
  await page.screenshot({ path: out });
  console.log(`[studio-smoke] Captured -> ${out}`);
}

const isRemoteUrl = /^https?:\/\//i.test(targetArg);
let server = null;
let studioUrl = targetArg;
if (!isRemoteUrl) {
  const webDir = path.resolve(targetArg);
  const started = await startServer(webDir);
  server = started.server;
  studioUrl = `http://127.0.0.1:${started.port}/character/index.html`;
  console.log(`[studio-smoke] Serving ${webDir} -> ${studioUrl}`);
} else {
  console.log(`[studio-smoke] Testing Studio URL -> ${studioUrl}`);
}

const t0 = Date.now();
let browser;

try {
  const executablePath = findChrome();
  if (!executablePath) throw new Error('Could not locate Chromium/Chrome executable');

  browser = await chromium.launch({
    executablePath,
    headless: true,
    args: [
      '--headless=new',
      '--no-sandbox',
      '--disable-dev-shm-usage',
      '--use-gl=angle',
      '--use-angle=swiftshader',
      '--enable-webgl',
      '--enable-unsafe-swiftshader',
      '--ignore-gpu-blocklist',
    ],
  });

  const context = await browser.newContext({ viewport: { width: 1440, height: 860 } });
  const page = await context.newPage();

  const pageErrors = [];
  const consoleErrors = [];
  const badResponses = [];
  page.on('pageerror', (err) => pageErrors.push(err.stack || err.message || String(err)));
  page.on('console', (msg) => {
    if (msg.type() === 'error') consoleErrors.push(msg.text());
  });
  page.on('response', (resp) => {
    if (resp.status() >= 400) badResponses.push(`${resp.status()} ${resp.url()}`);
  });

  // 1. Load & verify WebGL2, 3-pane layout, zero pointer lock, and dynamic C++ roster parity
  await page.goto(studioUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpStudioReady === true, { timeout: 25000 });
  await waitFrames(page, 4);

  const initAudit = await page.evaluate(() => {
    const c = document.getElementById('canvas');
    const gl = c ? c.getContext('webgl2') : null;
    const glErr = gl ? gl.getError() : -1;
    const rLeft = document.getElementById('pane-roster').getBoundingClientRect();
    const rMid = document.getElementById('pane-viewport').getBoundingClientRect();
    const rRight = document.getElementById('pane-workbench').getBoundingClientRect();
    const cppRoster = JSON.parse(window.Module.ccall('gp_studio_list_characters_json', 'string', [], []));
    const domIds = Array.from(document.querySelectorAll('.roster-card')).map((el) => el.dataset.charId);
    const stats = window.gpStudio.getStats();
    return {
      glErr,
      canvasW: c ? c.width : 0,
      canvasH: c ? c.height : 0,
      pointerLocked: document.pointerLockElement !== null,
      loadingHidden: getComputedStyle(document.getElementById('studio-loading')).display === 'none',
      panesNonOverlapping: (rLeft.right <= rMid.left + 1) && (rMid.right <= rRight.left + 1),
      rosterMatch: domIds.length === cppRoster.length && cppRoster.every((e) => domIds.includes(e.id)),
      rosterCount: domIds.length,
      verts: stats.vertex_count,
      tris: stats.triangle_count,
    };
  });

  if (initAudit.glErr !== 0) throw new Error(`WebGL2 error: ${initAudit.glErr}`);
  if (!initAudit.loadingHidden) throw new Error('Studio loading overlay stayed visible');
  if (initAudit.pointerLocked) throw new Error('Pointer lock must never activate in Character Studio');
  if (!initAudit.panesNonOverlapping) throw new Error('3-pane layout overlap detected');
  if (!initAudit.rosterMatch || initAudit.rosterCount < 10) throw new Error('Roster DOM/C++ mismatch');
  if (initAudit.verts < 5000 || initAudit.tris < 10000) throw new Error('Initial mesh stats unexpectedly low');
  await maybeCapture(page, 'studio_01_init.png');

  // 2. Switch characters & verify controls (shader, custom, overlap skin compression, JSON/C++ export)
  const switchAndCheck = async (charId) => {
    const st = await page.evaluate((id) => window.gpStudio.selectCharacter(id), charId);
    await waitFrames(page, 2);
    if (!st || st.character_id !== charId || st.vertex_count < 4000) {
      throw new Error(`Character switch to ${charId} failed: ${JSON.stringify(st)}`);
    }
    return st;
  };

  await switchAndCheck('nocturne_cord');
  await maybeCapture(page, 'studio_02_vespera.png');

  // Tweak shader (0 SDF rebuild), custom bandeau_top_y, and overlap compression (tightness + side + bulge_span_scale)
  const controlAudit = await page.evaluate(() => {
    const rc0 = window.gpStudio.getStats().rebuild_count;
    window.gpStudio.setShader({ outline_width_mm: 2.1 });
    const rcAfterShader = window.gpStudio.getStats().rebuild_count;

    window.gpStudio.setCustom({ bandeau_top_y: 1.255 });
    window.gpStudio.setCompression({
      enabled: true,
      global_strength: 1.25,
      bands: {
        bandeau_top: { enabled: true, tightness: 1.50, side: 'above', bulge_span_scale: 1.85 },
        thigh_garter_cords: { enabled: true, tightness: 0.0, side: 'both', bulge_span_scale: 1.0 },
      },
    });
    const comp = window.gpStudio.getCompression();
    const diff = window.gpStudio.getDiff();
    const cppText = window.gpStudio.exportCpp();
    const jsonText = window.gpStudio.exportJson();
    window.gpStudio.resetCompression();
    const compReset = window.gpStudio.getCompression();
    window.gpStudio.importJson(jsonText);
    const compReimported = window.gpStudio.getCompression();
    return {
      shaderZeroRebake: rcAfterShader === rc0,
      bandeauTight: comp.bands.bandeau_top.tightness,
      bandeauSide: comp.bands.bandeau_top.side,
      bandeauRange: comp.bands.bandeau_top.bulge_span_scale,
      thighZero: comp.bands.thigh_garter_cords.tightness,
      hasDiff: 'compression.bandeau_top' in diff && 'bandeau_top_y' in diff,
      hasCpp: cppText.includes('CompressionBandOverride') && cppText.includes('SquishSide::AboveOnly'),
      resetOk: Math.abs(compReset.bands.bandeau_top.tightness - 1.0) < 1e-4,
      importOk: Math.abs(compReimported.bands.bandeau_top.tightness - 1.50) < 1e-4 &&
                Math.abs(compReimported.bands.bandeau_top.bulge_span_scale - 1.85) < 1e-4,
    };
  });

  if (!controlAudit.shaderZeroRebake || !controlAudit.hasDiff || !controlAudit.hasCpp ||
      !controlAudit.resetOk || !controlAudit.importOk ||
      Math.abs(controlAudit.bandeauTight - 1.50) > 1e-4 || controlAudit.bandeauSide !== 'above' ||
      Math.abs(controlAudit.bandeauRange - 1.85) > 1e-4 || Math.abs(controlAudit.thighZero) > 1e-4) {
    throw new Error('Studio control/compression audit failed: ' + JSON.stringify(controlAudit));
  }

  await switchAndCheck('coser_neko_idol');
  await switchAndCheck('succubus_anomaly');
  await maybeCapture(page, 'studio_03_lilith.png');

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  const sec = ((Date.now() - t0) / 1000).toFixed(1);
  console.log(`[studio-smoke] FAST CHARACTER STUDIO SMOKE TEST PASSED in ${sec}s (0 console/page/HTTP/WebGL errors).`);
} finally {
  if (browser) await browser.close();
  if (server) server.close();
}
