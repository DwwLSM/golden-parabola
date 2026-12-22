#!/usr/bin/env node
/**
 * Golden Parabola — Headless Chromium WebAssembly / WebGL 2 Smoke Test
 *
 * Serves the built Emscripten directory over local HTTP, boots index.html in
 * headless Chromium (SwiftShader WebGL 2), and asserts:
 *   1. Zero pageerror exceptions, zero console.error logs, zero HTTP >= 400 (incl. favicon)
 *   2. Wasm + SDL3 + WebGL 2 initialize cleanly (window.__gpReady === true & #btn-push-door enabled)
 *   3. Clicking #btn-push-door hides #door-gate, resizes #canvas beyond 300x150, and ticks live HUD
 *   4. Triggering Rush advances the C++ GameSession beat (Approach / Aiming)
 */

import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PW_CORE_PATH || 'playwright-core');

const webDir = path.resolve(process.argv[2] || 'build-web');

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'application/javascript; charset=utf-8',
  '.wasm': 'application/wasm',
  '.data': 'application/octet-stream',
  '.txt': 'text/plain; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
};

function startServer(rootDir) {
  return new Promise((resolve) => {
    const server = http.createServer((req, res) => {
      const urlPath = (req.url || '/').split('?')[0];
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
    server.listen(0, '127.0.0.1', () => {
      const addr = server.address();
      resolve({ server, port: addr.port });
    });
  });
}

function findChrome() {
  const candidates = [
    process.env.CHROME_PATH,
    '/usr/bin/google-chrome',
    '/usr/bin/google-chrome-stable',
    '/usr/bin/chromium',
    '/usr/bin/chromium-browser',
  ].filter(Boolean);
  for (const p of candidates) {
    if (fs.existsSync(p)) return p;
  }
  return undefined;
}

const { server, port } = await startServer(webDir);
const baseUrl = `http://127.0.0.1:${port}/`;
console.log(`[smoke] Serving ${webDir} at ${baseUrl}`);

let browser;
try {
  const executablePath = findChrome();
  if (!executablePath) {
    throw new Error('Could not locate Chromium/Chrome executable on runner');
  }
  console.log(`[smoke] Launching ${executablePath}`);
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
      '--autoplay-policy=no-user-gesture-required',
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

  await page.goto(baseUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });

  // Wait for Wasm + SDL3 + WebGL2 to initialize cleanly
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 20000 });

  const btnDisabled = await page.$eval('#btn-push-door', (el) => el.disabled);
  if (btnDisabled) throw new Error('#btn-push-door remained disabled after __gpReady');

  // Click the diegetic door button
  await page.click('#btn-push-door');
  await page.waitForTimeout(400);

  const stateAfterDoor = await page.evaluate(() => {
    const cv = document.getElementById('canvas');
    const gate = document.getElementById('door-gate');
    return {
      gateDisplay: getComputedStyle(gate).display,
      canvasW: cv.width,
      canvasH: cv.height,
      hud: window.__gpLastHud || null,
      lastError: window.__gpLastError || null,
    };
  });

  console.log('[smoke] State after clicking door:', JSON.stringify(stateAfterDoor));

  if (stateAfterDoor.lastError) throw new Error('Runtime error surfaced: ' + stateAfterDoor.lastError);
  if (stateAfterDoor.gateDisplay !== 'none') throw new Error('#door-gate did not hide after click');
  if (stateAfterDoor.canvasW < 600 || stateAfterDoor.canvasH < 400) {
    throw new Error(`Canvas did not resize properly: ${stateAfterDoor.canvasW}x${stateAfterDoor.canvasH}`);
  }
  if (!stateAfterDoor.hud || stateAfterDoor.hud.round !== 1) {
    throw new Error('Live HUD JSON did not sync from C++ Wasm core');
  }

  // Trigger Rush and confirm the C++ 60Hz game loop transitions Lobby -> Approach/Aiming
  await page.click('button:has-text("Rush")');
  await page.waitForTimeout(900);

  const hudAfterRush = await page.evaluate(() => window.__gpLastHud || null);
  console.log('[smoke] HUD after Rush:', JSON.stringify(hudAfterRush));
  if (!hudAfterRush || hudAfterRush.beat < 4) {
    throw new Error(`Game loop did not transition after Rush (beat=${hudAfterRush && hudAfterRush.beat})`);
  }

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  console.log('[smoke] PASSED: WebAssembly + SDL3 + WebGL2 booted, resized canvas, and ran live game loop with 0 errors!');
} finally {
  if (browser) await browser.close();
  server.close();
}
