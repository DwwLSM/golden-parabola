#!/usr/bin/env node
/**
 * Golden Parabola — End-to-End Headless Chromium WebAssembly / WebGL 2 Smoke & Visual Craft Test
 *
 * Exercises:
 *   1. Push Door -> Canvas resize + localized HUD (zero raw IDs).
 *   2. Lobby Modals (Vending / Mirror / Hygiene Board) -> Pointer Lock unconditional release & clickable buttons.
 *   3. 9:16 Safe Frame active toggle.
 *   4. Round 1 Aiming -> Active aiming into SilentSide (zone 1), WaterPit (zone 2), and
 *      Acoustic Masking BonusRing (zone 4), optionally capturing rendered PNG frames via --capture-dir.
 *   5. Full Round completion -> FinalDrop -> Exit mini-games -> ExhibitionSummary (beat 10) ->
 *      assert document.pointerLockElement === null & C++ pointer_locked === false & #btn-card-next clickable.
 *   6. Round 2 Aiming -> Bidirectional pointer-lock pause/resume sync -> FloorOut until CringeEnding (beat 11) ->
 *      assert document.pointerLockElement === null & C++ pointer_locked === false & #btn-cringe-retry clickable.
 *   7. Asserts ZERO console.error, ZERO pageerror, and ZERO HTTP >= 400 responses.
 *
 * Usage:
 *   node tools/web_smoke_test.mjs <webDirOrUrl> [--capture-dir <outDir>]
 */

import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { chromium } = require(process.env.PW_CORE_PATH || 'playwright-core');

const args = process.argv.slice(2);
let targetArg = 'build-web';
let captureDir = '';
for (let i = 0; i < args.length; ++i) {
  if (args[i] === '--capture-dir' && args[i + 1]) {
    captureDir = path.resolve(args[++i]);
  } else if (!args[i].startsWith('--')) {
    targetArg = args[i];
  }
}

if (captureDir) {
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
    'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe',
  ].filter(Boolean);
  for (const p of candidates) {
    if (fs.existsSync(p)) return p;
  }
  return undefined;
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

const testUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=88421&drink=tap_water';

// Smooth mouse-drag aim controller (works seamlessly whether pointer lock is active or unlocked)
async function steerAimTo(page, targetYaw, targetPitch, maxIters = 8) {
  const sens = 0.0022;
  for (let it = 0; it < maxIters; ++it) {
    const cur = await page.evaluate(() => ({
      beat: window.__gpLastHud?.beat ?? -1,
      yaw: window.__gpLastHud?.aim_yaw ?? 0,
      pitch: window.__gpLastHud?.aim_pitch ?? 0,
      dark: window.__gpLastHud?.dark ?? false,
    }));
    if (cur.beat !== 5) return cur;
    if (cur.dark) {
      await page.keyboard.press('Space');
    }
    const dyaw = targetYaw - cur.yaw;
    const dpitch = targetPitch - cur.pitch;
    if (Math.abs(dyaw) < 0.025 && Math.abs(dpitch) < 0.025) break;

    const dx = Math.max(-220, Math.min(220, dyaw / sens));
    const dy = Math.max(-220, Math.min(220, -dpitch / sens));
    await page.mouse.move(640, 360);
    await page.mouse.down({ button: 'left' });
    await page.mouse.move(640 + dx, 360 + dy, { steps: 4 });
    await page.mouse.up({ button: 'left' });
    await page.waitForTimeout(45);
  }
  return page.evaluate(() => ({
    beat: window.__gpLastHud?.beat ?? -1,
    yaw: window.__gpLastHud?.aim_yaw ?? 0,
    pitch: window.__gpLastHud?.aim_pitch ?? 0,
    hit_zone: window.__gpLastHud?.hit_zone ?? 0,
    mask_phase: window.__gpLastHud?.mask_phase ?? 0,
  }));
}

async function assertPointerUnlocked(page, label) {
  const state = await page.evaluate(() => ({
    domLock: document.pointerLockElement !== null,
    cppLock: Boolean(window.__gpLastHud && window.__gpLastHud.pointer_locked),
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  if (state.domLock || state.cppLock) {
    throw new Error(`[${label}] Pointer lock remained active! domLock=${state.domLock}, cppLock=${state.cppLock}, beat=${state.beat}`);
  }
}

async function maybeCapture(page, filename) {
  if (!captureDir) return;
  const outPath = path.join(captureDir, filename);
  await page.screenshot({ path: outPath });
  console.log(`[smoke] Captured visual craft frame -> ${outPath}`);
}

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

  await page.goto(testUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });

  // 1. Push Door & verify resized canvas + localized drink name in HUD
  await page.click('#btn-push-door');
  await page.waitForTimeout(350);

  const afterDoor = await page.evaluate(() => ({
    gateDisplay: getComputedStyle(document.getElementById('door-gate')).display,
    canvasW: document.getElementById('canvas').width,
    canvasH: document.getElementById('canvas').height,
    hudLeft: document.getElementById('hud-left').textContent,
    hud: window.__gpLastHud,
  }));
  console.log('[smoke] 1. After Push Door:', JSON.stringify({
    gateDisplay: afterDoor.gateDisplay,
    canvas: `${afterDoor.canvasW}x${afterDoor.canvasH}`,
    beat: afterDoor.hud.beat,
    drink_name: afterDoor.hud.drink_name,
  }));
  if (afterDoor.gateDisplay !== 'none') throw new Error('#door-gate did not hide');
  if (afterDoor.canvasW < 600 || afterDoor.canvasH < 400) throw new Error(`Canvas did not resize: ${afterDoor.canvasW}x${afterDoor.canvasH}`);
  if (afterDoor.hudLeft.includes('tap_water')) throw new Error(`Raw drink ID leaked in HUD: ${afterDoor.hudLeft}`);
  if (!afterDoor.hudLeft.includes('常温矿泉水')) throw new Error(`Expected localized drink name in HUD: ${afterDoor.hudLeft}`);

  // 2. Lobby Modals: verify pointer lock releases unconditionally & modal buttons remain clickable
  await page.click('#canvas', { position: { x: 640, y: 360 } });
  await page.waitForTimeout(100);
  await page.click('#btn-vending');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-vending')).display === 'flex', { timeout: 5000 });
  await assertPointerUnlocked(page, 'VendingMachine');
  const drinkItems = await page.locator('#vending-list .drink-item').count();
  if (drinkItems !== 5) throw new Error(`Expected 5 drinks in Vending modal, got ${drinkItems}`);
  await page.locator('#vending-list .drink-item').nth(0).click(); // Keep tap_water for crisp baseline visuals
  await page.waitForTimeout(120);
  await page.click('#btn-close-vending');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-vending')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 2. Vending Machine open/unlock/select/close PASSED');

  await page.click('#btn-mirror');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-mirror')).display === 'flex' && window.__gpLastHud.beat === 1, { timeout: 5000 });
  await assertPointerUnlocked(page, 'MirrorSettings');
  const holdBefore = await page.evaluate(() => window.__gpLastHud.hold_it);
  await page.waitForTimeout(260);
  const holdAfter = await page.evaluate(() => window.__gpLastHud.hold_it);
  if (Math.abs(holdAfter - holdBefore) > 0.001) throw new Error('Hold-It Tension did not pause inside Mirror Settings!');
  await page.click('.lang-btn[data-locale="en-US"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('Score'), { timeout: 5000 });
  await page.click('.skin-btn[data-skin="skin_amber_gold"]');
  await page.click('.lang-btn[data-locale="zh-CN"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('分数'), { timeout: 5000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-mirror')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 3. Mirror Settings open/unlock/pause-tension/locale/skin/close PASSED');

  await page.click('#btn-board');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-board')).display === 'flex' && window.__gpLastHud.beat === 2, { timeout: 5000 });
  await assertPointerUnlocked(page, 'HygieneBoard');
  const codexCards = await page.locator('#codex-grid .codex-card').count();
  if (codexCards !== 15) throw new Error(`Expected 15 anomaly entries in Codex modal, got ${codexCards}`);
  await page.click('#btn-close-board');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-board')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 4. Hygiene Board & 15-Anomaly Codex open/unlock/close PASSED');

  // 3. 9:16 Safe Frame active highlight
  await page.click('#btn-portrait');
  await page.waitForFunction(() => document.getElementById('btn-portrait').classList.contains('active'), { timeout: 3000 });
  await page.click('#btn-portrait');
  await page.waitForFunction(() => !document.getElementById('btn-portrait').classList.contains('active'), { timeout: 3000 });
  console.log('[smoke] 5. 9:16 Safe Frame active highlight PASSED');

  // 4. Round 1: Rush -> Aiming -> Capture SilentSide, WaterPit, BonusRing -> Finish to ExhibitionSummary!
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud && window.__gpLastHud.beat === 5, { timeout: 10000 });
  await page.waitForTimeout(250);

  const aimingInit = await page.evaluate(() => ({
    beat: window.__gpLastHud.beat,
    vendingBtnDisplay: getComputedStyle(document.getElementById('btn-vending')).display,
    mirrorBtnDisplay: getComputedStyle(document.getElementById('btn-mirror')).display,
  }));
  if (aimingInit.vendingBtnDisplay !== 'none' || aimingInit.mirrorBtnDisplay !== 'none') {
    throw new Error('Lobby-only action buttons remained visible during Aiming!');
  }

  // Speed up round duration slightly using real mouse wheel throttle (max 1.25x)
  await page.mouse.move(640, 360);
  for (let i = 0; i < 6; ++i) await page.mouse.wheel(0, -120);

  // 4a. Aim at curved porcelain flank -> SilentSide (zone 1)
  const silentRes = await steerAimTo(page, 0.24, 0.04);
  await page.waitForTimeout(260);
  const silentCheck = await page.evaluate(() => ({
    hit_zone: window.__gpLastHud?.hit_zone,
    raw_db: window.__gpLastHud?.raw_db,
    pen_db: window.__gpLastHud?.pen_db,
  }));
  console.log('[smoke] 6a. SilentSide aim:', JSON.stringify({ ...silentRes, ...silentCheck }));
  if (silentCheck.hit_zone !== 1) throw new Error(`Expected SilentSide (hit_zone=1), got ${silentCheck.hit_zone}`);
  await maybeCapture(page, '01_silent_side.png');

  // 4b. Aim down into center pool -> WaterPit (zone 2) before first masking window
  const pitRes = await steerAimTo(page, 0.0, -0.45);
  await page.waitForTimeout(260);
  const pitCheck = await page.evaluate(() => ({
    hit_zone: window.__gpLastHud?.hit_zone,
    mask_phase: window.__gpLastHud?.mask_phase,
    raw_db: window.__gpLastHud?.raw_db,
  }));
  console.log('[smoke] 6b. WaterPit aim:', JSON.stringify({ ...pitRes, ...pitCheck }));
  if (pitCheck.hit_zone !== 2 && pitCheck.hit_zone !== 4) {
    throw new Error(`Expected WaterPit (2) or BonusRing (4), got ${pitCheck.hit_zone}`);
  }
  await maybeCapture(page, '02_water_pit.png');

  // Return to SilentSide while waiting for Acoustic Masking Active window (mask_phase === 2)
  await steerAimTo(page, 0.24, 0.05);
  let capturedBonus = (pitCheck.hit_zone === 4);
  const roundStartMs = Date.now();
  while (Date.now() - roundStartMs < 42000) {
    const hud = await page.evaluate(() => ({
      beat: window.__gpLastHud?.beat ?? -1,
      tau: window.__gpLastHud?.tau ?? 1,
      mask_phase: window.__gpLastHud?.mask_phase ?? 0,
      hit_zone: window.__gpLastHud?.hit_zone ?? 0,
      dark: window.__gpLastHud?.dark ?? false,
      boss_qte: window.__gpLastHud?.boss_qte ?? false,
      door_push: window.__gpLastHud?.door_push ?? true,
      card_ready: window.__gpLastHud?.card_ready ?? false,
    }));

    if (hud.beat === 5) {
      if (hud.dark || hud.boss_qte) await page.keyboard.press('Space');
      if (!capturedBonus && hud.mask_phase === 2) {
        const bonusPitch = -0.44 + (1.0 - hud.tau) * 0.12;
        await steerAimTo(page, 0.0, bonusPitch, 6);
        await page.waitForTimeout(260);
        const bc = await page.evaluate(() => ({
          hit_zone: window.__gpLastHud?.hit_zone,
          mask_phase: window.__gpLastHud?.mask_phase,
          score: window.__gpLastHud?.score,
        }));
        console.log('[smoke] 6c. Acoustic Masking BonusRing aim:', JSON.stringify(bc));
        if (bc.hit_zone === 4) {
          await maybeCapture(page, '03_bonus_ring.png');
          capturedBonus = true;
        }
        await steerAimTo(page, 0.24, 0.04 + (1.0 - hud.tau) * 0.24, 5);
      } else {
        // Gently track tau decay along SilentSide so Round 1 finishes cleanly to ExhibitionSummary
        const safePitch = 0.03 + (1.0 - hud.tau) * 0.26;
        await steerAimTo(page, 0.24, safePitch, 2);
      }
      await page.waitForTimeout(160);
    } else if (hud.beat === 6) {
      // FinalDrop
      await page.waitForTimeout(480);
      await page.keyboard.press('Space');
      await page.waitForTimeout(120);
    } else if (hud.beat === 7) {
      // ExitFaucet
      await page.keyboard.press('Space');
      await page.waitForTimeout(140);
    } else if (hud.beat === 8) {
      // ExitStealthWash
      await page.keyboard.press('Space');
      await page.waitForTimeout(200);
    } else if (hud.beat === 9) {
      // ExitDoor
      if (hud.door_push) {
        await page.keyboard.press('Space');
      } else {
        await page.mouse.click(640, 360, { button: 'right' });
      }
      await page.waitForTimeout(180);
    } else if (hud.beat === 10 && hud.card_ready) {
      break;
    } else if (hud.beat === 11) {
      throw new Error('Unexpected CringeEnding during Round 1 clean completion run!');
    } else {
      await page.waitForTimeout(120);
    }
  }

  if (!capturedBonus) {
    throw new Error('Did not observe and capture Acoustic Masking BonusRing (hit_zone === 4) during Round 1!');
  }

  // 5. Verify ExhibitionSummary (beat 10) unconditionally releases pointer lock & button clicks work!
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 10 && getComputedStyle(document.getElementById('modal-card')).display === 'flex',
    { timeout: 6000 }
  );
  await assertPointerUnlocked(page, 'ExhibitionSummary');
  await page.click('#btn-card-next');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.round === 2, { timeout: 6000 });
  console.log('[smoke] 7. ExhibitionSummary pointer-lock release & #btn-card-next click PASSED');

  // 6. Round 2: Rush -> Aiming -> Force CringeEnding (beat 11) -> Verify pointer lock release & retry button!
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5 && window.__gpLastHud?.round === 2, { timeout: 10000 });
  await page.waitForTimeout(200);

  // Test Pause/Resume bidirectional pointer-lock sync in Aiming via open_pause -> resume
  await page.evaluate(() => window.gpCall && window.gpCall('gp_web_open_pause'));
  await page.waitForFunction(
    () => (window.__gpLastHud?.beat === 12 || window.__gpLastHud?.beat === 13) &&
          getComputedStyle(document.getElementById('modal-pause')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'PausedMenu');
  await page.click('#modal-pause .btn-gold');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 5000 });
  console.log('[smoke] 8. Pause/Resume pointer-lock sync PASSED');

  // Now steer sharply down/sideways onto the floor (FloorOut) + step back (KeyS) to trigger real CringeEnding!
  await page.keyboard.down('KeyS');
  const cringeStartMs = Date.now();
  while (Date.now() - cringeStartMs < 15000) {
    const b = await page.evaluate(() => window.__gpLastHud?.beat ?? -1);
    if (b === 11) break;
    if (b === 5) {
      await steerAimTo(page, 0.74, -0.78, 3);
    }
    await page.waitForTimeout(160);
  }
  await page.keyboard.up('KeyS');

  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 11 && getComputedStyle(document.getElementById('modal-cringe')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'CringeEnding');
  await maybeCapture(page, '04_cringe_modal.png');
  await page.click('#btn-cringe-retry');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.round === 3, { timeout: 6000 });
  console.log('[smoke] 9. CringeEnding (beat 11) pointer-lock release & #btn-cringe-retry click PASSED');

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  console.log('[smoke] ALL v0.1.2 E2E & POINTER-LOCK CHECKS PASSED WITH 0 ERRORS!');
} finally {
  if (browser) await browser.close();
  if (server) server.close();
}
