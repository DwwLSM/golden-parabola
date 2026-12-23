#!/usr/bin/env node
/**
 * Golden Parabola — End-to-End Headless Chromium WebAssembly / WebGL 2 Smoke & Visual Craft Test (v0.1.6)
 *
 * Exercises:
 *   1-7. Full v0.1.3/v0.1.4 regressions: clean HUD (#btn-portrait absent, F9 toggle), unobstructed
 *        #hud-hold-wrap below #hud-top, default "random" theme preference + 3 themes, modals &
 *        pointer-lock unlock, Round 1 ExitFaucet -> ExhibitionSummary, Round 2 wet splats & CringeEnding.
 *   8.   v0.1.4 Showcase: seed=107 Office patchwork row + OutOfOrder, seed=238 90s School ceiling +250 & trough/pen.
 *   9.   v0.1.5 Showcase (seed=172 Office): OpenDoorPassersby + jammed door resistance + MoppingAuntie +
 *        brimmed 0.77 amber-yellow CloggedOverflow splash, plus seed=38 Secret WeddingEnding (beat 14).
 *   10.  v0.1.6 Showcase (seed=32): Weighted Random theme default, StallsAndWindow layout (2 enclosed
 *        stalls with hinged doors & ceramic toilets + panoramic exterior scenic window across themes),
 *        interactive normal Lobby door open/close, Dry vs. Wet tissue pickup/wetting/surface placement,
 *        and full 3-Stage Hold-It Arc (27.8s Climb -> 10s Trembling -> Wet Pants free roam -> Sink Cover-Up!).
 *   11.  Asserts ZERO console.error, ZERO pageerror, and ZERO HTTP >= 400 responses.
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

// Drag-look inside Lobby and cleanly release any accidental canvas pointer lock so HUD buttons remain clickable
async function dragLookLobby(page, dx, dy = 0, steps = 10) {
  await page.mouse.move(640, 360);
  await page.mouse.down({ button: 'left' });
  await page.mouse.move(640 + dx, 360 + dy, { steps });
  await page.mouse.up({ button: 'left' });
  await page.evaluate(() => {
    if (document.pointerLockElement && document.exitPointerLock) {
      document.exitPointerLock();
    }
  });
  await page.waitForTimeout(80);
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

  const afterDoor = await page.evaluate(() => {
    const topRect = document.getElementById('hud-left').getBoundingClientRect();
    const holdEl = document.getElementById('hud-hold-wrap');
    const holdRect = holdEl.getBoundingClientRect();
    return {
      gateDisplay: getComputedStyle(document.getElementById('door-gate')).display,
      canvasW: document.getElementById('canvas').width,
      canvasH: document.getElementById('canvas').height,
      hudLeft: document.getElementById('hud-left').textContent,
      hasPortraitBtn: document.getElementById('btn-portrait') !== null,
      holdDisplay: getComputedStyle(holdEl).display,
      holdUnobstructed: holdRect.height >= 20 && holdRect.top >= topRect.bottom - 1,
      hud: window.__gpLastHud,
    };
  });
  console.log('[smoke] 1. After Push Door:', JSON.stringify({
    gateDisplay: afterDoor.gateDisplay,
    canvas: `${afterDoor.canvasW}x${afterDoor.canvasH}`,
    beat: afterDoor.hud.beat,
    drink_name: afterDoor.hud.drink_name,
    theme_pref: afterDoor.hud.theme_pref,
    theme_id: afterDoor.hud.theme_id,
    holdDisplay: afterDoor.holdDisplay,
    holdUnobstructed: afterDoor.holdUnobstructed,
    hasPortraitBtn: afterDoor.hasPortraitBtn,
  }));
  if (afterDoor.gateDisplay !== 'none') throw new Error('#door-gate did not hide');
  if (afterDoor.canvasW < 600 || afterDoor.canvasH < 400) throw new Error(`Canvas did not resize: ${afterDoor.canvasW}x${afterDoor.canvasH}`);
  if (afterDoor.hasPortraitBtn) throw new Error('#btn-portrait should be removed from the DOM!');
  if (afterDoor.holdDisplay !== 'flex' || !afterDoor.holdUnobstructed) {
    throw new Error(`Hold-It tension gauge must be visibly unobstructed below #hud-top! display=${afterDoor.holdDisplay}, unobstructed=${afterDoor.holdUnobstructed}`);
  }
  if (afterDoor.hud.theme_pref !== 'random') {
    throw new Error(`Expected default theme_pref === 'random', got ${afterDoor.hud.theme_pref}`);
  }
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

  // Verify Random + 3 data-driven themes (4 buttons total) in Mirror Settings and live switch between them!
  const themeBtnCount = await page.locator('#theme-buttons .theme-btn').count();
  if (themeBtnCount < 4) throw new Error(`Expected >= 4 theme buttons (Random + 3 themes) in Mirror Settings, got ${themeBtnCount}`);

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
  let capturedFinalDropVerdict = false;
  let triggeredPostAimWash = false;
  let triggeredPostAimExit = false;
  const roundStartMs = Date.now();
  while (Date.now() - roundStartMs < 55000) {
    const hud = await page.evaluate(() => ({
      beat: window.__gpLastHud?.beat ?? -1,
      tau: window.__gpLastHud?.tau ?? 1,
      dark: window.__gpLastHud?.dark ?? false,
      boss_qte: window.__gpLastHud?.boss_qte ?? false,
      door_push: window.__gpLastHud?.door_push ?? true,
      card_ready: window.__gpLastHud?.card_ready ?? false,
      fd_phase: window.__gpLastHud?.final_drop_ring_phase ?? 0,
      fd_verdict: window.__gpLastHud?.final_drop_verdict ?? 0,
      post_aim: window.__gpLastHud?.post_aim_phase ?? false,
      washed: window.__gpLastHud?.hands_washed ?? false,
    }));

    if (hud.beat === 5) {
      if (hud.dark || hud.boss_qte) await page.keyboard.press('Space');
      const safePitch = 0.04 + (1.0 - hud.tau) * 0.26;
      await steerAimTo(page, 0.25, safePitch, 2);
      await page.waitForTimeout(140);
    } else if (hud.beat === 6) {
      if (hud.fd_verdict === 0 && hud.fd_phase >= 0.90) {
        await page.keyboard.press('Space');
        await page.waitForTimeout(140);
      } else if (hud.fd_verdict !== 0 && !capturedFinalDropVerdict) {
        const verdictVis = await page.evaluate(() => getComputedStyle(document.getElementById('final-drop-verdict')).display);
        if (verdictVis !== 'block') throw new Error('Expected #final-drop-verdict banner visible during FinalDrop verdict hold!');
        await maybeCapture(page, '23_v017_final_drop_verdict.png');
        capturedFinalDropVerdict = true;
        console.log(`[smoke] 4b. Synced Final Drop 0.5s result banner verified (verdict=${hud.fd_verdict})`);
        await page.waitForTimeout(120);
      } else {
        await page.waitForTimeout(60);
      }
    } else if (hud.beat === 0 && hud.post_aim) {
      // Free-walk post-aiming Lobby: release pointer lock so Web action buttons can be clicked cleanly!
      await page.evaluate(() => {
        if (document.pointerLockElement && document.exitPointerLock) document.exitPointerLock();
      });
      if (!hud.washed && !triggeredPostAimWash) {
        triggeredPostAimWash = true;
        await page.click('#btn-wash-hands');
        await page.waitForTimeout(180);
      } else if (hud.washed && !triggeredPostAimExit) {
        triggeredPostAimExit = true;
        await page.click('#btn-exit-door');
        await page.waitForTimeout(180);
      } else {
        await page.waitForTimeout(120);
      }
    } else if (hud.beat === 7) {
      // Voluntary ExitFaucet wash: wait for smooth camera swing to sink, trigger water burst, capture animated faucet stream!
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

  if (!capturedFinalDropVerdict) {
    throw new Error('Did not observe Final Drop 0.5s result verdict callout!');
  }
  if (!capturedFaucet) {
    throw new Error('Did not enter voluntary ExitFaucet from post-aiming free-walk Lobby!');
  }

  // 5. Verify ExhibitionSummary (beat 10) unconditionally releases pointer lock & shows clean_wash_exit!
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 10 && window.__gpLastHud?.clean_wash_exit === true &&
          getComputedStyle(document.getElementById('modal-card')).display === 'flex',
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

  // 8. v0.1.4 Showcase Verification: Patchwork Row, Ceiling Urinal +250, OutOfOrder, Clogged Water & Ballpoint Pen!
  // 8a. Office Patchwork Mixed Row (seed=107): TallOrLowMount + Compact/Classic Porcelain + StainlessSteel + OutOfOrder
  const patchworkUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=107&drink=tap_water';
  await page.goto(patchworkUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page.click('#btn-push-door');
  await page.waitForTimeout(350);
  // Ensure institutional_office_v1 theme is active
  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="institutional_office_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'institutional_office_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(400);
  const patchworkInfo = await page.evaluate(() => ({
    theme: window.__gpLastHud?.theme_id,
    urinals: window.__gpLastHud?.urinals || [],
  }));
  const stylesSet = new Set(patchworkInfo.urinals.map(u => u.style));
  if (!stylesSet.has('standard_porcelain') || !stylesSet.has('stainless_steel') || !stylesSet.has('tall_or_low_mount')) {
    throw new Error(`Expected patchwork mixed row on seed=107, got ${JSON.stringify(patchworkInfo.urinals)}`);
  }
  await maybeCapture(page, '09_v014_office_patchwork_lobby.png');
  console.log('[smoke] 8a. Office patchwork mixed row verified:', JSON.stringify(patchworkInfo.urinals.map(u => `${u.style}/${u.porcelain_size}/${u.condition}`)));

  // 8b. 90s Retro School Showcase (seed=238): InvertedCeilingUrinal, full 5-bay Trough, OutOfOrder (slot 4), CloggedOverflow + BallpointPen (slot 1), FloorTissues
  const schoolUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=238&drink=tap_water';
  await page.goto(schoolUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page.click('#btn-push-door');
  await page.waitForTimeout(300);
  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="retro_school_90s_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'retro_school_90s_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(450);

  const schoolLobby = await page.evaluate(() => ({
    tissues: window.__gpLastHud?.floor_tissue_count ?? 0,
    score: window.__gpLastHud?.score ?? 0,
    hold_it: window.__gpLastHud?.hold_it ?? 0,
    urinals: window.__gpLastHud?.urinals || [],
  }));
  if (schoolLobby.tissues < 3) throw new Error(`Expected >= 3 floor tissues in 90s School seed=238, got ${schoolLobby.tissues}`);
  await maybeCapture(page, '07_v014_school_lobby_trough_ooo.png');

  // Test P0: Look upward in Lobby to spot InvertedCeilingUrinal -> immediate +250 score sync & banter!
  await page.mouse.move(640, 500);
  await page.mouse.down({ button: 'left' });
  await page.mouse.move(640, 40, { steps: 12 });
  await page.mouse.up({ button: 'left' });
  await page.waitForFunction(() => window.__gpLastHud?.ceiling_spotted === true, { timeout: 4000 });
  await page.waitForTimeout(180);
  await maybeCapture(page, '10_v014_ceiling_spotted.png');
  const afterCeiling = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat,
    score: window.__gpLastHud?.score,
    ceiling_spotted: window.__gpLastHud?.ceiling_spotted,
    banter_text: window.__gpLastHud?.banter_text,
  }));
  if (afterCeiling.beat !== 0 || afterCeiling.score !== schoolLobby.score + 250) {
    throw new Error(`Expected immediate +250 Lobby score on ceiling discovery, got ${JSON.stringify(afterCeiling)}`);
  }
  console.log('[smoke] 8b. P0 InvertedCeilingUrinal instant +250 Lobby score & banter PASSED:', afterCeiling.banter_text);

  // Test P1: Attempt OutOfOrder slot #5 (Digit5, slot index 4) -> rejected in Lobby with tension bump & banter!
  const preOooHold = await page.evaluate(() => window.__gpLastHud?.hold_it ?? 0);
  await page.keyboard.press('Digit5');
  await page.waitForTimeout(260);
  const afterOoo = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat,
    hold_it: window.__gpLastHud?.hold_it ?? 0,
    banter_text: window.__gpLastHud?.banter_text ?? '',
  }));
  if (afterOoo.beat !== 0 || afterOoo.hold_it <= preOooHold + 0.03) {
    throw new Error(`Expected OutOfOrder rejection in Lobby, got ${JSON.stringify(afterOoo)}`);
  }
  console.log('[smoke] 8c. P1 OutOfOrder comedic rejection PASSED:', afterOoo.banter_text);

  // Test P1/P2: Enter slot #2 (Digit2, VintageTrough + CloggedOverflow 0.68 + BallpointPen)
  await page.keyboard.press('Digit2');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 10000 });
  await page.waitForTimeout(220);
  await acquireCanvasPointerLock(page, 'School-Pen-Clogged');
  const startAim = await page.evaluate(() => ({
    style: window.__gpLastHud?.urinal_style,
    cond: window.__gpLastHud?.urinal_condition,
    clogged: window.__gpLastHud?.clogged_level ?? 0,
    has_pen: window.__gpLastHud?.has_pen,
    pen_x: window.__gpLastHud?.pen_x ?? 0,
    pen_yaw: window.__gpLastHud?.pen_yaw ?? 0,
  }));
  if (startAim.style !== 'vintage_trough' || startAim.cond !== 'clogged_overflow' || !startAim.has_pen) {
    throw new Error(`Unexpected slot 1 state on seed=238: ${JSON.stringify(startAim)}`);
  }

  // Aim directly toward the Ballpoint Pen inside the brimming yellow VintageTrough basin!
  const penAimYaw = Math.max(-0.68, Math.min(0.68, Math.atan2(startAim.pen_x, 0.23)));
  await steerAimTo(page, penAimYaw, -1.04, 10);
  await page.waitForTimeout(750);
  await steerAimTo(page, penAimYaw * 0.85, -0.96, 6);
  await page.waitForTimeout(950);

  const afterPenClog = await page.evaluate(() => ({
    clogged: window.__gpLastHud?.clogged_level ?? 0,
    pen_interacted: window.__gpLastHud?.pen_interacted ?? false,
    pen_yaw: window.__gpLastHud?.pen_yaw ?? 0,
    banter_text: window.__gpLastHud?.banter_text ?? '',
  }));
  console.log('[smoke] 8d. Clogged water & Ballpoint Pen live state:', JSON.stringify(afterPenClog));
  if (!afterPenClog.pen_interacted) {
    throw new Error(`Expected ballpoint pen interaction on seed=238 slot 1, got ${JSON.stringify(afterPenClog)}`);
  }
  if (afterPenClog.clogged <= startAim.clogged + 0.04) {
    throw new Error(`Expected clogged water level to rise above ${startAim.clogged}, got ${afterPenClog.clogged}`);
  }
  await maybeCapture(page, '08_v014_pen_clogged_aiming.png');

  // 9. v0.1.5 Showcase: OpenDoorPassersby + Jammed Door, MoppingAuntie & Brimming Yellow Clogged Splash (seed=172, Office)
  const v015Url = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=172&drink=tap_water';
  await page.goto(v015Url, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page.click('#btn-push-door');
  await page.waitForTimeout(300);
  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="institutional_office_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'institutional_office_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(450);

  const v015Lobby = await page.evaluate(() => ({
    open_door: window.__gpLastHud?.open_door,
    lobby_door_open: window.__gpLastHud?.lobby_door_open,
    auntie_active: window.__gpLastHud?.auntie_active,
    urinals: window.__gpLastHud?.urinals || [],
  }));
  if (!v015Lobby.open_door || !v015Lobby.lobby_door_open || !v015Lobby.auntie_active) {
    throw new Error(`Expected OpenDoorPassersby + MoppingAuntie on seed=172, got ${JSON.stringify(v015Lobby)}`);
  }
  // Verify propped-open anomaly door resists closing (jammed wiggle + banter!)
  await page.click('#btn-door');
  await page.waitForTimeout(220);
  const jammedCheck = await page.evaluate(() => ({
    lobby_door_open: window.__gpLastHud?.lobby_door_open,
    banter: window.__gpLastHud?.banter_text || '',
  }));
  if (!jammedCheck.lobby_door_open || !jammedCheck.banter) {
    throw new Error(`Expected propped-open door to stay jammed open with banter, got ${JSON.stringify(jammedCheck)}`);
  }
  console.log('[smoke] 9a0. Jammed OpenDoorPassersby door resistance PASSED:', jammedCheck.banter);

  // 9a. Capture Mopping Auntie with mop & yellow bucket + brimming amber-yellow clogged urinal (slot 1) in Lobby!
  await maybeCapture(page, '13_v015_mopping_auntie.png');

  // 9b. Turn around 180 deg in Lobby to face the propped-open Exit Door & wait for hallway woman passerby!
  await page.mouse.move(200, 360);
  await page.mouse.down({ button: 'left' });
  await page.mouse.move(1456, 360, { steps: 16 });
  await page.mouse.up({ button: 'left' });
  await page.waitForFunction(() => window.__gpLastHud?.passerby_in_doorway === true, { timeout: 9000 });
  await page.waitForTimeout(140);
  await maybeCapture(page, '12_v015_open_door_passerby.png');
  console.log('[smoke] 9a/9b. OpenDoorPassersby + MoppingAuntie verified & captured');

  // 9c. Enter slot #2 (Digit2, brimming 0.77 amber-yellow clogged StandardPorcelain) and blast for exaggerated splash!
  await page.keyboard.press('Digit2');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 10000 });
  await page.waitForTimeout(220);
  await acquireCanvasPointerLock(page, 'v015-Brimmed-Clogged');
  await steerAimTo(page, 0.0, -0.96, 8);
  await page.waitForTimeout(600);
  await maybeCapture(page, '11_v015_clogged_yellow_splash.png');
  console.log('[smoke] 9c. Brimming amber-yellow clogged pool & splash captured');

  // 10. v0.1.5 Secret Wedding Ending + 50% Funeral-to-Wedding March Gag + Unconditional Pointer-Lock Release (seed=38, Digit5)
  const wedUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=38&drink=tap_water';
  await page.goto(wedUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page.click('#btn-push-door');
  await page.waitForTimeout(300);
  await page.keyboard.press('Digit5');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 10000 });
  await page.waitForTimeout(200);
  await acquireCanvasPointerLock(page, 'v015-Crowded-Wedding');

  // Hold clean silent aim until "Are you Gay?" [Space] Yes prompt pops!
  await steerAimTo(page, 0.24, 0.04, 6);
  await page.waitForFunction(() => window.__gpLastHud?.gay_prompt === true, { timeout: 8000 });
  await page.waitForTimeout(120);
  await page.keyboard.press('Space');

  // Verify WeddingEnding (beat 14) + UNCONDITIONAL cursor / pointer-lock release!
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 14 && getComputedStyle(document.getElementById('modal-wedding')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'WeddingEnding');
  await page.waitForTimeout(850);
  await maybeCapture(page, '14_v015_wedding_exit.png');

  // Wait for Chapel transition + 50% Funeral March -> "Oops, wrong sheet music!" caption -> Wedding March!
  await page.waitForFunction(
    () => window.__gpLastHud?.wedding_in_chapel === true && window.__gpLastHud?.wedding_oops === true,
    { timeout: 10000 }
  );
  await page.waitForTimeout(220);
  await maybeCapture(page, '15_v015_wedding_chapel_oops.png');

  // Click Next Round button on bottom wedding plaque (verifies cursor & modal clicks work cleanly!)
  await page.click('#btn-wedding-next');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.round === 2, { timeout: 6000 });
  console.log('[smoke] 10. Secret WeddingEnding (cursor unlock, hand-holding exit, Chapel + Funeral-to-Wedding Oops gag & Next Round) PASSED!');

  // 11. v0.1.6 Showcase (seed=31): Random Theme Default, StallsAndWindow Layout (Open Stall + Scenic Window Vista),
  //     Interactive Normal Door, Dry vs. Wet Tissue Sandbox, and 3-Stage Hold-It Arc (Trembling -> Wet Pants -> Sink Cover-Up)!
  const v016Url = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=31&drink=tap_water';
  await page.goto(v016Url, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page.click('#btn-push-door');
  await page.waitForTimeout(300);

  // Switch Mirror Settings back to "random" mode -> seed=31 deterministically rolls Office + StallsAndWindow (2 stalls + scenic window)!
  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="random"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_pref === 'random' && window.__gpLastHud?.theme_id === 'institutional_office_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(350);

  const v016Info = await page.evaluate(() => ({
    theme_pref: window.__gpLastHud?.theme_pref,
    theme_id: window.__gpLastHud?.theme_id,
    layout: window.__gpLastHud?.layout,
    stall_count: window.__gpLastHud?.stall_count,
    has_window: window.__gpLastHud?.has_window,
    lobby_door_open: window.__gpLastHud?.lobby_door_open,
  }));
  if (v016Info.layout !== 'stalls_and_window' || v016Info.stall_count !== 2 || !v016Info.has_window || v016Info.lobby_door_open) {
    throw new Error(`Unexpected v0.1.6 seed=31 layout state: ${JSON.stringify(v016Info)}`);
  }

  // 11a. Capture panoramic Office exterior skyline window + unobstructed Hold-It HUD gauge!
  await maybeCapture(page, '16_v016_window_and_hold_hud.png');

  // Quick live check: switch to Cyber Nightclub to verify neon-rain exterior window vista, then back to Random!
  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="cyber_nightclub_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'cyber_nightclub_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(300);
  await maybeCapture(page, '16b_v016_window_cyber.png');
  await page.click('#btn-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 1, { timeout: 4000 });
  await page.click('.theme-btn[data-theme="random"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_pref === 'random' && window.__gpLastHud?.theme_id === 'institutional_office_v1', { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 4000 });
  await page.waitForTimeout(250);

  // 11b. Open stall #0 door and turn right to showcase enclosed toilet stall + white ceramic toilet inside!
  await page.evaluate(() => window.Module && window.Module._gp_web_interact_stall(0));
  await page.waitForFunction(() => window.__gpLastHud?.stall_door_open?.[0] === true, { timeout: 4000 });
  await dragLookLobby(page, 410, 45, 10);
  await page.waitForTimeout(420);
  await maybeCapture(page, '17_v016_stalls_toilet_open.png');

  // 11c. Turn toward Exit Door, open it via #btn-door (normal round toggles freely!), capture open hallway, then close it!
  await dragLookLobby(page, 850, -45, 12);
  await page.click('#btn-door');
  await page.waitForFunction(() => window.__gpLastHud?.lobby_door_open === true, { timeout: 4000 });
  await page.waitForTimeout(480);
  await maybeCapture(page, '18_v016_interactive_door_open.png');
  await page.click('#btn-door');
  await page.waitForFunction(() => window.__gpLastHud?.lobby_door_open === false, { timeout: 4000 });
  await page.waitForTimeout(420);
  console.log('[smoke] 11a-c. Random theme, StallsAndWindow, Open Stall Toilet & Interactive Normal Door PASSED');

  // 11d. Dry vs. Wet Tissue Decorating Sandbox: place 1 Dry tissue + 2 Wet tissues side-by-side on the closed door/wall!
  await page.click('#btn-tissue');
  await page.waitForFunction(() => window.__gpLastHud?.held_tissue === 'dry', { timeout: 4000 });
  await page.click('#btn-stick-tissue');
  await page.waitForFunction(() => window.__gpLastHud?.placed_dry_tissues === 1 && window.__gpLastHud?.held_tissue === 'none', { timeout: 4000 });

  // Pan slightly right, grab dry tissue, wet at sink -> stick Wet tissue right next to the Dry tissue!
  await dragLookLobby(page, 100, 0, 6);
  await page.click('#btn-tissue');
  await page.waitForFunction(() => window.__gpLastHud?.held_tissue === 'dry', { timeout: 4000 });
  await page.click('#btn-wet-tissue');
  await page.waitForFunction(() => window.__gpLastHud?.held_tissue === 'wet', { timeout: 4000 });
  await page.click('#btn-stick-tissue');
  await page.waitForFunction(() => window.__gpLastHud?.placed_wet_tissues === 1 && window.__gpLastHud?.placed_tissues === 2, { timeout: 4000 });

  // Place one more wet tissue nearby for an ultra-clear Dry vs. Wet close-up comparison!
  await dragLookLobby(page, 80, -35, 5);
  await page.click('#btn-tissue');
  await page.click('#btn-wet-tissue');
  await page.waitForFunction(() => window.__gpLastHud?.held_tissue === 'wet', { timeout: 4000 });
  await page.click('#btn-stick-tissue');
  await page.waitForFunction(() => window.__gpLastHud?.placed_wet_tissues === 2, { timeout: 4000 });
  await page.waitForTimeout(250);
  await maybeCapture(page, '19_v016_dry_vs_wet_tissues.png');
  console.log('[smoke] 11d. Dry vs. Wet Tissue pickup, sink wetting & surface placement PASSED');

  // 11e. 3-Stage Hold-It Comedy Arc: Climb -> Stage 2 Trembling (10s grace) -> Stage 3 Wet Pants (free roam!) -> Sink Cover-Up!
  await page.waitForFunction(() => window.__gpLastHud?.hold_it_stage === 1 && window.__gpLastHud?.beat === 0, { timeout: 35000 });
  await page.waitForTimeout(260);
  await maybeCapture(page, '20_v016_hold_it_trembling.png');
  console.log('[smoke] 11e1. Hold-It Stage 2 (10s Trembling) reached cleanly without abrupt freeze!');

  await page.waitForFunction(() => window.__gpLastHud?.hold_it_stage === 2 && window.__gpLastHud?.wet_pants === true && window.__gpLastHud?.beat === 0, { timeout: 15000 });
  // Step backward slightly (proving player is freely walkable in Lobby!) and tilt down to frame the cartoon floor puddle!
  await page.keyboard.down('KeyS');
  await page.waitForTimeout(450);
  await page.keyboard.up('KeyS');
  await dragLookLobby(page, 0, 290, 10);
  await page.waitForTimeout(240);
  await maybeCapture(page, '21_v016_wet_pants_lobby.png');
  console.log('[smoke] 11e2. Hold-It Stage 3 (Wet Pants free roam + cartoon puddle) PASSED!');

  // Click Sink Cover-Up button -> cleanly ends round into SinkCoverUp (beat 11, cringe_type 4) with cursor unlocked!
  await page.click('#btn-sink-cover');
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 11 && window.__gpLastHud?.cringe_type === 4 &&
          getComputedStyle(document.getElementById('modal-cringe')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'SinkCoverUpEnding');
  await page.waitForTimeout(180);
  await maybeCapture(page, '22_v016_sink_cover_up.png');
  await page.click('#btn-cringe-retry');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.round === 2, { timeout: 6000 });
  console.log('[smoke] 11e3. Sink Cover-Up Ending + cursor unlock + Next Round PASSED!');

  // 12. v0.1.7 Showcase: Grand Piano Salon Layout, Upright Piano 88-Key Free-Play vs 4-Lane PianoRhythm,
  //     Speaker Music Top Gesture Rhythm Track (←↑↓→ V ∧ O) & Unwashed Escape Comedy Badge!
  // 12a. Grand Piano Salon (seed=19: GrandHallWindow + PianoStyle::Grand + SpeakerMusic FromStart!)
  const grandUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=19&drink=tap_water';
  await page.goto(grandUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page.click('#btn-push-door');
  await page.waitForTimeout(300);

  const grandInfo = await page.evaluate(() => ({
    layout: window.__gpLastHud?.layout,
    piano_style: window.__gpLastHud?.piano_style,
    speaker_active: window.__gpLastHud?.speaker_active,
    has_window: window.__gpLastHud?.has_window,
  }));
  if (grandInfo.piano_style !== 'grand' || !grandInfo.speaker_active || !grandInfo.has_window) {
    throw new Error(`Expected Grand Piano + SpeakerMusic + Window on seed=19, got ${JSON.stringify(grandInfo)}`);
  }

  // Walk slightly forward/left and turn toward the gleaming Concert Grand Piano & 88 white/black keys!
  await page.keyboard.down('KeyW');
  await page.waitForTimeout(550);
  await page.keyboard.up('KeyW');
  await page.keyboard.down('KeyA');
  await page.waitForTimeout(650);
  await page.keyboard.up('KeyA');
  await dragLookLobby(page, -950, 95, 14);
  await page.waitForTimeout(260);
  // Click individual piano key C4 (key_idx=39 -> MIDI 60 = 261.63 Hz) -> plays note & stays in Lobby (NOT PianoRhythm!)
  await page.evaluate(() => window.Module && window.Module._gp_web_click_piano_key(39));
  await page.waitForTimeout(100);
  const keyClickCheck = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat,
    midi: window.__gpLastHud?.last_piano_midi,
    freq: window.__gpLastHud?.last_piano_freq,
  }));
  if (keyClickCheck.beat !== 0 || keyClickCheck.midi !== 60 || Math.abs(keyClickCheck.freq - 261.63) > 0.5) {
    throw new Error(`Expected direct piano key click to play MIDI 60 in Lobby, got ${JSON.stringify(keyClickCheck)}`);
  }
  await maybeCapture(page, '26_v017_grand_piano_88keys.png');
  console.log('[smoke] 12a. Concert Grand Piano + direct 88-key free-play click PASSED:', JSON.stringify(keyClickCheck));

  // Enter 4-Lane PianoRhythm (beat 15) -> verify cursor unlocked, scrolling notes, clickable lane hit & Esc return!
  await page.click('#btn-piano');
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 15 && getComputedStyle(document.getElementById('modal-piano')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'PianoRhythm');
  await page.waitForTimeout(1050);
  await page.click('#piano-btn-3');
  await page.waitForTimeout(120);
  await maybeCapture(page, '27_v017_piano_rhythm_4lane.png');
  await page.keyboard.press('Escape');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && getComputedStyle(document.getElementById('modal-piano')).display === 'none', { timeout: 5000 });
  await page.waitForTimeout(180);
  const afterEscBeat = await page.evaluate(() => window.__gpLastHud?.beat);
  if (afterEscBeat !== 0) {
    throw new Error(`Expected beat=0 to remain stable after Esc closed PianoRhythm (no Pause double-trigger), got beat=${afterEscBeat}`);
  }
  console.log('[smoke] 12b. 4-Lane PianoRhythm (unlock, scrolling notes, lane hit, Esc exit without Pause bounce) PASSED');

  // Rush to urinal on seed=19 (SpeakerMusic FromStart) -> capture live Top Stream-Gesture Rhythm Track (←↑↓→ V ∧ O)!
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5 && window.__gpLastHud?.speaker_active === true, { timeout: 10000 });
  await page.waitForFunction(() => (window.__gpLastHud?.gesture_notes || []).length >= 2, { timeout: 6000 });
  await page.waitForTimeout(450);
  await maybeCapture(page, '24_v017_gesture_rhythm_track.png');
  console.log('[smoke] 12c. Speaker Music Top Stream-Gesture Rhythm Track (←↑↓→ V ∧ O) verified & captured!');

  // 12d. Compact Upright Piano (seed=2: Retro School + Classic + PianoStyle::Upright) + direct A4 (440 Hz) key click!
  const uprightUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=2&drink=tap_water';
  await page.goto(uprightUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page.click('#btn-push-door');
  await page.waitForTimeout(300);

  const upInfo = await page.evaluate(() => ({
    layout: window.__gpLastHud?.layout,
    piano_style: window.__gpLastHud?.piano_style,
  }));
  if (upInfo.piano_style !== 'upright') {
    throw new Error(`Expected Upright Piano on seed=2, got ${JSON.stringify(upInfo)}`);
  }
  await page.keyboard.down('KeyW');
  await page.waitForTimeout(420);
  await page.keyboard.up('KeyW');
  await dragLookLobby(page, -920, 105, 14);
  await page.evaluate(() => window.Module && window.Module._gp_web_click_piano_key(48)); // A4 = MIDI 69 = 440.0 Hz
  await page.waitForTimeout(120);
  const upKey = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat,
    midi: window.__gpLastHud?.last_piano_midi,
    freq: window.__gpLastHud?.last_piano_freq,
  }));
  if (upKey.beat !== 0 || upKey.midi !== 69 || Math.abs(upKey.freq - 440.0) > 0.5) {
    throw new Error(`Expected Upright key 48 to play A4 (440 Hz) in Lobby, got ${JSON.stringify(upKey)}`);
  }
  await maybeCapture(page, '25_v017_upright_piano_88keys.png');
  console.log('[smoke] 12d. Upright Piano 88-key layout & A4 440Hz click PASSED!');

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  console.log('[smoke] ALL v0.1.7 E2E, FINAL DROP, FREE-WALK, GESTURE RHYTHM & 88-KEY PIANO CHECKS PASSED WITH 0 ERRORS!');
} finally {
  if (browser) await browser.close();
  if (server) server.close();
}
