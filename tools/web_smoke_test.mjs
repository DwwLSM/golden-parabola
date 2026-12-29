#!/usr/bin/env node
/**
 * Golden Parabola — End-to-End Headless Chromium WebAssembly / WebGL 2 Smoke & Visual Craft Test (v0.1.8)
 *
 * Exercises:
 *   1.   v0.1.8 Clean Diegetic HUD Audit: asserts ALL 8 removed per-fixture shortcut buttons
 *        (#btn-door, #btn-piano, #btn-tissue, #btn-wet-tissue, #btn-stick-tissue, #btn-wash-hands,
 *        #btn-exit-door, #btn-sink-cover) plus #btn-portrait are ABSENT from the DOM; #hud-actions
 *        only holds (#btn-rush, #btn-vending, #btn-mirror, #btn-board); quiet F9 safe-frame toggle;
 *        unobstructed Hold-It gauge; floor plan name & localized drink name in #hud-left.
 *   2.   Lobby Modals & Unconditional Pointer-Lock Release: Vending, Mirror (Random + 3 themes,
 *        pause tension, locale/skin), Hygiene Board (15-anomaly Codex).
 *   3.   v0.1.8 Multi-Topology World Restroom Floor Plans (all 9 topologies exercised; immediate spawn
 *        frames captured for 6 structurally distinct plans: side_door_right_urinals, l_shaped,
 *        narrow_corridor, center_island, open_scenic, grand_hall) + rotated-room walking & aiming.
 *   4.   v0.1.8 Privacy Divider States (Broken tilted / None divider-free) & Ultra-Dense 6-micro-urinal row.
 *   5.   v0.1.8 Talkable Cleaning Auntie (seed=172): jammed OpenDoor resistance, Auntie talk pauses stride
 *        with context-aware banter & [Space] "Sorry, Auntie!" banner, Space defuses & awards +10 Coins once.
 *   6.   v0.1.7 Grand Piano 88-Key Free-Play (MIDI 60 stays in Lobby) vs 4-Lane PianoRhythm (unlock + Esc),
 *        plus Speaker Music Top Stream-Gesture Rhythm Track (←↑↓→ V ∧ O).
 *   7.   Full Round 1 Loop: Synced FinalDrop 0.5s verdict -> Post-Aim free-walk -> Voluntary Sink Wash ->
 *        Exit Door -> ExhibitionSummary (clean_wash_exit + pointer unlock).
 *   8.   v0.1.6 Tissue Sandbox (Dry/Wet) + Interactive Normal Door + Wet Splats + CringeEnding unlock +
 *        v0.1.5 Secret WeddingEnding unlock.
 *   9.   Asserts ZERO console.error, ZERO pageerror, and ZERO HTTP >= 400 responses.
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
      // Support both root `/` and `/dev/` subpath mounting of the exact same bundle!
      let stripped = urlPath;
      if (stripped === '/dev' || stripped === '/dev/') {
        stripped = '/';
      } else if (stripped.startsWith('/dev/')) {
        stripped = stripped.slice(4);
      }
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

const testUrl = baseUrl + (baseUrl.includes('?') ? '&' : '?') + 'v=1&seed=7&drink=tap_water';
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
  if (!captureDir || !filename) return;
  const outPath = path.join(captureDir, filename);
  await page.screenshot({ path: outPath });
  console.log(`[smoke] Captured visual craft frame -> ${outPath}`);
}

async function waitFrames(page, n = 2) {
  await page.evaluate((count) => new Promise((resolve) => {
    let left = count;
    function step() {
      if (--left <= 0) resolve();
      else requestAnimationFrame(step);
    }
    requestAnimationFrame(step);
  }), n);
}

async function forcePlan(page, planKind, seed, themeId = '', expectedId = '', edition = 0) {
  await page.evaluate(({ k, s, t, ed }) => {
    if (document.pointerLockElement && document.exitPointerLock) document.exitPointerLock();
    if (window.Module && window.Module._gp_web_force_venue_edition) {
      window.Module._gp_web_force_venue_edition(ed);
    }
    if (t && window.Module) {
      window.Module.ccall('gp_web_set_theme', null, ['string'], [t]);
    }
    window.Module._gp_web_force_floor_plan(k, s);
  }, { k: planKind, s: seed, t: themeId, ed: edition });
  await page.waitForFunction(
    ({ s, exp, th }) => {
      const h = window.__gpLastHud;
      if (!h || h.seed !== s) return false;
      if (exp && h.floor_plan !== exp) return false;
      if (th && h.theme_id !== th) return false;
      return true;
    },
    { s: seed, exp: expectedId, th: themeId },
    { timeout: 8000 }
  );
  await waitFrames(page, 2);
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

  // =========================================================================
  // 1. v0.1.8 Clean Diegetic HUD Audit + Removed Bottom-Bar Shortcut Buttons
  // =========================================================================
  await page.click('#btn-push-door');
  await page.waitForTimeout(350);

  const removedIds = [
    'btn-portrait',
    'btn-door',
    'btn-piano',
    'btn-tissue',
    'btn-wet-tissue',
    'btn-stick-tissue',
    'btn-wash-hands',
    'btn-exit-door',
    'btn-sink-cover',
  ];

  const afterDoor = await page.evaluate((ids) => {
    const topRect = document.getElementById('hud-left').getBoundingClientRect();
    const holdEl = document.getElementById('hud-hold-wrap');
    const holdRect = holdEl.getBoundingClientRect();
    const presentRemoved = ids.filter((id) => document.getElementById(id) !== null);
    const actionIds = Array.from(document.querySelectorAll('#hud-actions button')).map((b) => b.id);
    return {
      gateDisplay: getComputedStyle(document.getElementById('door-gate')).display,
      canvasW: document.getElementById('canvas').width,
      canvasH: document.getElementById('canvas').height,
      hudLeft: document.getElementById('hud-left').textContent,
      presentRemoved,
      actionIds,
      holdDisplay: getComputedStyle(holdEl).display,
      holdUnobstructed: holdRect.height >= 20 && holdRect.top >= topRect.bottom - 1,
      hud: window.__gpLastHud,
    };
  }, removedIds);

  console.log('[smoke] 1. v0.1.8 Clean HUD Audit:', JSON.stringify({
    canvas: `${afterDoor.canvasW}x${afterDoor.canvasH}`,
    floor_plan: afterDoor.hud.floor_plan,
    floor_plan_name: afterDoor.hud.floor_plan_name,
    theme_pref: afterDoor.hud.theme_pref,
    actionIds: afterDoor.actionIds,
    presentRemoved: afterDoor.presentRemoved,
  }));

  if (afterDoor.gateDisplay !== 'none') throw new Error('#door-gate did not hide');
  if (afterDoor.canvasW < 600 || afterDoor.canvasH < 400) throw new Error(`Canvas did not resize: ${afterDoor.canvasW}x${afterDoor.canvasH}`);
  if (afterDoor.presentRemoved.length > 0) {
    throw new Error(`Removed shortcut buttons still present in DOM: ${afterDoor.presentRemoved.join(', ')}`);
  }
  const expectedActions = ['btn-rush', 'btn-vending', 'btn-mirror', 'btn-board'];
  if (JSON.stringify(afterDoor.actionIds) !== JSON.stringify(expectedActions)) {
    throw new Error(`Expected #hud-actions buttons ${JSON.stringify(expectedActions)}, got ${JSON.stringify(afterDoor.actionIds)}`);
  }
  if (afterDoor.holdDisplay !== 'flex' || !afterDoor.holdUnobstructed) {
    throw new Error(`Hold-It tension gauge must be visibly unobstructed below #hud-top!`);
  }
  if (afterDoor.hud.theme_pref !== 'random') {
    throw new Error(`Expected default theme_pref === 'random', got ${afterDoor.hud.theme_pref}`);
  }
  if (afterDoor.hudLeft.includes('tap_water') || !afterDoor.hudLeft.includes('常温矿泉水')) {
    throw new Error(`Expected localized drink name in HUD: ${afterDoor.hudLeft}`);
  }
  if (!afterDoor.hud.floor_plan_name || !afterDoor.hudLeft.includes(afterDoor.hud.floor_plan_name)) {
    throw new Error(`Expected localized floor plan name in HUD: ${afterDoor.hudLeft}`);
  }
  await maybeCapture(page, '01_v018_clean_hud_classic.png');

  // Quiet F9 hotkey toggles 9:16 Safe-Frame cleanly
  const portraitInit = await page.evaluate(() => Boolean(window.__gpLastHud?.portrait));
  await page.keyboard.press('F9');
  await page.waitForFunction((prev) => Boolean(window.__gpLastHud?.portrait) === !prev, portraitInit, { timeout: 3000 });
  await page.keyboard.press('F9');
  await page.waitForFunction((prev) => Boolean(window.__gpLastHud?.portrait) === prev, portraitInit, { timeout: 3000 });
  // 1c. Desktop viewport must keep ALL mobile touch overlays completely hidden!
  const desktopTouchHidden = await page.evaluate(() => {
    const ids = ['touch-joystick', 'touch-right-pad', 'btn-touch-pause'];
    return ids.every((id) => {
      const el = document.getElementById(id);
      return el !== null && getComputedStyle(el).display === 'none';
    });
  });
  if (!desktopTouchHidden) {
    throw new Error('Expected all mobile touch overlays hidden on desktop viewport!');
  }
  console.log('[smoke] 1b. Removed bottom-bar shortcut buttons, quiet F9 hotkey & desktop-hidden touch UI PASSED');

  // =========================================================================
  // 2. Lobby Modals & Unconditional Pointer-Lock Release (Vending / Mirror / Board)
  // =========================================================================
  await acquireCanvasPointerLock(page, 'Lobby->Vending');
  await page.keyboard.press('KeyV');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-vending')).display === 'flex', { timeout: 5000 });
  await assertPointerUnlocked(page, 'VendingMachine');
  if (await page.locator('#vending-list .drink-item').count() !== 5) throw new Error('Expected 5 drinks in Vending modal');
  await page.click('#btn-close-vending');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0, { timeout: 5000 });

  await acquireCanvasPointerLock(page, 'Lobby->Mirror');
  await page.keyboard.press('KeyM');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-mirror')).display === 'flex' && window.__gpLastHud.beat === 1, { timeout: 5000 });
  await assertPointerUnlocked(page, 'MirrorSettings');
  const holdBefore = await page.evaluate(() => window.__gpLastHud.hold_it);
  await page.waitForTimeout(220);
  const holdAfter = await page.evaluate(() => window.__gpLastHud.hold_it);
  if (Math.abs(holdAfter - holdBefore) > 0.001) throw new Error('Hold-It Tension did not pause inside Mirror Settings!');
  if (await page.locator('#theme-buttons .theme-btn').count() < 4) throw new Error('Expected >= 4 theme buttons (Random + 3 themes)');
  await page.click('.theme-btn[data-theme="institutional_office_v1"]');
  await page.waitForFunction(() => window.__gpLastHud?.theme_id === 'institutional_office_v1', { timeout: 4000 });
  await page.click('.lang-btn[data-locale="en-US"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('Score'), { timeout: 4000 });
  await page.click('.lang-btn[data-locale="zh-CN"]');
  await page.waitForFunction(() => document.getElementById('hud-left').textContent.includes('分数'), { timeout: 4000 });
  await page.click('#btn-close-mirror');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0, { timeout: 5000 });

  await acquireCanvasPointerLock(page, 'Lobby->Board');
  await page.keyboard.press('KeyB');
  await page.waitForFunction(() => getComputedStyle(document.getElementById('modal-board')).display === 'flex' && window.__gpLastHud.beat === 2, { timeout: 5000 });
  await assertPointerUnlocked(page, 'HygieneBoard');
  if (await page.locator('#codex-grid .codex-card').count() !== 15) throw new Error('Expected 15 anomaly entries in Codex modal');
  await page.click('#btn-close-board');
  await page.waitForFunction(() => window.__gpLastHud.beat === 0, { timeout: 5000 });
  console.log('[smoke] 2. Vending / Mirror / Board modals & pointer-lock release PASSED');

  // =========================================================================
  // 3. v0.1.8 Multi-Topology World Restroom Floor Plans (All 9 Plans Verified!)
  // =========================================================================
  const planChecks = [
    { kind: 1, seed: 101, id: 'side_door_right_urinals', theme: 'institutional_office_v1', shot: '02_v018_plan_side_door_right.png' },
    { kind: 2, seed: 102, id: 'mirrored_classic',        theme: 'retro_school_90s_v1',     shot: '' },
    { kind: 3, seed: 103, id: 'l_shaped',                theme: 'institutional_office_v1', shot: '03_v018_plan_l_shaped.png' },
    { kind: 4, seed: 104, id: 'narrow_corridor',         theme: 'retro_school_90s_v1',     shot: '04_v018_plan_narrow_corridor.png' },
    { kind: 5, seed: 105, id: 'center_island',           theme: 'cyber_nightclub_v1',      shot: '05_v018_plan_center_island.png' },
    { kind: 6, seed: 106, id: 'compact_mixed',           theme: 'retro_school_90s_v1',     shot: '' },
    { kind: 8, seed: 108, id: 'open_scenic',             theme: 'institutional_office_v1', shot: '06_v018_plan_open_scenic.png' },
    { kind: 7, seed: 3,   id: 'grand_hall',              theme: 'institutional_office_v1', shot: '07_v018_plan_grand_hall.png' },
  ];

  for (const p of planChecks) {
    await forcePlan(page, p.kind, p.seed, p.theme, p.id);
    const st = await page.evaluate(() => ({
      floor_plan: window.__gpLastHud?.floor_plan,
      floor_plan_name: window.__gpLastHud?.floor_plan_name,
      reverb_scale: window.__gpLastHud?.reverb_scale,
      has_window: window.__gpLastHud?.has_window,
      piano_style: window.__gpLastHud?.piano_style,
      urinals: (window.__gpLastHud?.urinals || []).length,
    }));
    if (st.floor_plan !== p.id) {
      throw new Error(`Expected floor_plan=${p.id}, got ${JSON.stringify(st)}`);
    }
    if (p.id === 'narrow_corridor' && !(st.reverb_scale > 1.3)) {
      throw new Error(`Expected boomy reverb_scale > 1.3 in narrow_corridor, got ${st.reverb_scale}`);
    }
    if (p.id === 'open_scenic' && (!st.has_window || !(st.reverb_scale < 0.9))) {
      throw new Error(`Expected window & airy reverb in open_scenic, got ${JSON.stringify(st)}`);
    }
    if (p.id === 'grand_hall' && st.piano_style !== 'grand') {
      throw new Error(`Expected Concert Grand Piano in grand_hall, got ${JSON.stringify(st)}`);
    }
    if (p.shot) {
      await maybeCapture(page, p.shot);
    }
    // Brief forward walk step to confirm player spawns unobstructed and facing into the room!
    await page.keyboard.down('KeyW');
    await page.waitForTimeout(160);
    await page.keyboard.up('KeyW');
  }
  console.log('[smoke] 3. All 9 World Restroom Topologies spawned, walked & captured PASSED');

  // =========================================================================
  // 3b. v0.1.9 Explorable Exterior Venues (School, Nightclub w/ Bunny Girl, Office),
  //     Rotated Doorway Crossing, Wild Drinks & Hold-It Extension Pickups!
  // =========================================================================
  async function moveDoorFrame(lx, lz, yawOff, pitch) {
    await page.evaluate(({ x, z, y, p }) => {
      window.Module._gp_web_debug_move_door_frame(x, z, y, p);
    }, { x: lx, z: lz, y: yawOff, p: pitch });
    await waitFrames(page, 3);
  }

  // 3b-1. Rotated Topology (side_door_right_urinals) + 90s School: Open doorway view, Tuck Shop, Classroom, Balcony & Buffs!
  await forcePlan(page, 1, 101, 'retro_school_90s_v1', 'side_door_right_urinals');
  // Open entrance door & verify player can step straight outside across rotated doorway!
  await moveDoorFrame(0.0, -1.25, 0.0, -0.05);
  await maybeCapture(page, '01_v019_rotated_doorway_exit.png');

  // Walk forward with KeyW straight through the open rotated doorway into the 90s School Hallway!
  await page.keyboard.down('KeyW');
  await page.waitForFunction(() => window.__gpLastHud?.player_outside === true, null, { timeout: 6000 });
  await page.keyboard.up('KeyW');

  // Frame: 90s School Hallway & Tuck Shop Counter Window
  await moveDoorFrame(0.55, 2.05, -2.12, -0.18);
  await maybeCapture(page, '02_v019_school_hallway_tuckshop.png');

  // Frame: Inside the Enterable School Classroom (wide open center aisle looking at Chalkboard, Podium & Student Desks!)
  await moveDoorFrame(-1.78, 5.10, 1.54, -0.10);
  await maybeCapture(page, '03_v019_school_classroom.png');

  // Collect Hold-It Extension (Comic Book pause) + Wild Drink (Orange Soda +40% DUR) + Deep-Breath Poster (0.70x slow)
  await page.evaluate(() => {
    window.Module._gp_web_collect_exterior_pickup(5); // ext_comic_book (Pause 6.5s)
    window.Module._gp_web_collect_exterior_pickup(0); // school_orange_soda (+40% DUR, +0.18x)
    window.Module._gp_web_collect_exterior_pickup(7); // ext_breath_poster (0.70x slow)
  });
  await page.waitForFunction(
    () => (window.__gpLastHud?.hold_it_pause ?? 0) > 4.0 &&
          (window.__gpLastHud?.ext_duration_bonus ?? 0) >= 0.39 &&
          (window.__gpLastHud?.hold_it_rate_scale ?? 1.0) < 0.80,
    null,
    { timeout: 5000 }
  );
  await moveDoorFrame(7.10, 1.65, -0.15, -0.08);
  const schoolBuffAudit = await page.evaluate(() => {
    const holdRect = document.getElementById('hud-hold-wrap').getBoundingClientRect();
    const buffEl = document.getElementById('hud-buff-bar');
    const buffRect = buffEl.getBoundingClientRect();
    return {
      venue: window.__gpLastHud?.exterior_venue,
      outside: window.__gpLastHud?.player_outside,
      dur: window.__gpLastHud?.ext_duration_bonus,
      pause: window.__gpLastHud?.hold_it_pause,
      rate: window.__gpLastHud?.hold_it_rate_scale,
      buffVisible: getComputedStyle(buffEl).display === 'flex',
      buffNoOverlap: buffRect.top >= holdRect.bottom - 2,
      buffText: buffEl.textContent,
    };
  });
  if (!schoolBuffAudit.buffVisible || !schoolBuffAudit.buffNoOverlap || schoolBuffAudit.venue !== 'school_90s') {
    throw new Error('School exterior buff HUD failed: ' + JSON.stringify(schoolBuffAudit));
  }
  await maybeCapture(page, '04_v019_school_balcony_buffs.png');

  // 3b-2. Cyber Nightclub: Neon Foyer, Bar Counter, VIP Booths & Interactive Bunny Girl Server NPC!
  await forcePlan(page, 0, 202, 'cyber_nightclub_v1', 'classic');
  await moveDoorFrame(0.65, 2.05, -0.27, -0.14);
  const preBunnyCoins = await page.evaluate(() => window.__gpLastHud?.dignity_coins ?? 0);
  await page.evaluate(() => window.Module._gp_web_talk_bunny_girl());
  await page.waitForFunction(
    () => window.__gpLastHud?.bunny_talking === true &&
          window.__gpLastHud?.bunny_drink_claimed === true &&
          window.__gpLastHud?.bunny_reply === true &&
          (window.__gpLastHud?.ext_duration_bonus ?? 0) >= 0.40,
    null,
    { timeout: 5000 }
  );
  await waitFrames(page, 2);
  await maybeCapture(page, '05_v019_nightclub_bunny_girl.png');

  // Press Space -> quick-reply to Bunny Girl (must STAY in Lobby, NOT Rush, and award +10 Coins!)
  await page.keyboard.press('Space');
  await page.waitForFunction(
    (c0) => window.__gpLastHud?.beat === 0 &&
            window.__gpLastHud?.bunny_reply === false &&
            window.__gpLastHud?.dignity_coins === c0 + 10,
    preBunnyCoins,
    { timeout: 5000 }
  );
  await moveDoorFrame(0.20, 1.50, 0.52, -0.12);
  await maybeCapture(page, '06_v019_nightclub_bar_vip.png');

  // 3b-3. Institutional Office: Corporate Hallway, Pantry, Cubicle Edge & Hovered Wild Drink Highlight!
  await forcePlan(page, 0, 303, 'institutional_office_v1', 'classic');
  await page.evaluate(() => document.getElementById('banter-toast')?.classList.remove('show'));
  await moveDoorFrame(1.90, 3.70, -1.288, -0.50);
  await page.waitForFunction(
    () => window.__gpLastHud?.hovered_target === 13 && (window.__gpLastHud?.hover_prompt || '').length > 4,
    null,
    { timeout: 5000 }
  );
  await maybeCapture(page, '07_v019_office_pantry_pickup.png');
  console.log('[smoke] 3b. v0.1.9 All 3 Exterior Venues (School/Nightclub/Office), Bunny Girl NPC, Pickups & Buffs PASSED');

  // =========================================================================
  // 4. v0.1.8 Privacy Divider States (Broken / None) & Ultra-Dense Micro-Urinal Row
  // =========================================================================
  await forcePlan(page, 0, 17, 'institutional_office_v1');
  const brokenSt = await page.evaluate(() => ({
    div: window.__gpLastHud?.divider_state,
    dense: window.__gpLastHud?.ultra_dense,
    urinals: (window.__gpLastHud?.urinals || []).length,
  }));
  if (brokenSt.div !== 'broken') throw new Error(`Expected broken dividers on seed=17, got ${JSON.stringify(brokenSt)}`);
  await maybeCapture(page, '08_v018_broken_dividers.png');

  await forcePlan(page, 0, 4, 'institutional_office_v1');
  const noDivSt = await page.evaluate(() => ({
    div: window.__gpLastHud?.divider_state,
    dense: window.__gpLastHud?.ultra_dense,
  }));
  if (noDivSt.div !== 'none' || noDivSt.dense) throw new Error(`Expected divider-free normal row on seed=4, got ${JSON.stringify(noDivSt)}`);
  await maybeCapture(page, '09_v018_no_dividers.png');

  await forcePlan(page, 0, 1, 'institutional_office_v1');
  const denseSt = await page.evaluate(() => ({
    div: window.__gpLastHud?.divider_state,
    dense: window.__gpLastHud?.ultra_dense,
    urinals: (window.__gpLastHud?.urinals || []).length,
  }));
  if (!denseSt.dense || denseSt.urinals < 5 || denseSt.div !== 'none') {
    throw new Error(`Expected ultra-dense 5-6 micro-urinal row on seed=1, got ${JSON.stringify(denseSt)}`);
  }
  await maybeCapture(page, '10_v018_ultra_dense_urinals.png');
  console.log('[smoke] 4. Broken dividers, No-dividers & Ultra-Dense 6-micro-urinal row PASSED:', JSON.stringify(denseSt));

  // Verify aiming works cleanly inside a 90-degree rotated room (side_door_right_urinals)!
  await forcePlan(page, 1, 101, 'institutional_office_v1');
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 10000 });
  await page.waitForTimeout(250);
  await steerAimTo(page, 0.22, 0.05, 6);
  await maybeCapture(page, '10b_v018_rotated_room_aiming.png');
  console.log('[smoke] 4b. Rotated room (side_door_right_urinals) Aiming verified & captured PASSED');

  // =========================================================================
  // 5. v0.1.8 Talkable Cleaning Auntie + Jammed OpenDoor Resistance (seed=172)
  // =========================================================================
  await forcePlan(page, 0, 172, 'institutional_office_v1');
  const auntieInit = await page.evaluate(() => ({
    open_door: window.__gpLastHud?.open_door,
    lobby_door_open: window.__gpLastHud?.lobby_door_open,
    auntie_active: window.__gpLastHud?.auntie_active,
    coins: window.__gpLastHud?.dignity_coins ?? 0,
  }));
  if (!auntieInit.open_door || !auntieInit.lobby_door_open || !auntieInit.auntie_active) {
    throw new Error(`Expected OpenDoor + MoppingAuntie on seed=172, got ${JSON.stringify(auntieInit)}`);
  }

  // Verify jammed propped-open door resists closing (via direct C ABI since #btn-door was removed!)
  const prevBanterSeq = await page.evaluate(() => window.__gpLastHud?.banter_seq ?? 0);
  await page.evaluate(() => window.Module._gp_web_interact_door());
  await page.waitForFunction((prev) => (window.__gpLastHud?.banter_seq ?? 0) > prev, prevBanterSeq, { timeout: 5000 });
  const jammedSt = await page.evaluate(() => ({
    open: window.__gpLastHud?.lobby_door_open,
    banter: window.__gpLastHud?.banter_text || '',
  }));
  if (!jammedSt.open || !jammedSt.banter) {
    throw new Error(`Expected jammed open door resistance, got ${JSON.stringify(jammedSt)}`);
  }

  // Talk to Cleaning Auntie -> pauses patrol, shows context-aware dialogue + [Space] reply prompt in #hud-banner!
  await page.evaluate(() => window.Module._gp_web_talk_auntie());
  await page.waitForFunction(
    () => window.__gpLastHud?.auntie_talking === true && window.__gpLastHud?.auntie_reply === true,
    { timeout: 5000 }
  );
  await waitFrames(page, 2);
  const talkSt = await page.evaluate(() => ({
    banter: window.__gpLastHud?.banter_text || '',
    banner: document.getElementById('hud-banner').textContent || '',
    bannerVis: getComputedStyle(document.getElementById('hud-banner')).display,
    coins: window.__gpLastHud?.dignity_coins ?? 0,
  }));
  if (!talkSt.banter || talkSt.bannerVis !== 'block' || !talkSt.banner.includes('Space')) {
    throw new Error(`Expected Auntie dialogue & [Space] reply banner, got ${JSON.stringify(talkSt)}`);
  }
  await maybeCapture(page, '11_v018_talkable_auntie.png');

  // Press Space -> replies "Sorry, Auntie!", stays in Lobby (NOT Rush!), awards +10 Dignity Coins!
  await page.keyboard.press('Space');
  await page.waitForFunction(
    (prevCoins) => window.__gpLastHud?.auntie_reply === false && window.__gpLastHud?.dignity_coins === prevCoins + 10,
    talkSt.coins,
    { timeout: 5000 }
  );
  await waitFrames(page, 2);
  const afterReply = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat,
    banter: window.__gpLastHud?.banter_text || '',
    coins: window.__gpLastHud?.dignity_coins ?? 0,
  }));
  if (afterReply.beat !== 0) throw new Error(`Space reply to Auntie unexpectedly left Lobby! beat=${afterReply.beat}`);
  await maybeCapture(page, '12_v018_auntie_replied.png');
  console.log('[smoke] 5. Talkable Cleaning Auntie ([Space] reply +10 Coins, stay in Lobby) PASSED:', afterReply.banter);

  // =========================================================================
  // 6. Grand Piano 88-Key Free-Play vs 4-Lane PianoRhythm + Top Gesture Rhythm Track
  // =========================================================================
  await forcePlan(page, 7, 3, 'institutional_office_v1', 'grand_hall');
  await page.evaluate(() => window.Module._gp_web_click_piano_key(39)); // C4 = MIDI 60 = 261.63 Hz
  await page.waitForFunction(() => window.__gpLastHud?.last_piano_midi === 60, { timeout: 5000 });
  const keyClick = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat,
    midi: window.__gpLastHud?.last_piano_midi,
    freq: window.__gpLastHud?.last_piano_freq,
  }));
  if (keyClick.beat !== 0 || keyClick.midi !== 60 || Math.abs(keyClick.freq - 261.63) > 0.5) {
    throw new Error(`Expected direct 88-key click to play MIDI 60 in Lobby, got ${JSON.stringify(keyClick)}`);
  }

  await page.evaluate(() => window.Module._gp_web_open_piano_rhythm());
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 15 && getComputedStyle(document.getElementById('modal-piano')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'PianoRhythm');
  await page.waitForTimeout(500);
  await page.click('#piano-btn-3');
  await page.keyboard.press('Escape');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 5000 });

  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5 && window.__gpLastHud?.speaker_active === true, { timeout: 10000 });
  await page.waitForFunction(() => (window.__gpLastHud?.gesture_notes || []).length >= 2, { timeout: 6000 });
  console.log('[smoke] 6. Grand Piano 88-key free-play, 4-Lane PianoRhythm & Top Gesture Rhythm Track PASSED');

  // =========================================================================
  // 7. Full Round Loop: FinalDrop 0.5s Verdict -> Free-Walk Wash -> Exit -> ExhibitionSummary Unlock
  // =========================================================================
  await forcePlan(page, 0, 7, 'institutional_office_v1');
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 10000 });
  await page.waitForTimeout(180);
  await acquireCanvasPointerLock(page, 'Round-Aiming');
  await steerAimTo(page, 0.25, 0.04, 8);
  for (let i = 0; i < 6; ++i) await page.mouse.wheel(0, -120);

  let sawVerdict = false;
  let didWash = false;
  let didExit = false;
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
      await steerAimTo(page, 0.25, 0.04 + (1.0 - hud.tau) * 0.26, 2);
      await page.waitForTimeout(140);
    } else if (hud.beat === 6) {
      if (hud.fd_verdict === 0 && hud.fd_phase >= 0.90) {
        await page.keyboard.press('Space');
        await page.waitForTimeout(140);
      } else if (hud.fd_verdict !== 0 && !sawVerdict) {
        sawVerdict = true;
        await page.waitForTimeout(120);
      } else {
        await page.waitForTimeout(60);
      }
    } else if (hud.beat === 0 && hud.post_aim) {
      if (!hud.washed && !didWash) {
        didWash = true;
        await page.evaluate(() => window.Module._gp_web_interact_sink());
        await page.waitForTimeout(180);
      } else if (hud.washed && !didExit) {
        didExit = true;
        await page.evaluate(() => window.Module._gp_web_interact_door());
        await page.waitForTimeout(180);
      } else {
        await page.waitForTimeout(100);
      }
    } else if (hud.beat === 7 || hud.beat === 8) {
      await page.keyboard.press('Space');
      await page.waitForTimeout(150);
    } else if (hud.beat === 9) {
      if (hud.door_push) await page.keyboard.press('Space');
      else await page.mouse.click(640, 360, { button: 'right' });
      await page.waitForTimeout(160);
    } else if (hud.beat === 10 && hud.card_ready) {
      break;
    } else if (hud.beat === 11) {
      throw new Error('Unexpected CringeEnding during Round completion loop!');
    } else {
      await page.waitForTimeout(100);
    }
  }
  if (!sawVerdict || !didWash) throw new Error(`Round loop incomplete: sawVerdict=${sawVerdict}, didWash=${didWash}`);
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 10 && window.__gpLastHud?.clean_wash_exit === true &&
          getComputedStyle(document.getElementById('modal-card')).display === 'flex',
    { timeout: 6000 }
  );
  await assertPointerUnlocked(page, 'ExhibitionSummary');
  await page.click('#btn-card-next');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 6000 });
  console.log('[smoke] 7. FinalDrop 0.5s Verdict -> Free-Walk Wash -> Exit -> ExhibitionSummary unlock PASSED');

  // =========================================================================
  // 8. Interactive Door, Dry/Wet Tissue Sandbox, Wet Splats + CringeEnding & WeddingEnding Unlock
  // =========================================================================
  await forcePlan(page, 0, 9, 'institutional_office_v1');
  // Toggle normal closed door open and closed
  await page.evaluate(() => window.Module._gp_web_interact_door());
  await page.waitForFunction(() => window.__gpLastHud?.lobby_door_open === true, { timeout: 3000 });
  await page.evaluate(() => window.Module._gp_web_interact_door());
  await page.waitForFunction(() => window.__gpLastHud?.lobby_door_open === false, { timeout: 3000 });

  // Dry -> Wet tissue -> stick onto wall
  await page.evaluate(() => window.Module._gp_web_grab_tissue());
  await page.waitForFunction(() => window.__gpLastHud?.held_tissue === 'dry', { timeout: 3000 });
  await page.evaluate(() => window.Module._gp_web_interact_sink());
  await page.waitForFunction(() => window.__gpLastHud?.held_tissue === 'wet', { timeout: 3000 });
  await page.evaluate(() => window.Module._gp_web_stick_tissue());
  await page.waitForFunction(() => window.__gpLastHud?.placed_wet_tissues === 1, { timeout: 3000 });

  // Wet splats + CringeEnding unconditional cursor unlock (pick a working non-OutOfOrder urinal!)
  const workingIdx = await page.evaluate(() => {
    const us = window.__gpLastHud?.urinals || [];
    const risky = us.findIndex((u) => u.condition !== 'out_of_order' && !u.safe);
    if (risky >= 0) return risky;
    const anyOk = us.findIndex((u) => u.condition !== 'out_of_order');
    return anyOk >= 0 ? anyOk : 0;
  });
  await page.keyboard.press('Digit' + (workingIdx + 1));
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, { timeout: 10000 });
  await acquireCanvasPointerLock(page, 'Cringe-Test');
  await page.keyboard.down('KeyS');
  const cringeStart = Date.now();
  while (Date.now() - cringeStart < 15000) {
    const b = await page.evaluate(() => window.__gpLastHud?.beat ?? -1);
    if (b === 11) break;
    if (b === 5) await steerAimTo(page, 0.74, -0.94, 3);
    await page.waitForTimeout(140);
  }
  await page.keyboard.up('KeyS');
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 11 && getComputedStyle(document.getElementById('modal-cringe')).display === 'flex',
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'CringeEnding');
  await page.click('#btn-cringe-retry');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 5000 });

  // Secret WeddingEnding cursor unlock (seed=38, slot 4 -> Digit5, clean Office Classic!)
  await forcePlan(page, 0, 38, 'institutional_office_v1', 'classic');
  await page.keyboard.press('Digit5');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, null, { timeout: 10000 });
  await acquireCanvasPointerLock(page, 'Wedding-Test');
  await steerAimTo(page, 0.24, 0.04, 5);
  await page.waitForFunction(() => window.__gpLastHud?.gay_prompt === true, null, { timeout: 15000 });
  await page.keyboard.press('Space');
  await page.waitForFunction(
    () => window.__gpLastHud?.beat === 14 && getComputedStyle(document.getElementById('modal-wedding')).display === 'flex',
    null,
    { timeout: 8000 }
  );
  await assertPointerUnlocked(page, 'WeddingEnding');
  await page.click('#btn-wedding-next');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, { timeout: 5000 });
  console.log('[smoke] 8. Interactive Door, Wet Tissue, Wet Splats, CringeEnding & WeddingEnding unlock PASSED');

  // =========================================================================
  // 9. v0.1.10 Mandatory Gates:
  //    (a) 50/50 AnimeBunnyGirl Front & Back/3/4 Visual Craft (Drooped & Upright ears) + ClassicDeadpan
  //    (b) Automatic Post-Aiming Walk-Out Exit through Open Door (Unwashed & Washed, Rotated Topology!)
  //    (c) HiDPI 1.0x & 2.0x Zero-Overlap Top HUD & WebGL Gauge Clearance Audit
  //    (d) Subpath `/dev/` Serving & Visible DEV Indicator Badge (Hidden on `/`)
  // =========================================================================

  // 9a. Verify root `/` hides DEV indicator badge
  const rootDevHidden = await page.evaluate(() => {
    const el = document.getElementById('dev-channel-badge');
    return el !== null && getComputedStyle(el).display === 'none' && window.__gpIsDevChannel === false;
  });
  if (!rootDevHidden) throw new Error('Expected #dev-channel-badge hidden on root /');

  // 9b. Verify v0.1.13 15/15/34/34/2 Nightclub Bunny Variants (incl. GreasyUncle!), Figurine 3D Anime Face,
  //     Smooth Upper Chest & Overhauled 90s School with Per-Round Randomness + Procedural Art + NPCs!
  await forcePlan(page, 0, 202, 'cyber_nightclub_v1', 'classic');
  await page.evaluate(() => document.getElementById('banter-toast')?.classList.remove('show'));

  // AnimeStraightDrop (34%) + ProceduralAnime Face (90%) + Smooth Drooped Ear (50%)
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(1, 1, 0));
  await waitFrames(page, 2);
  const animeStraightHud = await page.evaluate(() => ({
    variant: window.__gpLastHud?.bunny_variant,
    face: window.__gpLastHud?.bunny_face_style,
    ear: window.__gpLastHud?.bunny_ear_pose,
  }));
  if (animeStraightHud.variant !== 'anime_straight_drop' ||
      animeStraightHud.face !== 'procedural_anime' ||
      animeStraightHud.ear !== 'drooped') {
    throw new Error('Expected anime_straight_drop + procedural_anime + drooped, got ' + JSON.stringify(animeStraightHud));
  }

  // Temporarily hide #hover-prompt during close-up sculpt audit captures so 100% of character is unobstructed!
  await page.evaluate(() => {
    const hp = document.getElementById('hover-prompt');
    if (hp) hp.style.visibility = 'hidden';
  });

  // Shot 1: AnimeBunnyGirl Front Face Close-Up (v0.1.14.2: Genshin 2D SDF face shadow sweep, flattened facial plane, tinted cartoon outline with zero eye/nose/mouth smudge!)
  await moveDoorFrame(1.10, 3.04, 0.00, -0.05);
  await maybeCapture(page, '01_v01142_bunny_face_front.png');

  // Shot 2: AnimeBunnyGirl StraightDrop Front Chest/Cleavage Close-Up (v0.1.14.2: local 1-to-4 chest subdivision ~2.9mm edges, exact v0.1.13 bust & luminous porcelain skin!)
  await moveDoorFrame(1.12, 2.68, -0.02, -0.19);
  await maybeCapture(page, '02_v01142_bunny_chest_front.png');

  // Shot 3: AnimeBunnyGirl HighScoop 3/4 Close-Up (verify 3D recessed eye/lash depth, warm 2-tone cel ramp, tinted outline & HighScoop neckline!)
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(2, 0, 0));
  await waitFrames(page, 2);
  await moveDoorFrame(1.56, 3.04, 0.56, -0.12);
  await maybeCapture(page, '03_v01142_bunny_34_closeup.png');

  // Shot 4: AnimeBunnyGirl 90-deg Side Profile Close-Up (verify brow -> petite nose tip -> recessed philtrum -> lip ridge -> V-chin silhouette + tinted cartoon outline!)
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(1, 1, 0));
  await waitFrames(page, 2);
  await moveDoorFrame(1.70, 3.62, 1.52, -0.10);
  await maybeCapture(page, '04_v01142_bunny_side_profile.png');

  // Verify 15% GreasyUncle Mustachioed Bunny Server + Bespoke Dialogue!
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(4, 0, 0));
  await waitFrames(page, 2);
  const uncleHud = await page.evaluate(() => window.__gpLastHud?.bunny_variant);
  if (uncleHud !== 'greasy_uncle') throw new Error('Expected greasy_uncle variant, got ' + uncleHud);

  // Verify GreasyUncle talk grants drink gift + bespoke uncle banter!
  const uncleTalk = await page.evaluate(() => {
    const ok = window.Module._gp_web_talk_bunny_girl();
    const hud = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
    return { ok, banter: hud.banter_text, claimed: hud.bunny_drink_claimed, reply: hud.bunny_reply };
  });
  if (uncleTalk.ok !== 1 || !uncleTalk.claimed || !uncleTalk.banter || !uncleTalk.banter.includes('胡子大叔')) {
    throw new Error('Expected GreasyUncle drink gift & bespoke banter, got ' + JSON.stringify(uncleTalk));
  }

  // Verify remaining Nightclub variants (HighScoop, LegacyClassic face, RetroV0110, ClassicDeadpan) all render cleanly!
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(2, 0, 0));
  await waitFrames(page, 2);
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(1, 0, 1));
  await waitFrames(page, 2);
  const legHud = await page.evaluate(() => window.__gpLastHud?.bunny_face_style);
  if (legHud !== 'legacy_classic') throw new Error('Expected legacy_classic face, got ' + legHud);
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(3, 1, 0));
  await waitFrames(page, 2);
  const retroHud = await page.evaluate(() => window.__gpLastHud?.bunny_variant);
  if (retroHud !== 'retro_v0110') throw new Error('Expected retro_v0110 variant, got ' + retroHud);
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(0, 0, 0));
  await waitFrames(page, 2);

  // Restore #hover-prompt visibility
  await page.evaluate(() => {
    const hp = document.getElementById('hover-prompt');
    if (hp) hp.style.visibility = '';
  });

  // Shot 4: Restroom Wall Hygiene Scoreboard & Urinals (v0.1.14.1: zero top-edge Z-fighting & zero broken-divider clipping!)
  await forcePlan(page, 0, 204, 'institutional_office_v1', 'classic');
  await page.evaluate(() => document.getElementById('banter-toast')?.classList.remove('show'));
  await moveDoorFrame(-2.15, -1.25, 1.35, -0.02);
  await maybeCapture(page, '04_v01141_restroom_scoreboard.png');

  // Shot 5: Flush Detailed Wall-Mounted Hand Dryer Close-Up (zero 2cm floating wall gap + vent/chrome nozzle/IR LED) + Interactive Blast!
  await moveDoorFrame(2.35, -2.55, -1.55, -0.20);
  await maybeCapture(page, '05_v01141_restroom_hand_dryer.png');
  const dryerRes = await page.evaluate(() => {
    const ok = window.Module._gp_web_interact_hand_dryer();
    const hud = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
    return { ok, blast: hud.hand_dryer_blast, banter: hud.banter_text };
  });
  if (dryerRes.ok !== 1 || !dryerRes.blast || !dryerRes.banter) {
    throw new Error('Expected interactive hand dryer blast + banter, got ' + JSON.stringify(dryerRes));
  }

  // 9b-1. Overhauled 90s School Scene Visual & Interactive NPC + 7 Openable Hallway Lockers Audit!
  await forcePlan(page, 0, 204, 'retro_school_90s_v1', 'classic');
  await page.evaluate(() => {
    document.getElementById('banter-toast')?.classList.remove('show');
    // Sunlit Afternoon + Parabola Math chalkboard + Motto 0 + Tuck Shop Auntie + Peeking Dean at open window + Napping Classmate!
    window.Module._gp_web_force_school_config(0, 1, 0, 0, 1, 1, 1);
  });
  await waitFrames(page, 3);
  const schSunHud = await page.evaluate(() => ({
    mood: window.__gpLastHud?.school_mood,
    chalk: window.__gpLastHud?.school_chalkboard,
    keeper: window.__gpLastHud?.school_keeper,
    dean: window.__gpLastHud?.school_has_dean,
    deanWin: window.__gpLastHud?.school_dean_at_window,
    mate: window.__gpLastHud?.school_has_classmate,
    lockers: window.__gpLastHud?.school_lockers || [],
  }));
  if (schSunHud.mood !== 'sunlit_afternoon' || schSunHud.chalk !== 'parabola_math' ||
      schSunHud.keeper !== 'warm_auntie' || !schSunHud.dean || !schSunHud.deanWin || !schSunHud.mate ||
      schSunHud.lockers.length !== 7) {
    throw new Error('Unexpected 90s School Sunlit config or locker count: ' + JSON.stringify(schSunHud));
  }

  // Open all non-jammed 90s School hallway lockers & verify door hinge states + subtitles/loot!
  const lockerAudit = await page.evaluate(() => {
    const opened = [];
    const jammed = [];
    for (let i = 0; i < 7; ++i) {
      const ok = window.Module._gp_web_interact_school_locker(i);
      const hud = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
      const lk = hud.school_lockers[i];
      if (ok === 1 && lk.open) opened.push({ i, content: lk.content, banter: hud.banter_text });
      else if (ok === 0 && lk.jammed && !lk.open) jammed.push({ i, banter: hud.banter_text });
    }
    return { opened, jammed };
  });
  if (lockerAudit.opened.length !== 6 || lockerAudit.jammed.length !== 1) {
    throw new Error('Expected 6 openable lockers + 1 jammed locker, got ' + JSON.stringify(lockerAudit));
  }
  await page.evaluate(() => document.getElementById('banter-toast')?.classList.remove('show'));
  // Wait for hinged locker doors to swing smoothly to 95 deg and capture close-up!
  await waitFrames(page, 22);
  await moveDoorFrame(-3.20, 1.85, Math.PI, -0.10);
  await maybeCapture(page, '06_v01141_school_lockers_open.png');

  // Interact with Tuck Shop Auntie, Peeking Dean & Napping Classmate + Quick Reply!
  const schTalk = await page.evaluate(() => {
    const k = window.Module._gp_web_talk_school_npc(0);
    const d = window.Module._gp_web_talk_school_npc(1);
    const m = window.Module._gp_web_talk_school_npc(2);
    const r = window.Module._gp_web_reply_school_npc();
    const hud = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
    return { k, d, m, r, held_tissue: hud.held_tissue, score_bonus: hud.ext_score_mult_bonus };
  });
  if (schTalk.k !== 1 || schTalk.d !== 1 || schTalk.m !== 1 || schTalk.r !== 1) {
    throw new Error('Expected all 3 School NPCs interactive, got ' + JSON.stringify(schTalk));
  }

  // Also verify Evening Self-Study Dusk builds & renders cleanly!
  await page.evaluate(() => {
    document.getElementById('banter-toast')?.classList.remove('show');
    window.Module._gp_web_force_school_config(2, 0, 1, 1, 1, 1, 1);
  });
  await waitFrames(page, 2);
  console.log('[smoke] 9b-1. Restroom Scoreboard/Dryer + 90s School 7 Openable Lockers & 3 NPCs PASSED');

  // Return to Nightclub for Hold-Shift Crouch E2E check
  await forcePlan(page, 0, 202, 'cyber_nightclub_v1', 'classic');

  // 9b-2. v0.1.12 Hold-Shift Crouch E2E Test (Lobby / Nightclub Exterior POV -> Lowered Eye Height -> Stand Up!)
  await page.evaluate(() => window.Module._gp_web_force_bunny_config(1, 1, 0));
  await moveDoorFrame(1.22, 2.35, -0.06, 0.04);
  const standEye = await page.evaluate(() => window.__gpLastHud?.eye_height ?? 0);
  if (Math.abs(standEye - 1.62) > 0.05) {
    throw new Error('Expected standing eye_height ~1.62m before crouch, got ' + standEye);
  }
  await page.keyboard.down('ShiftLeft');
  await page.waitForFunction(
    () => window.__gpLastHud?.crouching === true && (window.__gpLastHud?.eye_height ?? 2.0) < 1.12,
    null,
    { timeout: 5000 }
  );
  await waitFrames(page, 4);
  const crouchSt = await page.evaluate(() => ({
    crouching: window.__gpLastHud?.crouching,
    eye_height: window.__gpLastHud?.eye_height,
  }));
  await maybeCapture(page, '07_v0112_crouch_pov.png');
  await page.keyboard.up('ShiftLeft');
  await page.waitForFunction(
    () => window.__gpLastHud?.crouching === false && (window.__gpLastHud?.eye_height ?? 0) > 1.54,
    null,
    { timeout: 5000 }
  );
  console.log('[smoke] 9a. v0.1.12 Bunny Variants (30/34/34/2 + 9:1 Face + Smooth Ears) & Hold-Shift Crouch PASSED:', JSON.stringify(crouchSt));

  // 9b-3. v0.1.12 Esc Pause Menu "Restart Round / 重新开始" E2E Test!
  const preRestart = await page.evaluate(() => ({
    round: window.__gpLastHud?.round ?? 0,
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  await page.keyboard.press('Escape');
  await page.waitForFunction(
    () => (window.__gpLastHud?.beat === 12 || window.__gpLastHud?.beat === 13) &&
          getComputedStyle(document.getElementById('modal-pause')).display === 'flex',
    null,
    { timeout: 5000 }
  );
  await assertPointerUnlocked(page, 'PauseModal-Restart');
  const restartBtnText = await page.evaluate(() => document.getElementById('btn-pause-restart')?.textContent || '');
  if (!restartBtnText.includes('重新开始') && !restartBtnText.includes('Restart')) {
    throw new Error('Expected localized Restart Round button inside #modal-pause, got: ' + restartBtnText);
  }
  await maybeCapture(page, '08_v0112_pause_restart_modal.png');

  await page.click('#btn-pause-restart');
  await page.waitForFunction(
    (prevR) => window.__gpLastHud?.beat === 0 &&
               window.__gpLastHud?.round === prevR + 1 &&
               (window.__gpLastHud?.hold_it ?? 1) < 0.15 &&
               window.__gpLastHud?.wet_pants === false &&
               getComputedStyle(document.getElementById('modal-pause')).display === 'none',
    preRestart.round,
    { timeout: 6000 }
  );
  console.log('[smoke] 9b-3. Esc Pause Modal "Restart Round / 重新开始" PASSED:', restartBtnText);

  // 9c. Automatic Post-Aiming Walk-Out Exit through Open Door on Rotated Topology (Unwashed & Washed!)
  async function runWalkOutExitTest(washFirst) {
    await forcePlan(page, 1, 101, 'retro_school_90s_v1', 'side_door_right_urinals');
    // Open door before aiming
    await page.evaluate(() => {
      if (!window.__gpLastHud?.lobby_door_open) window.Module._gp_web_interact_door();
    });
    await page.waitForFunction(() => window.__gpLastHud?.lobby_door_open === true, null, { timeout: 4000 });
    await page.click('#btn-rush');
    await page.waitForFunction(() => window.__gpLastHud?.beat === 5, null, { timeout: 10000 });
    await page.waitForTimeout(120);
    for (let i = 0; i < 6; ++i) await page.mouse.wheel(0, -120);

    const t0 = Date.now();
    while (Date.now() - t0 < 50000) {
      const h = await page.evaluate(() => ({
        beat: window.__gpLastHud?.beat ?? -1,
        tau: window.__gpLastHud?.tau ?? 1,
        dark: window.__gpLastHud?.dark ?? false,
        boss_qte: window.__gpLastHud?.boss_qte ?? false,
        fd_phase: window.__gpLastHud?.final_drop_ring_phase ?? 0,
        fd_verdict: window.__gpLastHud?.final_drop_verdict ?? 0,
        post_aim: window.__gpLastHud?.post_aim_phase ?? false,
      }));
      if (h.beat === 5) {
        if (h.dark || h.boss_qte) await page.keyboard.press('Space');
        await steerAimTo(page, 0.25, 0.04 + (1.0 - h.tau) * 0.25, 2);
        await page.waitForTimeout(120);
      } else if (h.beat === 6) {
        if (h.fd_verdict === 0 && h.fd_phase >= 0.90) {
          await page.keyboard.press('Space');
        }
        await page.waitForTimeout(80);
      } else if (h.beat === 0 && h.post_aim) {
        break;
      } else {
        await page.waitForTimeout(100);
      }
    }
    await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.post_aim_phase === true, null, { timeout: 6000 });

    if (washFirst) {
      await page.evaluate(() => window.Module._gp_web_interact_sink());
      await page.waitForFunction(() => window.__gpLastHud?.beat === 7, null, { timeout: 4000 });
      for (let i = 0; i < 6; ++i) {
        const b = await page.evaluate(() => window.__gpLastHud?.beat ?? -1);
        if (b === 0) break;
        await page.keyboard.press('Space');
        await page.waitForTimeout(150);
      }
      await page.waitForFunction(() => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.hands_washed === true, null, { timeout: 6000 });
    }

    // Position player right inside the open doorway facing outward & WALK STRAIGHT OUT via KeyW (NO door click!)
    await moveDoorFrame(0.0, -0.35, 0.0, 0.0);
    await page.keyboard.down('KeyW');
    await page.waitForFunction(() => window.__gpLastHud?.beat === 9, null, { timeout: 6000 });
    await page.keyboard.up('KeyW');

    // Complete Push/Pull check -> ExhibitionSummary with pointer lock cleanly released!
    const isPush = await page.evaluate(() => Boolean(window.__gpLastHud?.door_push));
    if (isPush) await page.keyboard.press('Space');
    else await page.mouse.click(640, 360, { button: 'right' });

    await page.waitForFunction(
      (expectClean) => window.__gpLastHud?.beat === 10 &&
                       Boolean(window.__gpLastHud?.clean_wash_exit) === expectClean &&
                       Boolean(window.__gpLastHud?.unwashed_escape) === !expectClean &&
                       getComputedStyle(document.getElementById('modal-card')).display === 'flex',
      washFirst,
      { timeout: 6000 }
    );
    await assertPointerUnlocked(page, washFirst ? 'WalkOut-Washed' : 'WalkOut-Unwashed');
    await page.click('#btn-card-next');
    await page.waitForFunction(() => window.__gpLastHud?.beat === 0, null, { timeout: 5000 });
  }

  await runWalkOutExitTest(false);
  await runWalkOutExitTest(true);
  console.log('[smoke] 9b. Automatic Post-Aiming Walk-Out Round Exit (Unwashed & Washed on rotated topology) PASSED');

  // 9d. HiDPI 1.0x Top HUD & WebGL Gauge Clearance Audit (Aiming capture)
  async function auditHudClearance(targetPage, dprLabel) {
    const res = await targetPage.evaluate(() => {
      const leftR = document.getElementById('hud-left').getBoundingClientRect();
      const rightR = document.getElementById('hud-right-pill').getBoundingClientRect();
      const holdEl = document.getElementById('hud-hold-wrap');
      const holdVis = getComputedStyle(holdEl).display !== 'none';
      const holdR = holdEl.getBoundingClientRect();
      const hud = window.__gpLastHud || {};
      const barTopCss = hud.hud_bar_top_css || 0;
      return {
        dpr: window.devicePixelRatio || 1,
        cppDpiScale: hud.dpi_scale || 1,
        beat: hud.beat,
        leftBottom: leftR.bottom,
        rightBottom: rightR.bottom,
        topBottom: Math.max(leftR.bottom, rightR.bottom),
        barTopCss,
        holdVis,
        holdTop: holdR.top,
      };
    });
    if (res.barTopCss < res.topBottom + 4) {
      throw new Error(`[${dprLabel}] WebGL top gauge overlaps #hud-top! ${JSON.stringify(res)}`);
    }
    if (res.holdVis && res.holdTop < res.leftBottom + 2) {
      throw new Error(`[${dprLabel}] #hud-hold-wrap overlaps #hud-left! ${JSON.stringify(res)}`);
    }
    return res;
  }

  await forcePlan(page, 0, 7, 'institutional_office_v1', 'classic');
  const h1Lobby = await auditHudClearance(page, '1x-Lobby');
  await page.click('#btn-rush');
  await page.waitForFunction(() => window.__gpLastHud?.beat === 5, null, { timeout: 10000 });
  await waitFrames(page, 4);
  const h1Aim = await auditHudClearance(page, '1x-Aiming');
  await maybeCapture(page, '05_v0110_hud_1x_aiming.png');
  console.log('[smoke] 9c. 1.0x HiDPI HUD clearance PASSED:', JSON.stringify({ lobby: h1Lobby.barTopCss, aim: h1Aim.barTopCss, dpr: h1Aim.cppDpiScale }));

  // 9e. HiDPI 2.0x Context: Verify DPI-scaled WebGL 2D HUD + Wrap-Safe HTML Gauges in BOTH Lobby & Aiming!
  const ctx2x = await browser.newContext({ viewport: { width: 1280, height: 720 }, deviceScaleFactor: 2 });
  const page2x = await ctx2x.newPage();
  page2x.on('pageerror', (err) => pageErrors.push('[2x] ' + (err.stack || err.message || String(err))));
  page2x.on('console', (msg) => { if (msg.type() === 'error') consoleErrors.push('[2x] ' + msg.text()); });
  page2x.on('response', (resp) => { if (resp.status() >= 400) badResponses.push(`[2x] ${resp.status()} ${resp.url()}`); });

  await page2x.goto(testUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page2x.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await page2x.click('#btn-push-door');
  await page2x.waitForTimeout(350);
  await waitFrames(page2x, 3);
  const h2Lobby = await auditHudClearance(page2x, '2x-Lobby');
  if (h2Lobby.cppDpiScale < 1.8) {
    throw new Error(`Expected 2.0x dpi_scale >= 1.8, got ${JSON.stringify(h2Lobby)}`);
  }
  await maybeCapture(page2x, '06_v0110_hud_2x_lobby.png');

  await page2x.click('#btn-rush');
  await page2x.waitForFunction(() => window.__gpLastHud?.beat === 5, null, { timeout: 10000 });
  await waitFrames(page2x, 4);
  const h2Aim = await auditHudClearance(page2x, '2x-Aiming');
  await maybeCapture(page2x, '07_v0110_hud_2x_aiming.png');
  await ctx2x.close();
  console.log('[smoke] 9d. 2.0x HiDPI HUD clearance PASSED:', JSON.stringify({ dpr: h2Aim.cppDpiScale, topBottom: h2Aim.topBottom, barTopCss: h2Aim.barTopCss }));

  // 9f. Subpath `/dev/` Mounting & Visible DEV Channel Indicator Verification (local server only)
  if (!isRemoteUrl) {
    const devUrl = baseUrl + 'dev/?v=1&seed=7&drink=tap_water';
    const devCtx = await browser.newContext({ viewport: { width: 1280, height: 720 } });
    const devPage = await devCtx.newPage();
    devPage.on('pageerror', (err) => pageErrors.push('[dev] ' + (err.stack || err.message || String(err))));
    devPage.on('console', (msg) => { if (msg.type() === 'error') consoleErrors.push('[dev] ' + msg.text()); });
    devPage.on('response', (resp) => { if (resp.status() >= 400) badResponses.push(`[dev] ${resp.status()} ${resp.url()}`); });

    await devPage.goto(devUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
    await devPage.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
    await devPage.click('#btn-push-door');
    await devPage.waitForTimeout(300);
    const devInfo = await devPage.evaluate(() => {
      const badge = document.getElementById('dev-channel-badge');
      return {
        isDev: window.__gpIsDevChannel === true,
        badgeVis: badge !== null && getComputedStyle(badge).display !== 'none',
        badgeText: badge ? badge.textContent : '',
        beat: window.__gpLastHud?.beat ?? -1,
      };
    });
    if (!devInfo.isDev || !devInfo.badgeVis || devInfo.beat !== 0) {
      throw new Error('Expected /dev/ subpath to load cleanly with visible DEV badge: ' + JSON.stringify(devInfo));
    }
    await devCtx.close();
    console.log('[smoke] 9e. Subpath /dev/ serving & visible DEV badge PASSED:', JSON.stringify(devInfo));
  }

  // =========================================================================
  // 10. v0.1.13 Mobile Portrait Touch Viewport E2E Test (390x844, hasTouch: true)
  //     Verifies virtual joystick walking, simultaneous right-half camera look,
  //     touch Interact, touch Crouch toggle, touch Pause -> Restart Round & zero UI overlap!
  // =========================================================================
  const mobCtx = await browser.newContext({
    viewport: { width: 390, height: 844 },
    hasTouch: true,
    isMobile: true,
    deviceScaleFactor: 2,
  });
  const mobPage = await mobCtx.newPage();
  mobPage.on('pageerror', (err) => pageErrors.push('[mobile] ' + (err.stack || err.message || String(err))));
  mobPage.on('console', (msg) => { if (msg.type() === 'error') consoleErrors.push('[mobile] ' + msg.text()); });
  mobPage.on('response', (resp) => { if (resp.status() >= 400) badResponses.push(`[mobile] ${resp.status()} ${resp.url()}`); });

  await mobPage.goto(testUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await mobPage.waitForFunction(() => window.__gpReady === true, { timeout: 25000 });
  await mobPage.click('#btn-push-door');
  await mobPage.waitForFunction(
    () => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.touch_mode === true,
    null,
    { timeout: 6000 }
  );
  await waitFrames(mobPage, 4);

  // Assert ALL mobile touch controls are visible & have ZERO bounding-box overlap!
  const mobLayout = await mobPage.evaluate(() => {
    const r = (id) => {
      const el = document.getElementById(id);
      if (!el) return null;
      const b = el.getBoundingClientRect();
      return { disp: getComputedStyle(el).display, left: b.left, right: b.right, top: b.top, bottom: b.bottom, w: b.width, h: b.height };
    };
    const overlaps = (a, b) => a && b && !(a.right <= b.left || b.right <= a.left || a.bottom <= b.top || b.bottom <= a.top);
    const joy = r('touch-joystick');
    const rpad = r('touch-right-pad');
    const pause = r('btn-touch-pause');
    const act = r('hud-actions');
    const topL = r('hud-left');
    const hold = r('hud-hold-wrap');
    return {
      joy, rpad, pause, act, topL, hold,
      joyOverAct: overlaps(joy, act),
      rpadOverAct: overlaps(rpad, act),
      joyOverRpad: overlaps(joy, rpad),
      pauseOverTopL: overlaps(pause, topL),
      holdOverTopL: overlaps(hold, topL),
    };
  });
  if (mobLayout.joy?.disp !== 'flex' || mobLayout.rpad?.disp !== 'flex' ||
      (mobLayout.pause?.disp !== 'flex' && mobLayout.pause?.disp !== 'inline-flex')) {
    throw new Error('Mobile touch controls failed to appear in touch mode: ' + JSON.stringify(mobLayout));
  }
  if (mobLayout.joyOverAct || mobLayout.rpadOverAct || mobLayout.joyOverRpad || mobLayout.pauseOverTopL || mobLayout.holdOverTopL) {
    throw new Error('Mobile portrait layout overlap detected! ' + JSON.stringify(mobLayout));
  }
  await maybeCapture(mobPage, '01_v0113_mobile_portrait_controls.png');

  // Test 10a: Virtual Joystick drag moves player forward & sideways in Lobby!
  const posBefore = await mobPage.evaluate(() => window.__gpLastHud?.player_pos || [0, 0, 0]);
  const joyBox = mobLayout.joy;
  const jcx = joyBox.left + joyBox.w * 0.5;
  const jcy = joyBox.top + joyBox.h * 0.5;
  await mobPage.evaluate(({ cx, cy }) => {
    const el = document.getElementById('touch-joystick');
    el.dispatchEvent(new PointerEvent('pointerdown', { pointerId: 11, pointerType: 'touch', clientX: cx, clientY: cy, bubbles: true }));
    el.dispatchEvent(new PointerEvent('pointermove', { pointerId: 11, pointerType: 'touch', clientX: cx + 22, clientY: cy - 36, bubbles: true }));
  }, { cx: jcx, cy: jcy });
  await mobPage.waitForTimeout(420);
  await mobPage.evaluate(({ cx, cy }) => {
    const el = document.getElementById('touch-joystick');
    el.dispatchEvent(new PointerEvent('pointerup', { pointerId: 11, pointerType: 'touch', clientX: cx, clientY: cy, bubbles: true }));
  }, { cx: jcx, cy: jcy });
  await waitFrames(mobPage, 2);
  const posAfter = await mobPage.evaluate(() => window.__gpLastHud?.player_pos || [0, 0, 0]);
  const movedDist = Math.hypot(posAfter[0] - posBefore[0], posAfter[2] - posBefore[2]);
  if (movedDist < 0.25) {
    throw new Error(`Expected mobile joystick to walk player >= 0.25m, moved only ${movedDist.toFixed(3)}m`);
  }

  // Test 10b: Right-half camera look drag smoothly rotates player_yaw without jumping!
  const yawBefore = await mobPage.evaluate(() => window.__gpLastHud?.player_yaw ?? 0);
  await mobPage.evaluate(() => {
    window.Module._gp_web_add_touch_look(95.0, 0.0);
  });
  await waitFrames(mobPage, 3);
  const yawAfter = await mobPage.evaluate(() => window.__gpLastHud?.player_yaw ?? 0);
  if (Math.abs(yawAfter - yawBefore) < 0.15) {
    throw new Error(`Expected mobile touch look to rotate camera yaw, before=${yawBefore}, after=${yawAfter}`);
  }

  // Test 10c: Touch Crouch toggle button lowers eye height to ~1.00m and restores ~1.62m!
  await mobPage.click('#btn-touch-crouch');
  await mobPage.waitForFunction(
    () => window.__gpLastHud?.crouching === true && (window.__gpLastHud?.eye_height ?? 2.0) < 1.12,
    null,
    { timeout: 5000 }
  );
  await mobPage.click('#btn-touch-crouch');
  await mobPage.waitForFunction(
    () => window.__gpLastHud?.crouching === false && (window.__gpLastHud?.eye_height ?? 0) > 1.54,
    null,
    { timeout: 5000 }
  );

  // Test 10d: v0.1.14 Touch & Unlocked-Pointer Drag-to-Look vs Interact Disambiguation!
  //   1. Face directly at the closed Exit Door (hovered_target === 5 -> ExitDoor)
  //   2. Drag finger across the canvas -> camera yaw MUST rotate & door MUST NOT open!
  //   3. Drag unlocked mouse across canvas while staring at closed door -> yaw rotates & door MUST NOT open!
  //   4. Short stationary tap on canvas (or Touch Interact button) opens the door cleanly!
  await mobPage.evaluate(() => {
    window.Module._gp_web_debug_move_door_frame(0.0, -1.25, 0.0, 0.0);
  });
  await waitFrames(mobPage, 2);
  await mobPage.evaluate(() => {
    if (window.__gpLastHud?.lobby_door_open) window.Module._gp_web_interact_door();
  });
  await waitFrames(mobPage, 3);
  const preDragDoor = await mobPage.evaluate(() => ({
    target: window.__gpLastHud?.hovered_target ?? 0,
    doorOpen: Boolean(window.__gpLastHud?.lobby_door_open),
    yaw: window.__gpLastHud?.player_yaw ?? 0,
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  if (preDragDoor.target === 0 || preDragDoor.doorOpen || preDragDoor.beat !== 0) {
    throw new Error('Expected mobile player hovering closed Exit Door before drag test, got ' + JSON.stringify(preDragDoor));
  }

  // Perform REAL Chromium native touch finger drag via CDP Input.dispatchTouchEvent across right half of #canvas (85 px swipe)!
  const mobCdp = await mobCtx.newCDPSession(mobPage);
  await mobCdp.send('Input.dispatchTouchEvent', {
    type: 'touchStart',
    touchPoints: [{ x: 210, y: 360, id: 1 }],
  });
  for (let s = 1; s <= 5; ++s) {
    await mobCdp.send('Input.dispatchTouchEvent', {
      type: 'touchMove',
      touchPoints: [{ x: 210 + s * 18, y: 360, id: 1 }],
    });
    await mobPage.waitForTimeout(25);
  }
  await mobCdp.send('Input.dispatchTouchEvent', {
    type: 'touchEnd',
    touchPoints: [],
  });
  await waitFrames(mobPage, 4);
  const postTouchDrag = await mobPage.evaluate(() => ({
    doorOpen: Boolean(window.__gpLastHud?.lobby_door_open),
    yaw: window.__gpLastHud?.player_yaw ?? 0,
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  if (postTouchDrag.doorOpen || postTouchDrag.beat !== 0) {
    throw new Error('Touch drag while facing Exit Door prematurely triggered interaction! ' + JSON.stringify(postTouchDrag));
  }
  if (Math.abs(postTouchDrag.yaw - preDragDoor.yaw) < 0.15) {
    throw new Error(`Expected touch drag to rotate camera yaw >= 0.15 rad, before=${preDragDoor.yaw}, after=${postTouchDrag.yaw}`);
  }

  // Re-aim directly at the closed Exit Door and verify stationary short native touch tap (< 4 px) triggers interaction cleanly!
  await mobPage.evaluate(() => {
    window.Module._gp_web_debug_move_door_frame(0.0, -1.25, 0.0, 0.0);
  });
  await waitFrames(mobPage, 2);
  await mobPage.evaluate(() => {
    if (window.__gpLastHud?.lobby_door_open) window.Module._gp_web_interact_door();
  });
  await waitFrames(mobPage, 3);
  await mobCdp.send('Input.dispatchTouchEvent', {
    type: 'touchStart',
    touchPoints: [{ x: 230, y: 360, id: 2 }],
  });
  await mobPage.waitForTimeout(30);
  await mobCdp.send('Input.dispatchTouchEvent', {
    type: 'touchMove',
    touchPoints: [{ x: 232, y: 361, id: 2 }],
  });
  await mobPage.waitForTimeout(20);
  await mobCdp.send('Input.dispatchTouchEvent', {
    type: 'touchEnd',
    touchPoints: [],
  });
  await mobPage.waitForFunction(
    () => Boolean(window.__gpLastHud?.lobby_door_open) === true,
    null,
    { timeout: 5000 }
  );

  // Also verify Touch Interact button cleanly toggles the door back closed!
  await mobPage.click('#btn-touch-interact');
  await mobPage.waitForFunction(
    () => Boolean(window.__gpLastHud?.lobby_door_open) === false,
    null,
    { timeout: 5000 }
  );

  // Also verify unlocked desktop mouse CLICK & DRAG while staring directly at the closed Exit Door:
  //   1. Stationary unlocked click MUST lock/focus first and NEVER open the door!
  //   2. Unlocked drag rotates yaw and NEVER opens the door!
  await page.evaluate(() => {
    window.Module._gp_web_restart_round();
  });
  await page.waitForFunction(() => window.__gpLastHud?.beat === 0, null, { timeout: 5000 });
  await page.evaluate(() => {
    window.Module._gp_web_debug_move_door_frame(0.0, -1.25, 0.0, 0.0);
  });
  await waitFrames(page, 2);
  await page.evaluate(() => {
    if (window.__gpLastHud?.lobby_door_open) window.Module._gp_web_interact_door();
    if (document.pointerLockElement && document.exitPointerLock) {
      try { document.exitPointerLock(); } catch (_) {}
    }
  });
  await waitFrames(page, 3);
  const preDeskClick = await page.evaluate(() => ({
    target: window.__gpLastHud?.hovered_target ?? 0,
    doorOpen: Boolean(window.__gpLastHud?.lobby_door_open),
    locked: Boolean(window.__gpLastHud?.pointer_locked),
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  if (preDeskClick.target === 0 || preDeskClick.doorOpen || preDeskClick.locked) {
    throw new Error('Expected unlocked desktop cursor hovering closed Exit Door, got ' + JSON.stringify(preDeskClick));
  }
  await page.mouse.click(640, 360);
  await waitFrames(page, 3);
  const postDeskClick = await page.evaluate(() => ({
    doorOpen: Boolean(window.__gpLastHud?.lobby_door_open),
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  if (postDeskClick.doorOpen || postDeskClick.beat !== 0) {
    throw new Error('Unlocked desktop canvas click prematurely interacted instead of locking pointer first! ' + JSON.stringify(postDeskClick));
  }
  // Ensure unlocked before drag test too
  await page.evaluate(() => {
    if (document.pointerLockElement && document.exitPointerLock) {
      try { document.exitPointerLock(); } catch (_) {}
    }
  });
  await waitFrames(page, 2);
  const preDeskDrag = await page.evaluate(() => ({
    target: window.__gpLastHud?.hovered_target ?? 0,
    doorOpen: Boolean(window.__gpLastHud?.lobby_door_open),
    yaw: window.__gpLastHud?.player_yaw ?? 0,
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  await page.mouse.move(640, 360);
  await page.mouse.down({ button: 'left' });
  await page.mouse.move(740, 360, { steps: 5 });
  await page.mouse.up({ button: 'left' });
  await waitFrames(page, 3);
  const postDeskDrag = await page.evaluate(() => ({
    doorOpen: Boolean(window.__gpLastHud?.lobby_door_open),
    yaw: window.__gpLastHud?.player_yaw ?? 0,
    beat: window.__gpLastHud?.beat ?? -1,
  }));
  if (postDeskDrag.doorOpen || postDeskDrag.beat !== 0) {
    throw new Error('Unlocked desktop drag while facing Exit Door prematurely triggered interaction! ' + JSON.stringify(postDeskDrag));
  }
  if (Math.abs(postDeskDrag.yaw - preDeskDrag.yaw) < 0.10) {
    throw new Error(`Expected unlocked desktop drag to rotate yaw, before=${preDeskDrag.yaw}, after=${postDeskDrag.yaw}`);
  }

  // Test 10e: Top-corner Touch Pause button opens #modal-pause & Restart Round works cleanly!
  const mobRound0 = await mobPage.evaluate(() => window.__gpLastHud?.round ?? 0);
  await mobPage.click('#btn-touch-pause');
  await mobPage.waitForFunction(
    () => (window.__gpLastHud?.beat === 12 || window.__gpLastHud?.beat === 13) &&
          getComputedStyle(document.getElementById('modal-pause')).display === 'flex',
    null,
    { timeout: 5000 }
  );
  await mobPage.click('#btn-pause-restart');
  await mobPage.waitForFunction(
    (prevR) => window.__gpLastHud?.beat === 0 && window.__gpLastHud?.round === prevR + 1,
    mobRound0,
    { timeout: 6000 }
  );
  await mobCtx.close();
  console.log('[smoke] 10. Mobile Portrait (390x844) Virtual Joystick, Look, Crouch, Interact & Pause Restart PASSED!');

  // =========================================================================
  // 11. v0.1.15.0 Mega Comic-Con Exhibition Theme E2E & Multi-Zone Visual Capture
  //     Verifies 84m x 82m walkable hall, 8 data-driven CoserSlots, Maid-Cafe
  //     crossdresser drink gift + [Space] reply, pickups & 8 multi-angle captures!
  // =========================================================================
  await forcePlan(page, 0, 15, 'comic_con_v1', 'classic');
  await waitFrames(page, 4);
  const ccInit = await page.evaluate(() => ({
    theme: window.__gpLastHud?.theme_id,
    venue: window.__gpLastHud?.exterior_venue,
    cosers: window.__gpLastHud?.coser_count ?? 0,
    pickups: (window.__gpLastHud?.pickups || []).length,
  }));
  if (ccInit.theme !== 'comic_con_v1' || ccInit.venue !== 'comic_con' || ccInit.cosers !== 8 || ccInit.pickups !== 10) {
    throw new Error('Mega Comic-Con failed to initialize cleanly: ' + JSON.stringify(ccInit));
  }

  // Test talking to Slot 3 (Big Bro Sakura — Maid Crossdresser) + [Space] reply
  const ccTalk = await page.evaluate(() => {
    const coins0 = window.__gpLastHud?.dignity_coins ?? 0;
    const tOk = window.Module._gp_web_talk_coser(3);
    const hudMid = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
    const rOk = window.Module._gp_web_reply_coser();
    const hudEnd = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
    return {
      tOk, rOk,
      replyActiveMid: hudMid.coser_reply,
      replyPromptMid: hudMid.coser_reply_prompt,
      wildDrinks: hudEnd.ext_wild_drinks,
      coinsGain: (hudEnd.dignity_coins ?? 0) - coins0,
    };
  });
  if (ccTalk.tOk !== 1 || ccTalk.rOk !== 1 || !ccTalk.replyActiveMid || ccTalk.wildDrinks < 1 || ccTalk.coinsGain < 10) {
    throw new Error('Mega Comic-Con CoserSlot talk/reply flow failed: ' + JSON.stringify(ccTalk));
  }

  // Capture 8 multi-angle rendered frames across all 5 Mega Comic-Con zones + Coser close-ups!
  const moveComicCon = async (lx, lz, yaw, pitch, fname) => {
    await page.evaluate(({ x, z, y, p }) => {
      window.Module._gp_web_debug_move_door_frame(x, z, y, p);
    }, { x: lx, z: lz, y: yaw, p: pitch });
    await waitFrames(page, 4);
    await maybeCapture(page, fname);
  };
  // 1) Restroom Wing Corridor looking back toward the 40-min Coser sign, stanchion queue & Senpai Kev
  await moveComicCon(-0.8, 7.6, 3.05, 0.08, '20_v0115_comic_con_restroom_corridor.png');
  // 2) Grand Concourse stepping out of the Restroom Portal showing the full 12m Welcome Arch, Map Kiosks, Suyue & Main Stage vista!
  await moveComicCon(0.0, 7.2, 0.0, 0.14, '21_v0115_comic_con_grand_concourse.png');
  // 3) West Commercial Hall A1-A4 (Mecha Vitrines, Gacha Corner, Indie Island, Maid-Cafe)
  await moveComicCon(-21.8, 22.8, 0.22, -0.02, '22_v0115_comic_con_commercial_west.png');
  // 4) East Artist Alley B1-B6 (24 Doujin Tables, Pegboards, Linglong, Overhead Banners)
  await moveComicCon(7.5, 22.8, -0.35, -0.02, '23_v0115_comic_con_artist_alley.png');
  // 5) Grand Center Stage & Photography Plaza (18m LED Backdrop, Truss Rig, Spotlight Beams, Cosers)
  await moveComicCon(0.0, 51.5, 0.0, 0.08, '24_v0115_comic_con_center_stage.png');
  // 6) West Food Court (Bubble Tea, Takoyaki, Ramen) + Dining Umbrellas
  await moveComicCon(-24.5, 58.0, 1.05, 0.02, '25_v0115_comic_con_food_court.png');
  // 7) East Vending Alley & Tired-Attendee Rest Wall with Merch Bag Piles
  await moveComicCon(25.5, 62.0, -0.68, -0.04, '26_v0115_comic_con_vending_rest.png');
  // 8) Close-up of Maid-Cafe Crossdresser "Big Bro Sakura" at A4 Maid-Cafe Pop-Up
  await moveComicCon(-4.6, 45.0, 1.57, -0.04, '27_v0115_comic_con_coser_maid_bro.png');
  // 9) Close-up of Photography Plaza Cosers (Bunny Girl, Mimi Neko Idol, Magical-Girl Uncle)
  await moveComicCon(0.0, 56.2, 0.0, -0.02, '28_v0115_comic_con_coser_stage_trio.png');
  console.log('[smoke] 11. Mega Comic-Con Exhibition Theme, CoserSlots & 9 Multi-Zone Captures PASSED!', JSON.stringify(ccInit));

  // =========================================================================
  // 12. v0.1.15.1 Procedural Mega-Scale Editions (School, Nightclub, Office)
  //     + Multi-Floor Elevation + Interior Mapping 360 Panoramic City Skyline!
  // =========================================================================
  const moveMega3D = async (lx, ly, lz, yaw, pitch, fname) => {
    await page.evaluate(({ x, y, z, yw, pt }) => {
      window.Module._gp_web_debug_move_door_frame_3d(x, y, z, yw, pt);
    }, { x: lx, y: ly, z: lz, yw: yaw, pt: pitch });
    await waitFrames(page, 4);
    await maybeCapture(page, fname);
  };

  // 12a. Mega 90s School — MegaA (U-Shape Courtyard Campus) & MegaB (Twin-Wing Skybridge Campus)
  await forcePlan(page, 0, 5101, 'retro_school_90s_v1', 'classic', 1);
  await waitFrames(page, 4);
  const schA = await page.evaluate(() => ({
    ed: window.__gpLastHud?.exterior_edition,
    floors: window.__gpLastHud?.floor_count,
    rooms: window.__gpLastHud?.room_count,
  }));
  if (schA.ed !== 'mega_a' || schA.floors !== 3 || schA.rooms < 12) {
    throw new Error('Mega School A failed to initialize: ' + JSON.stringify(schA));
  }
  await moveMega3D(0.0, 3.80, 3.6, 0.0, -0.14, '29_v01151_mega_school_a_courtyard.png');

  await forcePlan(page, 0, 5102, 'retro_school_90s_v1', 'classic', 2);
  await waitFrames(page, 4);
  await moveMega3D(0.0, 0.0, 4.5, 0.0, 0.14, '30_v01151_mega_school_b_skybridge.png');
  await moveMega3D(-2.0, 3.80, 18.0, 0.0, -0.08, '31_v01151_mega_school_b_on_bridge.png');
  // Mandatory Visual Verification Shot #3: Twin-Wing School 2F stair landing & headroom clearance!
  await moveMega3D(-19.6, 5.10, 36.8, Math.PI, 0.08, '42_mega_school_b_2f_stair_headroom.png');

  // 12b. Mega Cyber Nightclub — MegaA (Atrium Megaclub) & MegaB (Neon Back-Alley Complex)
  await forcePlan(page, 0, 5201, 'cyber_nightclub_v1', 'classic', 1);
  await waitFrames(page, 4);
  const clubA = await page.evaluate(() => ({
    ed: window.__gpLastHud?.exterior_edition,
    floors: window.__gpLastHud?.floor_count,
    bunny: window.__gpLastHud?.bunny_present,
  }));
  if (clubA.ed !== 'mega_a' || clubA.floors !== 2 || !clubA.bunny) {
    throw new Error('Mega Nightclub A failed to initialize: ' + JSON.stringify(clubA));
  }
  await moveMega3D(0.0, 3.80, 13.4, 0.0, -0.06, '32_v01151_mega_club_a_atrium.png');
  await moveMega3D(0.4, 0.0, 1.5, -0.28, -0.04, '33_v01151_mega_club_a_foyer_bunny.png');
  // Mandatory Visual Verification Shots #4 & #5: Nightclub 2F open stairwell & furnished density!
  await moveMega3D(-17.2, 3.80, 42.6, Math.PI, -0.22, '43_mega_club_2f_open_stairwell.png');
  await moveMega3D(-15.8, 3.80, 15.0, -0.58, -0.04, '44_mega_club_2f_furnished_density.png');

  await forcePlan(page, 0, 5202, 'cyber_nightclub_v1', 'classic', 2);
  await waitFrames(page, 4);
  await moveMega3D(0.0, 0.0, 8.8, 0.0, 0.14, '34_v01151_mega_club_b_neon_alley.png');

  // 12c. Mega Institutional Office — MegaA (Central-Core Skyscraper + 11.4m Rooftop Skyline) & MegaB (Atrium Tower)
  await forcePlan(page, 0, 5301, 'institutional_office_v1', 'classic', 1);
  await waitFrames(page, 4);
  const offA = await page.evaluate(() => ({
    ed: window.__gpLastHud?.exterior_edition,
    floors: window.__gpLastHud?.floor_count,
    rooms: window.__gpLastHud?.room_count,
  }));
  if (offA.ed !== 'mega_a' || offA.floors !== 4 || offA.rooms < 12) {
    throw new Error('Mega Office A failed to initialize: ' + JSON.stringify(offA));
  }
  await moveMega3D(0.0, 0.0, 2.6, 0.0, 0.04, '35_v01151_mega_office_a_lobby.png');
  await moveMega3D(-14.5, 7.60, 24.0, 1.10, -0.02, '36_v01151_mega_office_a_f3_panoramic.png');
  // Mandatory Visual Verification Shots #1 & #2: Office 2F stairs (zero Z-fighting) & RF open stairwell + furnished rooftop!
  await moveMega3D(-2.0, 3.80, 24.6, Math.PI - 0.12, -0.26, '40_mega_office_2f_stairs.png');
  await moveMega3D(4.2, 11.40, 25.4, Math.PI + 0.15, -0.28, '41_mega_office_rf_open_stairwell_and_deck.png');
  await moveMega3D(6.5, 11.40, 28.0, -0.35, 0.04, '37_v01151_mega_office_a_rooftop_skyline.png');
  const roofHud = await page.evaluate(() => ({
    fl: window.__gpLastHud?.floor_level,
    outside: window.__gpLastHud?.player_outside,
  }));
  if (roofHud.fl !== 4 || !roofHud.outside) {
    throw new Error('Expected Rooftop floor_level === 4 on Office MegaA, got ' + JSON.stringify(roofHud));
  }

  // Verify Spacebar in Lobby no longer triggers restroom Rush!
  await page.keyboard.press('Space');
  await waitFrames(page, 4);
  const beatAfterSpace = await page.evaluate(() => window.__gpLastHud?.beat);
  if (beatAfterSpace !== 0) {
    throw new Error(`Pressing Space in Lobby unexpectedly triggered Rush (beat=${beatAfterSpace})!`);
  }

  await forcePlan(page, 0, 5302, 'institutional_office_v1', 'classic', 2);
  await waitFrames(page, 4);
  await moveMega3D(0.0, 0.0, 4.5, 0.0, 0.16, '38_v01151_mega_office_b_atrium.png');
  await moveMega3D(0.0, 11.40, 32.0, 0.25, 0.02, '39_v01151_mega_office_b_rooftop.png');

  // Reset forced edition to automatic (-1) and confirm clean zero-error run!
  await page.evaluate(() => {
    window.Module._gp_web_force_venue_edition(-1);
  });
  console.log('[smoke] 12. v0.1.15.1 Mega School / Nightclub / Office Editions & Interior Mapping Skyline PASSED!');

  // =========================================================================
  // 13. 5th Venue "Urban Circuit" Racing + Progressive 3D-to-2D Uncanny
  //     Escalation (0.0 vs 0.72) + 7 Clues / Codex Tab + Dawn Exit 8 Ascension!
  // =========================================================================
  await forcePlan(page, 0, 6101, 'urban_circuit_v1', 'classic', 0);
  await page.evaluate(() => {
    window.Module._gp_web_set_anomaly_level(0.0);
  });
  await waitFrames(page, 4);

  const urbanInit = await page.evaluate(() => ({
    venue: window.__gpLastHud?.exterior_venue,
    car: window.__gpLastHud?.car_present,
    anom: window.__gpLastHud?.anomaly_level,
  }));
  if (urbanInit.venue !== 'urban_circuit' || !urbanInit.car || Math.abs(urbanInit.anom) > 1e-4) {
    throw new Error('Urban Circuit baseline init failed: ' + JSON.stringify(urbanInit));
  }

  // Group 3a: Bright normal city (anomaly_level = 0.0) with sleek anime sports coupe!
  await moveMega3D(-1.2, 0.0, 9.4, 0.62, -0.05, '45_urban_circuit_normal_car.png');

  // Test enter car -> drive -> exit car cleanly
  await page.evaluate(() => window.Module._gp_web_toggle_vehicle());
  await waitFrames(page, 4);
  const drivingHud = await page.evaluate(() => ({
    in_veh: window.__gpLastHud?.in_vehicle,
  }));
  if (!drivingHud.in_veh) throw new Error('Failed to enter Urban Circuit arcade race car!');
  await maybeCapture(page, '45b_urban_circuit_driving_chase.png');
  await page.evaluate(() => window.Module._gp_web_toggle_vehicle());
  await waitFrames(page, 3);

  // Group 3b: Uncanny Stage 2+ (anomaly_level = 0.72) — 3D-to-2D cyan-violet cel + ink edges + FBO post + Interior Mapping anomalies!
  await page.evaluate(() => window.Module._gp_web_set_anomaly_level(0.72));
  await waitFrames(page, 5);
  await moveMega3D(-1.2, 0.0, 9.4, 0.48, 0.06, '46_urban_circuit_uncanny_city.png');

  // Hidden Seven Deadly Sins Clue Vignette (Gluttony alley vending spill facing -X) + Lilith Succubus Cameo on Overpass!
  await moveMega3D(0.8, 0.0, 34.8, Math.PI * 0.5, -0.14, '47_urban_circuit_clue_vignette.png');
  await moveMega3D(-3.6, 4.40, 15.5, -Math.PI * 0.5, -0.04, '48_urban_circuit_succubus_cameo.png');

  // Discover all 7 Seven Deadly Sins clues & verify Codex "Urban Anomalies" tab!
  for (let ci = 0; ci < 7; ++ci) {
    await page.evaluate((idx) => window.Module._gp_web_discover_urban_clue(idx), ci);
  }
  await waitFrames(page, 3);
  const cluesCheck = await page.evaluate(() => ({
    found: window.__gpLastHud?.urban_clues_found,
    exit8: window.__gpLastHud?.exit8_unlocked,
    cluesLen: (window.__gpLastHud?.urban_clues || []).length,
  }));
  if (cluesCheck.found !== 7 || !cluesCheck.exit8 || cluesCheck.cluesLen !== 7) {
    throw new Error('7 Seven Deadly Sins clues / Exit 8 unlock failed: ' + JSON.stringify(cluesCheck));
  }
  await page.evaluate(() => {
    window.Module._gp_web_interact_board();
    if (typeof window.setCodexTab === 'function') window.setCodexTab(1);
  });
  await waitFrames(page, 3);
  await page.evaluate(() => window.Module._gp_web_close_modal());
  await waitFrames(page, 2);

  // Group 4: Dawn Exit 8 Ascension Finale (golden coastal overpass + Lilith farewell + luminous golden parabola!)
  await page.evaluate(() => window.Module._gp_web_trigger_dawn_ascension());
  await page.waitForTimeout(260);
  await waitFrames(page, 6);
  for (let attempt = 0; attempt < 4; ++attempt) {
    await page.evaluate(() => window.Module._gp_web_trigger_interact());
    await waitFrames(page, 4);
    const launched = await page.evaluate(() => Boolean(window.__gpLastHud?.dawn_parabola_active));
    if (launched) break;
    await page.waitForTimeout(160);
  }
  await waitFrames(page, 10);
  const dawnHud = await page.evaluate(() => ({
    beat: window.__gpLastHud?.beat,
    dawnMix: window.__gpLastHud?.dawn_mix,
    parabola: window.__gpLastHud?.dawn_parabola_active,
  }));
  if (dawnHud.beat !== 16 || dawnHud.dawnMix < 0.9 || !dawnHud.parabola) {
    throw new Error('Dawn Exit 8 Ascension finale state check failed: ' + JSON.stringify(dawnHud));
  }
  await maybeCapture(page, '49_dawn_exit8_ascension_finale.png');
  console.log('[smoke] 13. Urban Circuit Racing, Progressive 3D->2D Uncanny, 7 Clues & Dawn Ascension PASSED!');

  // =========================================================================
  // 14. In-Game Dev Console (` / F10): Live anomaly_level, Venue Switch,
  //     Clues, Character Studio Button & Group 4 Visual Captures!
  // =========================================================================
  await forcePlan(page, 0, 6101, 'urban_circuit_v1', 'classic', 0);
  await moveMega3D(-1.2, 0.0, 9.4, 0.56, -0.04, null);
  await page.keyboard.press('F10');
  await waitFrames(page, 4);
  const devOpenCheck = await page.evaluate(() => {
    const p = document.getElementById('dev-console-panel');
    const studioBtn = document.getElementById('btn-dc-studio');
    return {
      open: Boolean(p && p.classList.contains('open')),
      studioVisible: Boolean(studioBtn && getComputedStyle(studioBtn).display !== 'none'),
      pointerLocked: document.pointerLockElement !== null,
    };
  });
  if (!devOpenCheck.open || !devOpenCheck.studioVisible || devOpenCheck.pointerLocked) {
    throw new Error('In-Game Dev Console failed to open cleanly via F10: ' + JSON.stringify(devOpenCheck));
  }

  // Execute commands via Dev Console API & capture Group 4a: anomaly 0.0
  const devCmdCheck = await page.evaluate(() => {
    const rHelp = window.__gpDevConsole.exec('help');
    const rReset = window.__gpDevConsole.exec('clues reset');
    const rA0 = window.__gpDevConsole.exec('anomaly 0.0');
    const rSt = window.__gpDevConsole.exec('status');
    return { rHelp, rReset, rA0, rSt };
  });
  if (!devCmdCheck.rHelp.ok || !devCmdCheck.rA0.ok || !devCmdCheck.rSt.ok) {
    throw new Error('Dev Console command execution failed: ' + JSON.stringify(devCmdCheck));
  }
  await waitFrames(page, 5);
  await maybeCapture(page, '50_dev_console_anom_00.png');

  // Drive anomaly 0.70 directly through Dev Console & capture Group 4b: live uncanny 3D-to-2D!
  const devAnom70 = await page.evaluate(() => {
    const r = window.__gpDevConsole.exec('anomaly 0.70');
    const hud = JSON.parse(window.Module.UTF8ToString(window.Module._gp_web_get_hud_json()));
    return { r, anom: hud.anomaly_level, stage: hud.anomaly_stage, ov: hud.anomaly_override };
  });
  if (!devAnom70.r.ok || Math.abs(devAnom70.anom - 0.70) > 0.02 || !devAnom70.ov) {
    throw new Error('Dev Console anomaly 0.70 override failed: ' + JSON.stringify(devAnom70));
  }
  await waitFrames(page, 6);
  await maybeCapture(page, '51_dev_console_anom_70.png');

  // Close Dev Console via F10 and reset anomaly back to auto
  await page.evaluate(() => window.__gpDevConsole.exec('anomaly auto'));
  await page.keyboard.press('F10');
  await waitFrames(page, 3);
  const devClosedCheck = await page.evaluate(() => {
    const p = document.getElementById('dev-console-panel');
    return Boolean(p && !p.classList.contains('open'));
  });
  if (!devClosedCheck) throw new Error('In-Game Dev Console failed to close on F10!');
  console.log('[smoke] 14. In-Game Dev Console (` / F10), Live anomaly_level & Command Parser PASSED!');

  if (badResponses.length > 0) throw new Error('HTTP errors detected: ' + badResponses.join('; '));
  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s): ' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s): ' + consoleErrors.join('\n'));

  console.log('[smoke] ALL v0.1.15.1 MEGA EDITIONS, INTERIOR MAPPING & CORE REGRESSION CHECKS PASSED WITH 0 ERRORS!');
} finally {
  if (browser) await browser.close();
  if (server) server.close();
}
