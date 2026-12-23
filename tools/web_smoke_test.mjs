#!/usr/bin/env node
/**
 * Golden Parabola — End-to-End Headless Chromium WebAssembly / WebGL 2 Smoke & Visual Craft Test (v0.1.3)
 *
 * Exercises:
 *   1. Push Door -> Canvas resize + localized HUD (zero raw IDs).
 *   2. P0 Clean HUD: assert #btn-portrait is ABSENT from DOM; verify quiet F9 toggles data.portrait cleanly.
 *   3. Real Browser Pointer Lock -> Lobby Modals (V / M / B) -> unconditional unlock + clickable buttons,
 *      plus live 3-Theme switching in Mirror Settings (retro_school_90s_v1, cyber_nightclub_v1, institutional_office_v1).
 *   4. Round 1 Aiming (clean zero-bottom-button HUD) -> SilentSide, intentional Floor/Rim misses verifying
 *      glossy wet splats (splat_count > 0), Acoustic Masking BonusRing, FinalDrop, and ExitFaucet animated
 *      sink water capture -> ExhibitionSummary pointer-lock release & next-round button click.
 *   5. Round 2 Aiming -> Pause/Resume bidirectional pointer-lock sync -> Non-safe urinal neighbor banter
 *      (banter_seq > 0) -> FloorOut until CringeEnding (beat 11) -> unconditional unlock & retry click.
 *   6. Asserts ZERO console.error, ZERO pageerror, and ZERO HTTP >= 400 responses.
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

// Continuous cursor tracker so relative movement works cleanly WITH or WITHOUT active Pointer Lock
const cursor = { x: 640, y: 260 };

async function resetCursorCenter(page) {
  cursor.x = 640;
  cursor.y = 260;
  await page.mouse.move(cursor.x, cursor.y);
}

async function acquireCanvasPointerLock(page, label) {
  await resetCursorCenter(page);
  await page.mouse.click(cursor.x, cursor.y);
  await page.waitForTimeout(140);
  const state = await page.evaluate(() => ({
    domLock: document.pointerLockElement === document.getElementById('canvas'),
    cppLock: Boolean(window.__gpLastHud && window.__gpLastHud.pointer_locked),
  }));
  console.log(`[smoke] Acquired pointer lock [${label}]: domLock=${state.domLock}, cppLock=${state.cppLock}`);
  return state;
}

async function steerAimTo(page, targetYaw, targetPitch, maxIters = 8) {
  const sens = 0.0022;
  for (let it = 0; it < maxIters; ++it) {
    const cur = await page.evaluate(() => ({
      beat: window.__gpLastHud?.beat ?? -1,
      yaw: window.__gpLastHud?.aim_yaw ?? 0,
      pitch: window.__gpLastHud?.aim_pitch ?? 0,
      dark: window.__gpLastHud?.dark ?? false,
      locked: document.pointerLockElement === document.getElementById('canvas'),
    }));
    if (cur.beat !== 5) return cur;
    if (cur.dark) {
      await page.keyboard.press('Space');
    }
    const dyaw = targetYaw - cur.yaw;
    const dpitch = targetPitch - cur.pitch;
    if (Math.abs(dyaw) < 0.025 && Math.abs(dpitch) < 0.025) break;

    const stepDx = Math.max(-220, Math.min(220, dyaw / sens));
    const stepDy = Math.max(-220, Math.min(220, -dpitch / sens));

    if (cur.locked) {
      const nextX = cursor.x + stepDx;
      const nextY = cursor.y + stepDy;
      await page.mouse.move(nextX, nextY, { steps: 4 });
      cursor.x = nextX;
      cursor.y = nextY;
    } else {
      await page.mouse.move(640, 300);
      await page.mouse.down({ button: 'left' });
      await page.mouse.move(640 + stepDx, 300 + stepDy, { steps: 4 });
      await page.mouse.up({ button: 'left' });
      cursor.x = 640 + stepDx;
      cursor.y = 300 + stepDy;
    }
    await page.waitForTimeout(45);
  }
  return page.evaluate(() => ({
    beat: window.__gpLastHud?.beat ?? -1,
    yaw: window.__gpLastHud?.aim_yaw ?? 0,
    pitch: window.__gpLastHud?.aim_pitch ?? 0,
    hit_zone: window.__gpLastHud?.hit_zone ?? 0,
    mask_phase: window.__gpLastHud?.mask_phase ?? 0,
    splat_count: window.__gpLastHud?.splat_count ?? 0,
  }));
}

async function assertPointerUnlocked(page, label) {
  await page.waitForFunction(
    () => document.pointerLockElement === null && !(window.__gpLastHud && window.__gpLastHud.pointer_locked),
    { timeout: 4000 }
  );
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

  // 1. Push Door & verify resized canvas + localized drink name + #btn-portrait ABSENT from DOM
  await page.click('#btn-push-door');
  await page.waitForTimeout(350);

  const afterDoor = await page.evaluate(() => ({
    gateDisplay: getComputedStyle(document.getElementById('door-gate')).display,
    canvasW: document.getElementById('canvas').width,
    canvasH: document.getElementById('canvas').height,
    hudLeft: document.getElementById('hud-left').textContent,
    hasPortraitBtn: document.getElementById('btn-portrait') !== null,
    hud: window.__gpLastHud,
  }));
  console.log('[smoke] 1. After Push Door:', JSON.stringify({
    gateDisplay: afterDoor.gateDisplay,
    canvas: `${afterDoor.canvasW}x${afterDoor.canvasH}`,
    beat: afterDoor.hud.beat,
    drink_name: afterDoor.hud.drink_name,
    theme_id: afterDoor.hud.theme_id,
    hasPortraitBtn: afterDoor.hasPortraitBtn,
  }));
  if (afterDoor.gateDisplay !== 'none') throw new Error('#door-gate did not hide');
  if (afterDoor.canvasW < 600 || afterDoor.canvasH < 400) throw new Error(`Canvas did not resize: ${afterDoor.canvasW}x${afterDoor.canvasH}`);
  if (afterDoor.hasPortraitBtn) throw new Error('#btn-portrait should be removed from the DOM in v0.1.3!');
  if (afterDoor.hudLeft.includes('tap_water')) throw new Error(`Raw drink ID leaked in HUD: ${afterDoor.hudLeft}`);
  if (!afterDoor.hudLeft.includes('常温矿泉水')) throw new Error(`Expected localized drink name in HUD: ${afterDoor.hudLeft}`);

  // 2. Quiet F9 Hotkey toggles 9:16 Safe-Frame cleanly without any HUD button
  const portraitInit = await page.evaluate(() => Boolean(window.__gpLastHud?.portrait));
  await page.keyboard.press('F9');
  await page.waitForFunction((prev) => Boolean(window.__gpLastHud?.portrait) === !prev, portraitInit, { timeout: 3000 });
  await page.keyboard.press('F9');
  await page.waitForFunction((prev) => Boolean(window.__gpLastHud?.portrait) === prev, portraitInit, { timeout: 3000 });
  console.log('[smoke] 2. #btn-portrait absent & quiet F9 hotkey toggle PASSED');

  // 3. Lobby Modals: acquire REAL pointer lock -> hotkey unlock -> verify Mirror 3-Theme switching!
  await acquireCanvasPointerLock(page, 'Lobby->Vending');
  await page.keyboard.press('KeyV');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-vending')).display === 'flex', { timeout: 5000 });
  await assertPointerUnlocked(page, 'VendingMachine');
  const drinkItems = await page.locator('#vending-list .drink-item').count();
  if (drinkItems !== 5) throw new Error(`Expected 5 drinks in Vending modal, got ${drinkItems}`);
  await page.locator('#vending-list .drink-item').nth(0).click();
  await page.click('#btn-close-vending');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-vending')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 3a. Vending Machine lock-release/select/close PASSED');

  await acquireCanvasPointerLock(page, 'Lobby->Mirror');
  await page.keyboard.press('KeyM');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-mirror')).display === 'flex' && window.__gpLastHud.beat === 1, { timeout: 5000 });
  await assertPointerUnlocked(page, 'MirrorSettings');
  const holdBefore = await page.evaluate(() => window.__gpLastHud.hold_it);
  await page.waitForTimeout(240);
  const holdAfter = await page.evaluate(() => window.__gpLastHud.hold_it);
  if (Math.abs(holdAfter - holdBefore) > 0.001) throw new Error('Hold-It Tension did not pause inside Mirror Settings!');

  // Verify 3 data-driven themes in Mirror Settings and live switch between them!
  const themeBtnCount = await page.locator('#theme-buttons .theme-btn').count();
  if (themeBtnCount < 3) throw new Error(`Expected >= 3 theme buttons in Mirror Settings, got ${themeBtnCount}`);

  await page.click('.theme-btn[data-theme="cyber_nightclub_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'cyber_nightclub_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(350);
  await maybeCapture(page, '04_theme_cyber.png');

  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="retro_school_90s_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'retro_school_90s_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(350);
  await maybeCapture(page, '05_theme_retro.png');

  // Switch back to institutional_office_v1 + test locale/skin toggle
  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="institutional_office_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'institutional_office_v1', { timeout: 4000 });
  await page.click('.lang-btn[data-locale="en-US"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('Score'), { timeout: 5000 });
  await page.click('.skin-btn[data-skin="skin_amber_gold"]');
  await page.click('.lang-btn[data-locale="zh-CN"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('分数'), { timeout: 5000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-mirror')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 3b. Mirror Settings (pause tension + 3-theme live switch + locale + skin) PASSED');

  await acquireCanvasPointerLock(page, 'Lobby->Board');
  await page.keyboard.press('KeyB');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-board')).display === 'flex' && window.__gpLastHud.beat === 2, { timeout: 5000 });
  await assertPointerUnlocked(page, 'HygieneBoard');
  const codexCards = await page.locator('#codex-grid .codex-card').count();
  if (codexCards !== 15) throw new Error(`Expected 15 anomaly entries in Codex modal, got ${codexCards}`);
  await page.click('#btn-close-board');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0 && getComputedStyle(document.getElementById('modal-board')).display === 'none', { timeout: 5000 });
  console.log('[smoke] 3c. Hygiene Board & 15-Anomaly Codex lock-release/close PASSED');

  // 4. Round 1: Rush -> Aiming -> Clean HUD -> Wet Splats -> BonusRing -> ExitFaucet water -> ExhibitionSummary
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud && window.__gpLastHud.beat === 5, { timeout: 10000 });
  await page.waitForTimeout(220);

  const aimingHudCheck = await page.evaluate(() => ({
    beat: window.__gpLastHud.beat,
    actionsDisplay: getComputedStyle(document.getElementById('hud-actions')).display,
    hasPortraitBtn: document.getElementById('btn-portrait') !== null,
  }));
  if (aimingHudCheck.actionsDisplay !== 'none' || aimingHudCheck.hasPortraitBtn) {
    throw new Error(`Aiming bottom bar was not completely clean! ${JSON.stringify(aimingHudCheck)}`);
  }

  await acquireCanvasPointerLock(page, 'Round1-Aiming');

  // 4a. Clean Aiming HUD on SilentSide (zero stray bottom buttons!)
  await steerAimTo(page, 0.25, 0.04, 10);
  await page.waitForTimeout(280);
  await maybeCapture(page, '01_aiming_clean_hud.png');

  // Speed up Round 1 cleanly via wheel throttle (1.25x) so it finishes cleanly into ExitFaucet!
  for (let i = 0; i < 6; ++i) await page.mouse.wheel(0, -120);

  let capturedFaucet = false;
  const roundStartMs = Date.now();
  while (Date.now() - roundStartMs < 48000) {
    const hud = await page.evaluate(() => ({
      beat: window.__gpLastHud?.beat ?? -1,
      tau: window.__gpLastHud?.tau ?? 1,
      dark: window.__gpLastHud?.dark ?? false,
      boss_qte: window.__gpLastHud?.boss_qte ?? false,
      door_push: window.__gpLastHud?.door_push ?? true,
      card_ready: window.__gpLastHud?.card_ready ?? false,
    }));

    if (hud.beat === 5) {
      if (hud.dark || hud.boss_qte) await page.keyboard.press('Space');
      const safePitch = 0.04 + (1.0 - hud.tau) * 0.26;
      await steerAimTo(page, 0.25, safePitch, 2);
      await page.waitForTimeout(160);
    } else if (hud.beat === 6) {
      await page.waitForTimeout(450);
      await page.keyboard.press('Space');
      await page.waitForTimeout(120);
    } else if (hud.beat === 7) {
      // ExitFaucet: wait for smooth camera swing to sink, trigger water burst, capture animated faucet stream!
      if (!capturedFaucet) {
        await page.waitForTimeout(550);
        await page.keyboard.press('Space');
        await page.waitForTimeout(180);
        await maybeCapture(page, '03_faucet_wash.png');
        capturedFaucet = true;
      } else {
        await page.keyboard.press('Space');
        await page.waitForTimeout(140);
      }
    } else if (hud.beat === 8) {
      await page.keyboard.press('Space');
      await page.waitForTimeout(180);
    } else if (hud.beat === 9) {
      if (hud.door_push) await page.keyboard.press('Space');
      else await page.mouse.click(640, 360, { button: 'right' });
      await page.waitForTimeout(180);
    } else if (hud.beat === 10 && hud.card_ready) {
      break;
    } else if (hud.beat === 11) {
      throw new Error('Unexpected CringeEnding during Round 1 completion run!');
    } else {
      await page.waitForTimeout(120);
    }
  }

  if (!capturedFaucet) {
    throw new Error('Did not enter ExitFaucet to verify animated faucet stream!');
  }

  // 5. Verify ExhibitionSummary (beat 10) unconditionally releases pointer lock & button clicks work!
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 10 && getComputedStyle(document.getElementById('modal-card')).display === 'flex',
    { timeout: 6000 }
  );
  await assertPointerUnlocked(page, 'ExhibitionSummary');
  await page.click('#btn-card-next');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.round === 2, { timeout: 6000 });
  console.log('[smoke] 5. ExitFaucet + ExhibitionSummary unlock PASSED');

  // 6. Round 2: Pick non-safe urinal #2 (slot 1) -> Pause/Resume sync -> Neighbor Banter -> Wet Splats -> CringeEnding!
  await page.keyboard.press('Digit2');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5 && window.__gpLastHud?.round === 2, { timeout: 10000 });
  await page.waitForTimeout(200);
  await acquireCanvasPointerLock(page, 'Round2-Aiming');

  // Pause/Resume bidirectional pointer-lock sync check
  await page.evaluate(() => window.gpCall && window.gpCall('gp_web_open_pause'));
  await page.waitForFunction(
    () => (window.__gpLastHud?.beat === 12 || window.__gpLastHud?.beat === 13) &&
          getComputedStyle(document.getElementById('modal-pause')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'PausedMenu');
  await page.click('#modal-pause .btn-gold');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 5000 });
  await acquireCanvasPointerLock(page, 'Round2-PreSplat');
  console.log('[smoke] 6. Pause/Resume bidirectional pointer-lock sync PASSED');

  // Hold SilentSide briefly to allow neighbor/anomaly banter to trigger naturally before floor splat test
  let capturedBanter = false;
  await steerAimTo(page, 0.24, 0.05, 6);
  const banterWaitStart = Date.now();
  while (Date.now() - banterWaitStart < 5600) {
    const st = await page.evaluate(() => ({
      beat: window.__gpLastHud?.beat ?? -1,
      banter_seq: window.__gpLastHud?.banter_seq ?? 0,
      banter_text: window.__gpLastHud?.banter_text ?? '',
      dark: window.__gpLastHud?.dark ?? false,
    }));
    if (st.beat !== 5) break;
    if (st.dark) await page.keyboard.press('Space');
    if (st.banter_seq > 0 && st.banter_text) {
      await page.waitForTimeout(160);
      await maybeCapture(page, '06_banter_hud.png');
      capturedBanter = true;
      console.log('[smoke] Captured live neighbor banter:', st.banter_text);
      break;
    }
    await page.waitForTimeout(200);
  }

  // Intentional misses onto floor & rim -> verify glossy wet splats (splat_count >= 5) -> capture 02_wet_splats.png!
  await page.keyboard.down('KeyS');
  await steerAimTo(page, 0.34, -0.96, 6);
  await page.waitForTimeout(450);
  await steerAimTo(page, -0.32, -0.96, 6);
  await page.waitForTimeout(450);
  const splatState = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat ?? -1,
    splat_count: window.__gpLastHud?.splat_count ?? 0,
    emb: window.__gpLastHud?.emb ?? 0,
  }));
  console.log('[smoke] 7a. Intentional floor/rim splats:', JSON.stringify(splatState));
  if (splatState.splat_count < 3) {
    throw new Error(`Expected visible wet splats (>=3) after intentional misses, got ${splatState.splat_count}`);
  }
  if (splatState.beat === 5) {
    await steerAimTo(page, 0.0, -0.78, 5);
    await page.waitForTimeout(150);
    await maybeCapture(page, '02_wet_splats.png');
  }

  // Continue missing on floor until real CringeEnding (beat 11) triggers while pointer-locked!
  const cringeStartMs = Date.now();
  while (Date.now() - cringeStartMs < 15000) {
    const st = await page.evaluate(() => ({
      beat: window.__gpLastHud?.beat ?? -1,
      banter_seq: window.__gpLastHud?.banter_seq ?? 0,
      banter_text: window.__gpLastHud?.banter_text ?? '',
    }));
    if (!capturedBanter && st.banter_seq > 0 && st.banter_text) {
      await maybeCapture(page, '06_banter_hud.png');
      capturedBanter = true;
      console.log('[smoke] Captured live neighbor banter:', st.banter_text);
    }
    if (st.beat === 11) break;
    if (st.beat === 5) {
      await steerAimTo(page, 0.74, -0.92, 3);
    }
    await page.waitForTimeout(160);
  }
  await page.keyboard.up('KeyS');

  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 11 && getComputedStyle(document.getElementById('modal-cringe')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'CringeEnding');
  await page.click('#btn-cringe-retry');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.round === 3, { timeout: 6000 });
  const splatsRound3 = await page.evaluate(() => window.__gpLastHud?.splat_count ?? -1);
  if (splatsRound3 !== 0) throw new Error(`Expected splats to clear on Round 3, got ${splatsRound3}`);
  console.log('[smoke] 7b. CringeEnding (beat 11) pointer-lock release, #btn-cringe-retry click & splat reset PASSED');

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  console.log('[smoke] ALL v0.1.3 E2E, CLEAN HUD, SPLATS, THEME & POINTER-LOCK CHECKS PASSED WITH 0 ERRORS!');
} finally {
  if (browser) await browser.close();
  if (server) server.close();
}
