#!/usr/bin/env node
/**
 * Golden Parabola — End-to-End Headless Chromium WebAssembly / WebGL 2 Smoke Test
 *
 * Exercises the complete player-facing Web flow:
 *   Push Door -> Localized HUD check -> Vending Machine modal -> Mirror Settings modal
 *   (language switch + volume + skin) -> Hygiene Board & 15-Anomaly Codex modal ->
 *   9:16 Safe Frame toggle -> Rush -> Live Aiming loop with lobby actions hidden.
 * Asserts ZERO console.error, ZERO pageerror, and ZERO HTTP >= 400 responses.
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
  '.ttf': 'font/ttf',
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
      resolve({ server, port: server.address().port });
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
  if (!executablePath) throw new Error('Could not locate Chromium/Chrome executable on runner');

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
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 20000 });

  // 1. Push Door & verify resized canvas + localized drink name in HUD (not raw tap_water)
  await page.click('#btn-push-door');
  await page.waitForTimeout(350);

  const afterDoor = await page.evaluate(() => ({
    gateDisplay: getComputedStyle(document.getElementById('door-gate')).display,
    canvasW: document.getElementById('canvas').width,
    canvasH: document.getElementById('canvas').height,
    hudLeft: document.getElementById('hud-left').textContent,
    hud: window.__gpLastHud,
  }));
  console.log('[smoke] 1. After Push Door:', JSON.stringify({ ...afterDoor, hud: { beat: afterDoor.hud.beat, drink_name: afterDoor.hud.drink_name } }));
  if (afterDoor.gateDisplay !== 'none') throw new Error('#door-gate did not hide');
  if (afterDoor.canvasW < 600 || afterDoor.canvasH < 400) throw new Error(`Canvas did not resize: ${afterDoor.canvasW}x${afterDoor.canvasH}`);
  if (afterDoor.hudLeft.includes('tap_water')) throw new Error(`Raw drink ID leaked in HUD: ${afterDoor.hudLeft}`);
  if (!afterDoor.hudLeft.includes('常温矿泉水')) throw new Error(`Expected localized drink name in HUD: ${afterDoor.hudLeft}`);

  // 2. Vending Machine Modal open -> select drink -> close -> returns to Lobby (beat === 0)
  await page.click('#btn-vending');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-vending')).display === 'flex', { timeout: 5000 });
  const drinkItems = await page.locator('#vending-list .drink-item').count();
  if (drinkItems !== 5) throw new Error(`Expected 5 drinks in Vending modal, got ${drinkItems}`);
  await page.locator('#vending-list .drink-item').nth(2).click(); // Sparkling Soda (30 coins, player starts with 50)
  await page.waitForTimeout(150);
  await page.click('#btn-close-vending');
  await page.waitForFunction(() => window.__gpLastHud && window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-vending')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 2. Vending Machine open/select/close PASSED');

  // 3. Mirror Settings Modal open -> switch language en-US -> verify HUD translates -> switch skin -> back zh-CN -> close
  await page.click('#btn-mirror');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-mirror')).display === 'flex' && window.__gpLastHud.beat === 1, { timeout: 5000 });
  const holdBefore = await page.evaluate(() => window.__gpLastHud.hold_it);
  await page.waitForTimeout(300);
  const holdAfter = await page.evaluate(() => window.__gpLastHud.hold_it);
  if (Math.abs(holdAfter - holdBefore) > 0.001) throw new Error('Hold-It Tension did not pause inside Mirror Settings!');

  await page.click('.lang-btn[data-locale="en-US"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('Score'), { timeout: 5000 });
  await page.click('.skin-btn[data-skin="skin_rainbow_prism"]');
  await page.click('.lang-btn[data-locale="zh-CN"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('分数'), { timeout: 5000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-mirror')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 3. Mirror Settings (pause tension + locale + skin + close) PASSED');

  // 4. Hygiene Board & 15-Anomaly Codex Modal open -> verify 15 codex entries -> close
  await page.click('#btn-board');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-board')).display === 'flex' && window.__gpLastHud.beat === 2, { timeout: 5000 });
  const codexCards = await page.locator('#codex-grid .codex-card').count();
  if (codexCards !== 15) throw new Error(`Expected 15 anomaly entries in Codex modal, got ${codexCards}`);
  await page.click('#btn-close-board');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-board')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 4. Hygiene Board & 15-Anomaly Codex open/close PASSED');

  // 5. 9:16 Safe Frame toggle active visual state
  await page.click('#btn-portrait');
  await page.waitForFunction(() => document.getElementById('btn-portrait').classList.contains('active'), { timeout: 3000 });
  await page.click('#btn-portrait');
  await page.waitForFunction(() => !document.getElementById('btn-portrait').classList.contains('active'), { timeout: 3000 });
  console.log('[smoke] 5. 9:16 Safe Frame active highlight PASSED');

  // 6. Rush -> Aiming: verify lobby-only buttons hide and live gameplay progresses
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud && window.__gpLastHud.beat === 5, { timeout: 8000 });
  await page.waitForTimeout(450);

  const aimingState = await page.evaluate(() => ({
    beat: window.__gpLastHud.beat,
    tau: window.__gpLastHud.tau,
    score: window.__gpLastHud.score,
    vendingBtnDisplay: getComputedStyle(document.getElementById('btn-vending')).display,
    mirrorBtnDisplay: getComputedStyle(document.getElementById('btn-mirror')).display,
  }));
  console.log('[smoke] 6. Aiming state:', JSON.stringify(aimingState));
  if (aimingState.vendingBtnDisplay !== 'none' || aimingState.mirrorBtnDisplay !== 'none') {
    throw new Error('Lobby-only action buttons remained visible during Aiming!');
  }
  if (aimingState.tau >= 1.0) throw new Error('Fluid volume tau did not tick during Aiming!');

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  console.log('[smoke] ALL E2E CHECKS PASSED: Push Door -> Vending -> Mirror -> Board (15 Codex) -> Safe Frame -> Rush -> Aiming with 0 errors!');
} finally {
  if (browser) await browser.close();
  server.close();
}
