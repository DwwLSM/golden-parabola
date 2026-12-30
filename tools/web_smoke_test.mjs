#!/usr/bin/env node
/**
 * Golden Parabola — Fast Headless Chromium WebAssembly / WebGL 2 Smoke Test
 *
 * Default mode (~10-15s, zero screenshots):
 *   1. Loads index.html, verifies Wasm/WebGL2 init & zero WebGL/HTTP/console/page errors.
 *   2. Enters Lobby via Push Door, checks clean diegetic HUD & Mirror modal open/close.
 *   3. Switches venues (90s School, Comic-Con, Urban Circuit) cleanly.
 *   4. Opens In-Game Dev Console (F10), runs live commands (`help`, `anomaly 0.70`, `anomaly auto`), and closes.
 *
 * Optional visual capture:
 *   Pass `--capture` (or `--capture-dir <outDir>`) to save key screenshots.
 *
 * Usage:
 *   node tools/web_smoke_test.mjs [webDirOrUrl] [--capture] [--capture-dir <outDir>]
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
      const urlPath = (req.url || '/').split('?')[0];
      let stripped = urlPath;
      if (stripped === '/dev' || stripped === '/dev/') stripped = '/';
      else if (stripped.startsWith('/dev/')) stripped = stripped.slice(4);
      const rel = stripped === '/' ? 'index.html' : stripped.replace(/^\/+/, '');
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

async function waitFrames(page, n = 3) {
  await page.evaluate((count) => new Promise((resolve) => {
    let left = count;
    function step() {
      if (--left <= 0) resolve();
      else requestAnimationFrame(step);
    }
    requestAnimationFrame(step);
  }), n);
}

async function maybeCapture(page, filename) {
  if (!captureEnabled || !captureDir || !filename) return;
  const outPath = path.join(captureDir, filename);
  await page.screenshot({ path: outPath });
  console.log(`[smoke] Captured -> ${outPath}`);
}

const isRemoteUrl = /^https?:\/\//i.test(targetArg);
let server = null;
let baseUrl = targetArg;
if (!isRemoteUrl) {
  const webDir = path.resolve(targetArg);
  const started = await startServer(webDir);
  server = started.server;
  baseUrl = `http://127.0.0.1:${started.port}/`;
  console.log(`[smoke] Serving ${webDir} at ${baseUrl}`);
} else {
  console.log(`[smoke] Testing URL directly: ${baseUrl}`);
}

const testUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=7&drink=tap_water';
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

  const context = await browser.newContext({ viewport: { width: 1280, height: 720 } });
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

  // 1. Load & wait for Wasm/WebGL2 initialization
  await page.goto(testUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(
    () => {
      const btn = document.getElementById('btn-push-door');
      if (!btn || btn.disabled) return false;
      try { return Boolean(window.Module && window.Module._gp_web_is_ready && window.Module._gp_web_is_ready() === 1); }
      catch (_) { return false; }
    },
    { timeout: 25000 }
  );

  // 2. Push Door into Lobby & verify clean diegetic HUD + WebGL2 health
  await page.click('#btn-push-door');
  await page.waitForFunction(() => window.__gpLastHud && window.__gpLastHud.beat === 0, { timeout: 10000 });
  await waitFrames(page, 3);

  const hudAudit = await page.evaluate(() => {
    const c = document.getElementById('canvas');
    const gl = c ? c.getContext('webgl2') : null;
    const glErr = gl ? gl.getError() : -1;
    const actionIds = Array.from(document.querySelectorAll('#hud-actions button')).map((b) => b.id);
    const removedAbsent = ['#btn-door', '#btn-piano', '#btn-tissue', '#btn-portrait']
      .every((sel) => document.querySelector(sel) === null);
    return {
      glErr,
      canvasW: c ? c.width : 0,
      canvasH: c ? c.height : 0,
      actionIds,
      removedAbsent,
      beat: window.__gpLastHud?.beat ?? -1,
    };
  });
  if (hudAudit.glErr !== 0) throw new Error(`WebGL2 error: ${hudAudit.glErr}`);
  if (hudAudit.canvasW < 600 || hudAudit.canvasH < 400) throw new Error(`Unexpected canvas size: ${hudAudit.canvasW}x${hudAudit.canvasH}`);
  if (!hudAudit.removedAbsent) throw new Error('Removed legacy HUD button found in DOM!');
  await maybeCapture(page, 'smoke_01_lobby.png');

  // 3. Open & close Mirror Settings modal (verifying pointer-lock free state)
  await page.evaluate(() => window.Module._gp_web_interact_mirror());
  await page.waitForFunction(() => window.__gpLastHud && window.__gpLastHud.beat === 1, { timeout: 5000 });
  await page.evaluate(() => window.Module._gp_web_close_modal());
  await page.waitForFunction(() => window.__gpLastHud && window.__gpLastHud.beat === 0, { timeout: 5000 });

  // 4. Switch scenes/venues cleanly (School -> Comic-Con -> Urban Circuit)
  const switchTheme = async (themeId, expectedVenue) => {
    await page.evaluate((t) => {
      if (window.Module._gp_web_force_venue_edition) window.Module._gp_web_force_venue_edition(0);
      window.Module.ccall('gp_web_set_theme', null, ['string'], [t]);
    }, themeId);
    await page.waitForFunction(
      (exp) => window.__gpLastHud && window.__gpLastHud.exterior_venue === exp,
      expectedVenue,
      { timeout: 10000 }
    );
    await waitFrames(page, 2);
  };
  await switchTheme('retro_school_90s_v1', 'school_90s');
  await switchTheme('comic_con_v1', 'comic_con');
  await switchTheme('urban_circuit_v1', 'urban_circuit');
  await maybeCapture(page, 'smoke_02_urban_circuit.png');

  const urbanState = await page.evaluate(() => ({
    venue: window.__gpLastHud?.exterior_venue,
    car: Boolean(window.__gpLastHud?.car_present),
    anom: window.__gpLastHud?.anomaly_level ?? -1,
  }));
  if (urbanState.venue !== 'urban_circuit' || !urbanState.car || Math.abs(urbanState.anom) > 1e-4) {
    throw new Error('Urban Circuit state check failed: ' + JSON.stringify(urbanState));
  }

  // 5. Open In-Game Dev Console (F10), run live commands, and close cleanly
  await page.keyboard.press('F10');
  await waitFrames(page, 2);
  const devCheck = await page.evaluate(() => {
    const p = document.getElementById('dev-console-panel');
    const isOpen = Boolean(p && p.classList.contains('open'));
    const rHelp = window.__gpDevConsole.exec('help');
    const rAnom = window.__gpDevConsole.exec('anomaly 0.70');
    const hud = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
    const rAuto = window.__gpDevConsole.exec('anomaly auto');
    return { isOpen, rHelp, rAnom, rAuto, anom: hud.anomaly_level };
  });
  if (!devCheck.isOpen || !devCheck.rHelp.ok || !devCheck.rAnom.ok || !devCheck.rAuto.ok || Math.abs(devCheck.anom - 0.70) > 0.02) {
    throw new Error('Dev Console smoke check failed: ' + JSON.stringify(devCheck));
  }
  await maybeCapture(page, 'smoke_03_dev_console.png');
  await page.keyboard.press('F10');
  await waitFrames(page, 2);
  const closedOk = await page.evaluate(() => {
    const p = document.getElementById('dev-console-panel');
    return Boolean(p && !p.classList.contains('open'));
  });
  if (!closedOk) throw new Error('Dev Console failed to close on F10');

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  const sec = ((Date.now() - t0) / 1000).toFixed(1);
  console.log(`[smoke] FAST WEB SMOKE TEST PASSED in ${sec}s (0 console/page/HTTP/WebGL errors).`);
} finally {
  if (browser) await browser.close();
  if (server) server.close();
}
