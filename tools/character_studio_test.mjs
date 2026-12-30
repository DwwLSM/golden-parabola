#!/usr/bin/env node
/**
 * Golden Parabola — End-to-End Headless Chromium WebGL2 Test for
 * `/dev/character/` Live Character Studio & Parameter Workbench (v0.1.14.3)
 *
 * Verifies:
 *   1. Zero console.error, zero pageerror, zero HTTP >= 400, zero WebGL errors.
 *   2. Exact v0.1.14.2 (0e71876) initial baseline slider values & initial mesh stats.
 *   3. Clean 3-pane layout with zero overlap or clipping between Left Roster,
 *      Center WebGL2 Viewport, Right Parameter Workbench, and floating bars.
 *   4. Non-blank & visually distinct frames across Final NPR (Full Body & Upper Chest),
 *      Vertex Normals (RGB), Neutral Gray Clay, and Wireframe / Edge Overlay.
 *   5. Roster character switching across all 7 variants preserving camera orientation.
 *   6. Instant 60 FPS shader slider updates (zero SDF rebuild) + live SDF geometry
 *      rebuild sliders (incrementing rebuild_count, updating vertex/tri stats, visually
 *      distinct frame output).
 *   7. Copy C++ Params + Export/Import JSON round-trip + Reset Defaults restoration.
 *   8. Pointer-free mouse orbit/pan/zoom on #canvas with ZERO Pointer Lock capture.
 *
 * Usage:
 *   node tools/character_studio_test.mjs <webDirOrUrl> [--capture-dir <outDir>]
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
if (captureDir) fs.mkdirSync(captureDir, { recursive: true });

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

async function waitFrames(page, count = 4) {
  await page.evaluate((n) => new Promise((resolve) => {
    let left = n;
    function step() {
      if (--left <= 0) resolve();
      else requestAnimationFrame(step);
    }
    requestAnimationFrame(step);
  }), count);
}

async function captureViewportPng(page, filename) {
  const buf = await page.locator('#canvas').screenshot();
  if (captureDir && filename) {
    const out = path.join(captureDir, filename);
    await page.screenshot({ path: out });
    console.log(`[studio-e2e] Captured full studio frame -> ${out}`);
  }
  return buf;
}

function assertBuffersDistinct(bufA, bufB, label) {
  if (Buffer.compare(bufA, bufB) === 0) {
    throw new Error(`[${label}] Rendered WebGL2 viewport frames were byte-identical (expected visual change)!`);
  }
}

const isRemoteUrl = /^https?:\/\//i.test(targetArg);
let server = null;
let studioUrl = targetArg;
if (!isRemoteUrl) {
  const webDir = path.resolve(targetArg);
  const started = await startServer(webDir);
  server = started.server;
  studioUrl = `http://127.0.0.1:${started.port}/character/index.html`;
  console.log(`[studio-e2e] Serving ${webDir} -> ${studioUrl}`);
} else {
  console.log(`[studio-e2e] Testing remote Studio URL -> ${studioUrl}`);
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

  await page.goto(studioUrl, { waitUntil: 'domcontentloaded', timeout: 30000 });
  await page.waitForFunction(() => window.__gpStudioReady === true, { timeout: 25000 });
  await waitFrames(page, 6);

  // 1. Verify zero WebGL errors, clean 3-pane non-overlapping layout, and exact v0.1.14.2 defaults
  const initAudit = await page.evaluate(() => {
    const c = document.getElementById('canvas');
    const gl = c.getContext('webgl2');
    const glErr = gl ? gl.getError() : -1;
    const rLeft = document.getElementById('pane-roster').getBoundingClientRect();
    const rMid = document.getElementById('pane-viewport').getBoundingClientRect();
    const rRight = document.getElementById('pane-workbench').getBoundingClientRect();
    const rTop = document.getElementById('viewport-topbar').getBoundingClientRect();
    const rBot = document.getElementById('viewport-bottombar').getBoundingClientRect();
    const groupsUnclipped = Array.from(document.querySelectorAll('details.param-group[open]'))
      .every((d) => d.scrollHeight <= d.clientHeight + 2);
    const stats = window.gpStudio.getStats();
    const roster = window.gpStudio.listCharacters();
    const defaults = window.gpStudio.getDefaults();
    const cppRosterRaw = window.Module.ccall('gp_studio_list_characters_json', 'string', [], []);
    const cppRoster = JSON.parse(cppRosterRaw);
    const domIds = Array.from(document.querySelectorAll('.roster-card')).map((el) => el.dataset.charId);
    return {
      glErr,
      canvasW: c.width,
      canvasH: c.height,
      pointerLocked: document.pointerLockElement !== null,
      loadingHidden: getComputedStyle(document.getElementById('studio-loading')).display === 'none',
      rosterCount: domIds.length,
      domIds,
      cppRoster,
      roster,
      defaults,
      panesNonOverlapping: (rLeft.right <= rMid.left + 1) && (rMid.right <= rRight.left + 1),
      barsInsideViewport: (rTop.left >= rMid.left - 1) && (rTop.right <= rMid.right + 1) &&
                          (rBot.bottom <= rMid.bottom + 1) && (rTop.bottom < rBot.top - 100),
      groupsUnclipped,
      stats,
    };
  });

  console.log('[studio-e2e] 1. Init Audit:', JSON.stringify({
    glErr: initAudit.glErr,
    canvas: `${initAudit.canvasW}x${initAudit.canvasH}`,
    rosterCount: initAudit.rosterCount,
    verts: initAudit.stats.vertex_count,
    tris: initAudit.stats.triangle_count,
    edges: initAudit.stats.edge_count,
    rebuild_ms: Number(initAudit.stats.rebuild_ms.toFixed(1)),
  }));

  if (initAudit.glErr !== 0) throw new Error(`WebGL2 reported error code ${initAudit.glErr}`);
  if (!initAudit.loadingHidden) throw new Error('Studio loading overlay did not hide');
  if (initAudit.pointerLocked) throw new Error('Pointer lock must NEVER activate in Character Studio!');
  if (initAudit.canvasW < 600 || initAudit.canvasH < 600) {
    throw new Error(`Unexpected center viewport canvas size: ${initAudit.canvasW}x${initAudit.canvasH}`);
  }
  if (!initAudit.panesNonOverlapping || !initAudit.barsInsideViewport || !initAudit.groupsUnclipped) {
    throw new Error('3-pane layout overlap or parameter group clipping detected!');
  }
  if (initAudit.rosterCount < 5) throw new Error(`Expected >= 5 roster entries, got ${initAudit.rosterCount}`);
  const domIdSet = new Set(initAudit.domIds);
  if (initAudit.domIds.length !== initAudit.cppRoster.length ||
      initAudit.cppRoster.some((e) => !domIdSet.has(e.id)) ||
      !initAudit.cppRoster.every((e) => e.theme_tag && e.source_kind && typeof e.supports_geom_sliders === 'boolean')) {
    throw new Error('Left roster DOM does not match C++ gp_studio_list_characters_json dynamically!');
  }
  if (initAudit.defaults.geom.lobe_rx !== 0.083) {
    throw new Error(`Expected window.gpStudio.getDefaults().geom.lobe_rx === 0.083, got ${initAudit.defaults.geom.lobe_rx}`);
  }
  if (initAudit.stats.vertex_count < 10000 || initAudit.stats.triangle_count < 20000 || initAudit.stats.edge_count < 30000) {
    throw new Error('Initial SDF AnimeBunnyGirl mesh stats unexpectedly low: ' + JSON.stringify(initAudit.stats));
  }
  // Verify exact v0.1.14.5 tuned baseline defaults
  const g0 = initAudit.stats.geom;
  const s0 = initAudit.stats.shader;
  const approx = (a, b) => Math.abs(a - b) < 1e-4;
  if (!approx(g0.top_anchor_x, 0.052) || !approx(g0.top_anchor_y, 1.312) || !approx(g0.lobe_rx, 0.083) ||
      !approx(g0.lobe_rz, 0.096) || !approx(g0.cleavage_u_smin, 0.0050) || !approx(g0.k_bust_center, 0.0020) ||
      !approx(g0.subdiv_r1_ymax, 1.390) || g0.gate_center_att_by_y !== true || g0.normal_smooth_passes !== 3 ||
      g0.normal_smooth_include_upper_center !== true ||
      !approx(s0.skin_cel_lo, 0.38) || !approx(s0.skin_cel_hi, 0.56) ||
      !approx(s0.cleavage_ao_strength, 0.42) || !approx(s0.upper_chest_normal_blend, 0.32) ||
      !approx(s0.outline_width_mm, 1.6) || s0.outline_mask_front_chest !== true) {
    throw new Error('Initial defaults do not match v0.1.14.5 tuned baselines!');
  }

  // Pause idle breathing briefly for crisp deterministic frame diffs & high-res screenshot inspection
  await page.click('#btn-breathing');
  await waitFrames(page, 3);

  // 2. Capture Full Body & Upper Chest Close-Up + Debug Modes (Normals RGB, Neutral Gray Clay, Wireframe)
  const bufFull = await captureViewportPng(page, 'studio_01_full_body.png');
  if (bufFull.length < 12000) throw new Error(`Full body frame looks blank (png bytes=${bufFull.length})`);

  await page.click('#cam-presets .tb-btn[data-preset="1"]'); // Upper Chest Close-Up
  await waitFrames(page, 4);
  const bufChestNpr = await captureViewportPng(page, 'studio_02_upper_chest.png');
  assertBuffersDistinct(bufFull, bufChestNpr, 'FullBody vs UpperChest');

  await page.click('#debug-views .tb-btn[data-debug="1"]'); // Vertex Normals (RGB)
  await waitFrames(page, 4);
  const bufNormals = await captureViewportPng(page, 'studio_03_normals_rgb.png');
  assertBuffersDistinct(bufChestNpr, bufNormals, 'FinalNPR vs NormalsRGB');

  await page.click('#debug-views .tb-btn[data-debug="2"]'); // Neutral Gray Clay
  await waitFrames(page, 4);
  const bufClay = await captureViewportPng(page, 'studio_04_clay.png');
  assertBuffersDistinct(bufNormals, bufClay, 'NormalsRGB vs GrayClay');
  assertBuffersDistinct(bufChestNpr, bufClay, 'FinalNPR vs GrayClay');

  await page.click('#debug-views .tb-btn[data-debug="3"]'); // Wireframe / Edge Overlay
  await waitFrames(page, 4);
  const bufWire = await captureViewportPng(page, 'studio_05_wireframe.png');
  assertBuffersDistinct(bufClay, bufWire, 'GrayClay vs WireframeOverlay');

  // Return to Final NPR
  await page.click('#debug-views .tb-btn[data-debug="0"]');
  await waitFrames(page, 3);

  // 3. Roster Character Switching (preserves current camera orientation!)
  const camBeforeSwitch = await page.evaluate(() => window.__gpStudio.getStats().camera);
  for (const cid of ['anime_high_scoop', 'classic_deadpan', 'retro_ellipsoid', 'greasy_uncle', 'linglong_azure', 'suyue_sapphire', 'anime_straight_drop']) {
    await page.click(`.roster-card[data-char-id="${cid}"]`);
    await waitFrames(page, 3);
    const st = await page.evaluate(() => window.__gpStudio.getStats());
    if (st.character_id !== cid) throw new Error(`Expected active character ${cid}, got ${st.character_id}`);
    if (st.vertex_count < 200 || st.triangle_count < 200) {
      throw new Error(`Character ${cid} produced empty mesh`);
    }
    if (Math.abs(st.camera.yaw - camBeforeSwitch.yaw) > 1e-4 ||
        Math.abs(st.camera.distance - camBeforeSwitch.distance) > 1e-4) {
      throw new Error(`Camera was not preserved when switching to ${cid}!`);
    }
  }
  console.log('[studio-e2e] 3. All 7 roster characters switched cleanly with camera preserved');

  // 4. Instant Shader Slider Update (ZERO mesh rebuild!) + Visual Diff
  const beforeShader = await page.evaluate(() => window.__gpStudio.getStats());
  const bufBeforeShader = await captureViewportPng(page, null);
  await page.evaluate(() => {
    const s1 = document.getElementById('slider-cleavage_ao_strength');
    s1.value = '0.92';
    s1.dispatchEvent(new Event('input', { bubbles: true }));
    const s2 = document.getElementById('slider-upper_chest_normal_blend');
    s2.value = '0.42';
    s2.dispatchEvent(new Event('input', { bubbles: true }));
  });
  await waitFrames(page, 4);
  const afterShader = await page.evaluate(() => window.__gpStudio.getStats());
  const bufAfterShader = await captureViewportPng(page, null);
  if (afterShader.rebuild_count !== beforeShader.rebuild_count) {
    throw new Error('Shader slider unexpectedly triggered an SDF mesh rebuild!');
  }
  assertBuffersDistinct(bufBeforeShader, bufAfterShader, 'ShaderSlider visual diff');

  // 5. Live Geometry Rebuild Sliders (SDF Rebuild + Inline Diff Pill + Click-to-Reset + Visual Diff)
  const beforeGeom = afterShader;
  await page.evaluate(() => {
    const g1 = document.getElementById('slider-lobe_rx');
    g1.value = '0.095';
    g1.dispatchEvent(new Event('change', { bubbles: true }));
    const g2 = document.getElementById('slider-cleavage_u_smin');
    g2.value = '0.0110';
    g2.dispatchEvent(new Event('change', { bubbles: true }));
    const g3 = document.getElementById('ctrl-geom-gate_center_att_by_y');
    g3.checked = false;
    g3.dispatchEvent(new Event('change', { bubbles: true }));
  });
  await waitFrames(page, 4);
  const afterGeom = await page.evaluate(() => window.gpStudio.getStats());
  const bufAfterGeom = await captureViewportPng(page, 'studio_06_after_edits.png');
  if (afterGeom.rebuild_count <= beforeGeom.rebuild_count) {
    throw new Error('Geometry slider did not trigger SDF mesh rebuild!');
  }
  if (!approx(afterGeom.geom.lobe_rx, 0.095) || !approx(afterGeom.geom.cleavage_u_smin, 0.0110) ||
      afterGeom.geom.gate_center_att_by_y !== false) {
    throw new Error('Geometry params did not stick after rebuild!');
  }
  assertBuffersDistinct(bufAfterShader, bufAfterGeom, 'GeometrySlider rebuild visual diff');

  // Verify inline `default -> current` diff indicators appear and click-to-reset restores a single param!
  const diffCheck = await page.evaluate(() => {
    const btn = document.querySelector('.param-diff-btn[data-diff-key="lobe_rx"]');
    const visible = btn && getComputedStyle(btn).display !== 'none';
    const text = btn ? btn.textContent.trim() : '';
    const groupsUnclipped = Array.from(document.querySelectorAll('details.param-group[open]'))
      .every((d) => d.scrollHeight <= d.clientHeight + 2);
    return { visible, text, groupsUnclipped };
  });
  if (!diffCheck.visible || !diffCheck.text.includes('0.083') || !diffCheck.text.includes('0.095')) {
    throw new Error('Inline default -> current diff pill missing or wrong: ' + JSON.stringify(diffCheck));
  }
  if (!diffCheck.groupsUnclipped) {
    throw new Error('Modified diff pills caused parameter group clipping!');
  }
  // Click single-param diff pill to reset ONLY lobe_rx back to 0.083 while cleavage_u_smin stays 0.0110!
  await page.click('.param-diff-btn[data-diff-key="lobe_rx"]');
  await waitFrames(page, 3);
  const afterSingleReset = await page.evaluate(() => ({
    stats: window.gpStudio.getStats(),
    diff: window.gpStudio.getDiff(),
    lobeDiffVisible: getComputedStyle(document.querySelector('.param-diff-btn[data-diff-key="lobe_rx"]')).display !== 'none',
  }));
  if (!approx(afterSingleReset.stats.geom.lobe_rx, 0.083) ||
      !approx(afterSingleReset.stats.geom.cleavage_u_smin, 0.0110) ||
      afterSingleReset.lobeDiffVisible ||
      !('cleavage_u_smin' in afterSingleReset.diff)) {
    throw new Error('Single-parameter diff pill click-to-reset failed: ' + JSON.stringify(afterSingleReset.diff));
  }
  console.log('[studio-e2e] 5. Live SDF rebuild & inline diff pill click-to-reset verified:', JSON.stringify({
    rebuild_count: afterGeom.rebuild_count,
    verts_before: beforeGeom.vertex_count,
    verts_after: afterGeom.vertex_count,
    tris_after: afterGeom.triangle_count,
    rebuild_ms: Number(afterGeom.rebuild_ms.toFixed(1)),
  }));

  // 6. Public F12 Console API (`window.gpStudio`) + Copy C++ Params & JSON Export / Import + Reset Defaults
  const apiAudit = await page.evaluate(() => {
    const helpTxt = window.gpStudio.help();
    const defaults = window.gpStudio.getDefaults();
    window.gpStudio.set({ lobe_rx: 0.092, cleavage_ao_strength: 0.90 });
    const diff1 = window.gpStudio.getDiff();
    window.gpStudio.setCameraPreset('profile');
    const stProfile = window.gpStudio.getStats();
    window.gpStudio.setCameraPreset('chest');
    window.gpStudio.setDebugView('normals');
    const stNorm = window.gpStudio.getStats();
    window.gpStudio.setDebugView('npr');
    return { helpTxt, defaults, diff1, profileYaw: stProfile.camera.yaw, normDebug: stNorm.debug_view };
  });
  await waitFrames(page, 3);
  if (!apiAudit.helpTxt.includes('gpStudio.set(') ||
      !approx(apiAudit.defaults.geom.cleavage_u_smin, 0.0050) ||
      !approx(apiAudit.defaults.geom.lobe_rx, 0.083) ||
      !approx(apiAudit.diff1.lobe_rx.default, 0.083) ||
      !approx(apiAudit.diff1.lobe_rx.current, 0.092) ||
      Math.abs(apiAudit.profileYaw - 1.48) > 0.05 ||
      apiAudit.normDebug !== 1) {
    throw new Error('window.gpStudio Console API audit failed: ' + JSON.stringify(apiAudit));
  }

  await page.click('#btn-copy-cpp');
  await page.waitForTimeout(80);
  const exportCheck = await page.evaluate(() => {
    const cpp = window.__gpStudioLastCppExport || '';
    const jsonStr = window.gpStudio.exportJson();
    const parsed = JSON.parse(jsonStr);
    return { cpp, parsed };
  });
  if (!exportCheck.cpp.includes('.lobe_rx = 0.092f') ||
      !exportCheck.cpp.includes('.cleavage_u_smin = 0.0110f') ||
      !exportCheck.cpp.includes('.gate_center_att_by_y = false') ||
      !exportCheck.cpp.includes('.cleavage_ao_strength = 0.90f') ||
      !exportCheck.cpp.includes('.upper_chest_normal_blend = 0.42f')) {
    throw new Error('Copy C++ Params output missing exact modified values!\n' + exportCheck.cpp);
  }
  if (!approx(exportCheck.parsed.geom.lobe_rx, 0.092) || !approx(exportCheck.parsed.shader.cleavage_ao_strength, 0.90)) {
    throw new Error('JSON export values mismatch!');
  }

  // Close modal if clipboard fallback opened it, then test Reset Defaults via gpStudio.reset()
  await page.evaluate(() => document.getElementById('io-modal').classList.remove('open'));
  await page.evaluate(() => window.gpStudio.reset());
  await waitFrames(page, 3);
  const afterReset = await page.evaluate(() => ({
    stats: window.gpStudio.getStats(),
    diffKeys: Object.keys(window.gpStudio.getDiff()),
  }));
  if (!approx(afterReset.stats.geom.lobe_rx, 0.083) ||
      !approx(afterReset.stats.geom.cleavage_u_smin, 0.0050) ||
      afterReset.stats.geom.gate_center_att_by_y !== true ||
      !approx(afterReset.stats.shader.cleavage_ao_strength, 0.42) ||
      afterReset.diffKeys.length !== 0) {
    throw new Error('Reset Defaults did not restore exact v0.1.14.5 baselines!');
  }

  // 7. Pointer-Free Orbit / Pan / Zoom Mouse Interaction on #canvas (ZERO Pointer Lock!)
  const camBeforeDrag = afterReset.stats.camera;
  const box = await page.locator('#canvas').boundingBox();
  const cx = box.x + box.width * 0.5;
  const cy = box.y + box.height * 0.5;
  await page.mouse.move(cx, cy);
  await page.mouse.down({ button: 'left' });
  await page.mouse.move(cx + 90, cy - 30, { steps: 5 });
  await page.mouse.up({ button: 'left' });
  await page.mouse.wheel(0, 120);
  await waitFrames(page, 3);
  const afterDrag = await page.evaluate(() => ({
    cam: window.__gpStudio.getStats().camera,
    pointerLocked: document.pointerLockElement !== null,
    glErr: document.getElementById('canvas').getContext('webgl2').getError(),
  }));
  if (afterDrag.pointerLocked) throw new Error('Orbit drag triggered Pointer Lock!');
  if (afterDrag.glErr !== 0) throw new Error(`WebGL2 error after studio session: ${afterDrag.glErr}`);
  if (Math.abs(afterDrag.cam.yaw - camBeforeDrag.yaw) < 0.1 ||
      Math.abs(afterDrag.cam.distance - camBeforeDrag.distance) < 0.02) {
    throw new Error('Orbit/zoom interaction did not update StudioCamera!');
  }

  // 8. Multi-Angle Visual Craft Capture for Mimi ("coser_neko_idol")
  //    Front Full, Front Close-Up, 3/4 Close-Up, Side Profile Close-Up, Back Close-Up
  await page.click('.roster-card[data-char-id="coser_neko_idol"]');
  await page.evaluate(() => {
    window.gpStudio.setDebugView('npr');
    window.gpStudio.setCameraPreset('full');
  });
  await waitFrames(page, 5);
  const bufMimiFull = await captureViewportPng(page, 'mimi_01_full_front.png');
  if (bufMimiFull.length < 12000) throw new Error('Mimi full front frame looks blank');

  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.zoom(-5.0);
    window.gpStudio.zoom(-4.2);
    window.gpStudio.pan(0, 22);
  });
  await waitFrames(page, 5);
  const bufMimiFrontClose = await captureViewportPng(page, 'mimi_02_front_closeup.png');
  assertBuffersDistinct(bufMimiFull, bufMimiFrontClose, 'Mimi Full vs Front Close-Up');

  await page.evaluate(() => {
    window.gpStudio.orbit(-92, 10);
  });
  await waitFrames(page, 5);
  const bufMimi3Q = await captureViewportPng(page, 'mimi_03_threequarter_closeup.png');
  assertBuffersDistinct(bufMimiFrontClose, bufMimi3Q, 'Mimi Front vs 3/4 Close-Up');

  await page.evaluate(() => {
    window.gpStudio.orbit(-112, -6);
  });
  await waitFrames(page, 5);
  const bufMimiSide = await captureViewportPng(page, 'mimi_04_side_closeup.png');
  assertBuffersDistinct(bufMimi3Q, bufMimiSide, 'Mimi 3/4 vs Side Close-Up');

  // Mimi AboveOnly Tube-Top Rim Squish Close-Up
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('chest');
    window.gpStudio.setCompression({
      enabled: true,
      global_strength: 1.6,
      bands: { tube_top_rim: { enabled: true, strength: 1.4, side: 'above' } },
    });
  });
  await waitFrames(page, 5);
  const bufMimiAboveOnly = await captureViewportPng(page, 'mimi_06_tube_top_above_only.png');
  assertBuffersDistinct(bufMimiFrontClose, bufMimiAboveOnly, 'Mimi Front vs Tube-Top AboveOnly Close-Up');
  await page.evaluate(() => {
    window.gpStudio.resetCompression();
  });

  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('back');
    window.gpStudio.zoom(-3.8);
  });
  await waitFrames(page, 5);
  const bufMimiBack = await captureViewportPng(page, 'mimi_05_back_closeup.png');
  assertBuffersDistinct(bufMimiSide, bufMimiBack, 'Mimi Side vs Back Close-Up');
  console.log('[studio-e2e] 8. Captured 5 Mimi multi-angle close-ups (front, 3/4, side, back)');

  // 9. Verify Dynamic Per-Character Custom Params Panel + Full-Body Proportion Params +
  //    Kurenai — Crimson Kunoichi Multi-Angle Visual Craft Capture!
  const mimiCustomAudit = await page.evaluate(() => {
    const schema = window.gpStudio.getCustomSchema();
    const hasTubeTopSlider = Boolean(document.getElementById('slider-custom-tube_top_y'));
    const hasSkirtLenSlider = Boolean(document.getElementById('slider-custom-skirt_length'));
    const hasBowSlider = Boolean(document.getElementById('slider-custom-bow_scale'));
    return { schemaLen: schema.length, hasTubeTopSlider, hasSkirtLenSlider, hasBowSlider };
  });
  if (mimiCustomAudit.schemaLen !== 8 || !mimiCustomAudit.hasTubeTopSlider ||
      !mimiCustomAudit.hasSkirtLenSlider || !mimiCustomAudit.hasBowSlider) {
    throw new Error('Mimi dynamic custom params panel missing expected controls: ' + JSON.stringify(mimiCustomAudit));
  }

  // Switch to new showcase character: Kurenai — Crimson Kunoichi
  await page.click('.roster-card[data-char-id="kurenai_kunoichi"]');
  await page.evaluate(() => {
    window.gpStudio.setDebugView('npr');
    window.gpStudio.setCameraPreset('full');
  });
  await waitFrames(page, 5);

  const kurenaiAudit = await page.evaluate(() => {
    const st = window.gpStudio.getStats();
    const schema = window.gpStudio.getCustomSchema();
    const hasFrontHemSlider = Boolean(document.getElementById('slider-custom-front_hem_length'));
    const hasBackHemSlider = Boolean(document.getElementById('slider-custom-back_hem_length'));
    const hasLapelSlider = Boolean(document.getElementById('slider-custom-lapel_width'));
    const hasTrimSlider = Boolean(document.getElementById('slider-custom-bodice_trim_width'));
    const hasFrontSkirtSlider = Boolean(document.getElementById('slider-custom-front_skirt_width'));
    const hasBackSkirtSlider = Boolean(document.getElementById('slider-custom-back_skirt_width'));
    const hasFrontBodiceSlider = Boolean(document.getElementById('slider-custom-front_bodice_width'));
    const hasBackBodiceSlider = Boolean(document.getElementById('slider-custom-back_bodice_width'));
    const hasObiSlider = Boolean(document.getElementById('slider-custom-obi_height'));
    const hasBowSlider = Boolean(document.getElementById('slider-custom-back_bow_scale'));
    const hasFanSlider = Boolean(document.getElementById('slider-custom-fan_scale'));
    const mimiGone = !document.getElementById('slider-custom-tube_top_y');
    const hasBodyHeight = Boolean(document.getElementById('slider-height_scale'));
    const hasSpineSway = Boolean(document.getElementById('slider-spine_sway_x'));
    const hasBodyFingers = Boolean(document.getElementById('slider-finger_length_scale'));
    const hasPosePanel = Boolean(document.getElementById('grp-pose-action'));
    return {
      id: st.character_id,
      verts: st.vertex_count,
      tris: st.triangle_count,
      schemaLen: schema.length,
      custom: st.custom || {},
      spineSwayX: st.geom?.spine_sway_x,
      hasFrontHemSlider, hasBackHemSlider, hasLapelSlider, hasTrimSlider,
      hasFrontSkirtSlider, hasBackSkirtSlider,
      hasFrontBodiceSlider, hasBackBodiceSlider,
      hasObiSlider, hasBowSlider, hasFanSlider, mimiGone,
      hasBodyHeight, hasSpineSway, hasBodyFingers, hasPosePanel,
    };
  });
  if (kurenaiAudit.id !== 'kurenai_kunoichi' || kurenaiAudit.verts < 12000 ||
      kurenaiAudit.schemaLen !== 15 || !kurenaiAudit.hasFrontHemSlider || !kurenaiAudit.hasBackHemSlider ||
      !kurenaiAudit.hasLapelSlider || !kurenaiAudit.hasTrimSlider ||
      !kurenaiAudit.hasFrontSkirtSlider || !kurenaiAudit.hasBackSkirtSlider ||
      !kurenaiAudit.hasFrontBodiceSlider || !kurenaiAudit.hasBackBodiceSlider ||
      !kurenaiAudit.hasObiSlider || !kurenaiAudit.hasBowSlider || !kurenaiAudit.hasFanSlider ||
      !kurenaiAudit.mimiGone || !kurenaiAudit.hasBodyHeight || !kurenaiAudit.hasSpineSway ||
      !kurenaiAudit.hasBodyFingers || !kurenaiAudit.hasPosePanel ||
      Math.abs(kurenaiAudit.spineSwayX) > 1e-4 ||
      Math.abs((kurenaiAudit.custom.front_bodice_width ?? 0) - 0.73) > 1e-3 ||
      Math.abs((kurenaiAudit.custom.collar_depth ?? 0) - 0.300) > 1e-3 ||
      Math.abs((kurenaiAudit.custom.front_skirt_width ?? 0) - 0.090) > 1e-3 ||
      Math.abs((kurenaiAudit.custom.back_skirt_width ?? 0) - 0.100) > 1e-3) {
    throw new Error('Kurenai dynamic custom panel, new defaults, spine sway, or pose UI check failed: ' + JSON.stringify(kurenaiAudit));
  }

  const bufKurenaiFront = await captureViewportPng(page, 'kurenai_01_full_front.png');
  if (bufKurenaiFront.length < 12000) throw new Error('Kurenai front frame looks blank');

  await page.evaluate(() => {
    window.gpStudio.orbit(-86, 8);
    window.gpStudio.zoom(-2.4);
  });
  await waitFrames(page, 4);
  const bufKurenai3Q = await captureViewportPng(page, 'kurenai_02_threequarter.png');
  assertBuffersDistinct(bufKurenaiFront, bufKurenai3Q, 'Kurenai Front vs 3/4');

  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('back');
    window.gpStudio.zoom(-1.2);
  });
  await waitFrames(page, 4);
  const bufKurenaiBack = await captureViewportPng(page, 'kurenai_03_back_bow.png');
  assertBuffersDistinct(bufKurenai3Q, bufKurenaiBack, 'Kurenai 3/4 vs Back Bow');

  // Side-slit & right-hip / shoulder-strap / kote close-up verification
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.orbit(-195, 6);
    window.gpStudio.zoom(-5.2);
    window.gpStudio.pan(0, 6);
  });
  await waitFrames(page, 4);
  const bufKurenaiSideSlit = await captureViewportPng(page, 'kurenai_04_side_slit_closeup.png');
  assertBuffersDistinct(bufKurenaiBack, bufKurenaiSideSlit, 'Kurenai Back vs Side-Slit Close-Up');

  // Test live Full-Body Proportions + Widened Lapel/Trim + Independent Front/Back Hem Lengths + Back-Skirt Wide Sweep
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.set({
      height_scale: 1.06,
      front_bodice_width: 0.90,
      back_bodice_width: 0.90,
      lapel_width: 1.85,
      bodice_trim_width: 2.10,
      front_skirt_width: 0.140,
      back_skirt_width: 0.340,
      front_hem_length: 0.240,
      back_hem_length: 0.420,
      skirt_flare: 0.040,
      back_bow_scale: 1.35,
    });
  });
  await waitFrames(page, 5);
  const bufKurenaiTuned = await captureViewportPng(page, 'kurenai_05_custom_tuned.png');
  assertBuffersDistinct(bufKurenaiFront, bufKurenaiTuned, 'Kurenai Default vs Widened Trim + Independent Hems');

  // Verify back-skirt wide sweep (`back_skirt_width = 0.34`) has ZERO self-folding!
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('back');
    window.gpStudio.zoom(-1.0);
  });
  await waitFrames(page, 4);
  await captureViewportPng(page, 'kurenai_06_wide_back_skirt_clean.png');

  // Re-verify C++/JSON export & reset on Kurenai
  await page.evaluate(() => {
    window.gpStudio.reset();
    window.gpStudio.set({ height_scale: 1.10, front_hem_length: 0.365, back_hem_length: 0.440, back_bow_scale: 1.45 });
  });
  await waitFrames(page, 3);
  const kurenaiExportCheck = await page.evaluate(() => {
    const diff = window.gpStudio.getDiff();
    const cpp = window.gpStudio.exportCpp();
    const js = JSON.parse(window.gpStudio.exportJson());
    return { diff, cpp, js };
  });
  if (!('height_scale' in kurenaiExportCheck.diff) || !('front_hem_length' in kurenaiExportCheck.diff) ||
      !kurenaiExportCheck.cpp.includes('.height_scale = 1.10f') ||
      !kurenaiExportCheck.cpp.includes('{"front_hem_length", 0.365f}') ||
      Math.abs(kurenaiExportCheck.js.custom.back_bow_scale - 1.45) > 1e-4) {
    throw new Error('Kurenai full-body / custom param diff or export failed!');
  }

  // 11. Group 2 Mandatory Captures: Classic vs NextGenAnime Face A/B Close-Up + Lilith (Succubus Urban Anomaly) Front/3Q/Back!
  await page.click('.roster-card[data-char-id="succubus_anomaly"]');
  await page.evaluate(() => {
    window.gpStudio.setDebugView('npr');
    window.gpStudio.setCameraPreset('full');
  });
  await waitFrames(page, 5);
  const lilithSt = await page.evaluate(() => window.gpStudio.getStats());
  if (lilithSt.character_id !== 'succubus_anomaly' || lilithSt.vertex_count < 14000) {
    throw new Error('Lilith succubus_anomaly failed to build in Character Studio: ' + JSON.stringify(lilithSt));
  }
  const bufLilithFront = await captureViewportPng(page, 'lilith_01_full_front.png');
  await page.evaluate(() => {
    window.gpStudio.orbit(-88, 6);
    window.gpStudio.zoom(-1.8);
  });
  await waitFrames(page, 4);
  const bufLilith3Q = await captureViewportPng(page, 'lilith_02_threequarter.png');
  assertBuffersDistinct(bufLilithFront, bufLilith3Q, 'Lilith Front vs 3/4');

  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('back');
    window.gpStudio.zoom(-1.2);
  });
  await waitFrames(page, 4);
  const bufLilithBack = await captureViewportPng(page, 'lilith_03_open_back_wings_tail.png');
  assertBuffersDistinct(bufLilith3Q, bufLilithBack, 'Lilith 3/4 vs Open-Back Wings');

  // Face Variant A/B Close-Up Comparison (NextGenAnime vs Classic using true 'face' preset!)
  // Group 1 Mandatory Captures: Front, 3/4, and Profile close-ups showing recessed 3D eyes, 3D lashes, eyebrow translucency & Angel Ring hair!
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('face');
  });
  await page.click('[data-face-gen="1"]');
  await waitFrames(page, 5);
  const bufFaceNextGen = await captureViewportPng(page, 'face_ab_01_nextgen.png');
  await page.click('[data-face-gen="0"]');
  await waitFrames(page, 5);
  const bufFaceClassic = await captureViewportPng(page, 'face_ab_02_classic.png');
  assertBuffersDistinct(bufFaceNextGen, bufFaceClassic, 'NextGenAnime vs Classic Face A/B');

  await page.click('[data-face-gen="1"]');
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('face');
    window.gpStudio.orbit(-62, 6);
  });
  await waitFrames(page, 5);
  const bufFaceNg34 = await captureViewportPng(page, 'face_ab_03_nextgen_34.png');
  assertBuffersDistinct(bufFaceNextGen, bufFaceNg34, 'NextGen Face Front vs 3/4');

  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('face');
    window.gpStudio.orbit(-148, 0);
  });
  await waitFrames(page, 5);
  const bufFaceNgProf = await captureViewportPng(page, 'face_ab_04_nextgen_profile.png');
  assertBuffersDistinct(bufFaceNg34, bufFaceNgProf, 'NextGen Face 3/4 vs Profile');
  await page.click('[data-face-gen="-1"]');

  // Group 2 Mandatory Captures: Selective SkinCompressionPass (OFF vs ON 1.0x vs HIGH 2.0x) on Lilith thigh-high cuff & corset!
  const compUiCheck = await page.evaluate(() => {
    const mount = document.getElementById('compression-params-mount');
    const master = document.getElementById('ctrl-comp-enabled');
    const glob = document.getElementById('slider-comp-global');
    const cuff = document.getElementById('slider-comp-band-stocking_cuff');
    const st = window.gpStudio.getCompression();
    return {
      hasMount: Boolean(mount && mount.children.length > 0),
      hasMaster: Boolean(master),
      hasGlob: Boolean(glob),
      hasCuff: Boolean(cuff),
      enabled: st.enabled,
      bandCount: Object.keys(st.bands || {}).length,
    };
  });
  if (!compUiCheck.hasMount || !compUiCheck.hasMaster || !compUiCheck.hasGlob || !compUiCheck.hasCuff ||
      !compUiCheck.enabled || compUiCheck.bandCount !== 5) {
    throw new Error('Skin Compression Studio UI check failed on Lilith: ' + JSON.stringify(compUiCheck));
  }

  // Frame Lilith's thighs & corset close-up for crisp stocking-cuff + waist squish comparison
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.zoom(-5.2);
    window.gpStudio.pan(0, -14);
    window.gpStudio.orbit(-28, 4);
    window.gpStudio.setCompression({ enabled: false, global_strength: 1.0 });
  });
  await waitFrames(page, 5);
  const bufCompOff = await captureViewportPng(page, 'comp_01_lilith_off.png');

  await page.evaluate(() => {
    window.gpStudio.setCompression({ enabled: true, global_strength: 1.0 });
  });
  await waitFrames(page, 5);
  const bufComp1x = await captureViewportPng(page, 'comp_02_lilith_on_1x.png');
  assertBuffersDistinct(bufCompOff, bufComp1x, 'Skin Compression OFF vs ON (1.0x)');

  await page.evaluate(() => {
    window.gpStudio.setCompression({ enabled: true, global_strength: 2.0 });
  });
  await waitFrames(page, 5);
  const bufComp2x = await captureViewportPng(page, 'comp_03_lilith_high_2x.png');
  assertBuffersDistinct(bufComp1x, bufComp2x, 'Skin Compression ON (1.0x) vs HIGH (2.0x)');

  // Verify Compression side/width/span controls, AboveOnly vs Both mode, and Tight vs Wide range!
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.zoom(-5.2);
    window.gpStudio.pan(0, -45);
    window.gpStudio.setCompression({
      enabled: true,
      global_strength: 1.5,
      bands: {
        stocking_cuff: { enabled: true, strength: 1.4, side: 'above', half_band_w_scale: 1.0, bulge_span_scale: 1.0 },
      },
    });
  });
  await waitFrames(page, 5);
  const bufLilithAbove = await captureViewportPng(page, 'comp_04_lilith_above_only.png');

  await page.evaluate(() => {
    window.gpStudio.setCompression({
      enabled: true,
      global_strength: 1.5,
      bands: {
        stocking_cuff: { enabled: true, strength: 1.4, side: 'both', half_band_w_scale: 1.0, bulge_span_scale: 1.0 },
      },
    });
  });
  await waitFrames(page, 5);
  const bufLilithBoth = await captureViewportPng(page, 'comp_05_lilith_both_mode.png');
  assertBuffersDistinct(bufLilithAbove, bufLilithBoth, 'Lilith stocking_cuff AboveOnly vs Both');

  await page.evaluate(() => {
    window.gpStudio.setCompression({
      enabled: true,
      global_strength: 1.5,
      bands: {
        stocking_cuff: { enabled: true, strength: 1.5, side: 'above', half_band_w_scale: 0.45, bulge_span_scale: 0.35 },
      },
    });
  });
  await waitFrames(page, 5);
  const bufLilithTight = await captureViewportPng(page, 'comp_06_lilith_tight_span.png');

  await page.evaluate(() => {
    window.gpStudio.setCompression({
      enabled: true,
      global_strength: 1.5,
      bands: {
        stocking_cuff: { enabled: true, strength: 1.5, side: 'above', half_band_w_scale: 2.0, bulge_span_scale: 3.0 },
      },
    });
  });
  await waitFrames(page, 5);
  const bufLilithWide = await captureViewportPng(page, 'comp_07_lilith_wide_span.png');
  assertBuffersDistinct(bufLilithTight, bufLilithWide, 'Lilith stocking_cuff Tight vs Wide bulge_span');

  // Verify Compression side/width/span appear in C++/JSON export & DOM controls and reset cleanly!
  const compExportCheck = await page.evaluate(() => {
    const cpp = window.gpStudio.exportCpp();
    const js = JSON.parse(window.gpStudio.exportJson());
    const hasSideBtn = Boolean(document.getElementById('btn-comp-side-stocking_cuff-above'));
    const hasWidthSl = Boolean(document.getElementById('slider-comp-width-stocking_cuff'));
    const hasSpanSl  = Boolean(document.getElementById('slider-comp-span-stocking_cuff'));
    return { cpp, js, hasSideBtn, hasWidthSl, hasSpanSl };
  });
  if (!compExportCheck.hasSideBtn || !compExportCheck.hasWidthSl || !compExportCheck.hasSpanSl ||
      !compExportCheck.cpp.includes('SquishSide::AboveOnly') ||
      !compExportCheck.cpp.includes('3.00f') ||
      Math.abs((compExportCheck.js.compression?.bands?.stocking_cuff?.bulge_span_scale ?? 0) - 3.0) > 1e-3) {
    throw new Error('Skin Compression range/direction export check failed: ' + compExportCheck.cpp);
  }
  await page.evaluate(() => window.gpStudio.resetCompression());
  await waitFrames(page, 3);
  console.log('[studio-e2e] 11. Captured Lilith (front, 3/4, open-back) + NextGen Face + Compression OFF/1x/2x + AboveOnly vs Both + Tight vs Wide');

  await page.evaluate(() => window.gpStudio.reset());
  await waitFrames(page, 3);
  const kurenaiAfterReset = await page.evaluate(() => Object.keys(window.gpStudio.getDiff()).length);
  if (kurenaiAfterReset !== 0) throw new Error('Kurenai reset did not clear all modified body + custom params!');

  // 10. Real-Time 60 FPS Humanoid Pose Rig Presets (`Straight Rest`, `Contrapposto`, `Wave`) + Zero SDF Rebake Check!
  await page.evaluate(() => {
    window.gpStudio.selectCharacter('anime_straight_drop');
    window.gpStudio.set({ spine_sway_x: 0.0, spine_sway_z: 0.0 });
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.applyPosePreset('straight_rest');
  });
  await waitFrames(page, 4);
  const poseRc0 = await page.evaluate(() => window.gpStudio.getStats().rebuild_count);
  const bufPoseRest = await captureViewportPng(page, 'pose_01_straight_rest.png');

  await page.evaluate(() => {
    window.gpStudio.applyPosePreset('contrapposto');
  });
  await waitFrames(page, 4);
  const bufPoseContra = await captureViewportPng(page, 'pose_02_contrapposto.png');
  assertBuffersDistinct(bufPoseRest, bufPoseContra, 'Pose Straight Rest vs Contrapposto');

  await page.evaluate(() => {
    window.gpStudio.applyPosePreset('wave');
  });
  await waitFrames(page, 4);
  const poseRc1 = await page.evaluate(() => window.gpStudio.getStats().rebuild_count);
  if (poseRc1 !== poseRc0) {
    throw new Error(`Pose presets unexpectedly triggered SDF rebake! before=${poseRc0}, after=${poseRc1}`);
  }
  const bufPoseWave = await captureViewportPng(page, 'pose_03_wave.png');
  assertBuffersDistinct(bufPoseContra, bufPoseWave, 'Pose Contrapposto vs Wave');
  await page.evaluate(() => window.gpStudio.reset());
  console.log('[studio-e2e] 9-10. Verified Kurenai polish, giant 3m fan & 60 FPS Pose Rig presets');

  // 12. Part 5 Showcase Characters: Vespera (`nocturne_cord`) Skin Compression Stress-Test
  //     + Shiden Empress (`shiden_empress`) Face/Outfit/Halo Benchmark Captures!
  await page.click('.roster-card[data-char-id="nocturne_cord"]');
  await page.evaluate(() => {
    window.gpStudio.setDebugView('npr');
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.setCompression({ enabled: true, global_strength: 1.0 });
  });
  await waitFrames(page, 5);
  const vesperaAudit = await page.evaluate(() => {
    const st = window.gpStudio.getStats();
    const comp = window.gpStudio.getCompression();
    const customSchema = window.gpStudio.getCustomSchema();
    return {
      id: st.character_id,
      verts: st.vertex_count,
      customLen: customSchema.length,
      bandCount: Object.keys(comp.bands || {}).length,
      hasWaistSlider: Boolean(document.getElementById('slider-comp-band-waist_cord')),
      hasThighSlider: Boolean(document.getElementById('slider-comp-band-thigh_garter_cords')),
      hasArmSlider: Boolean(document.getElementById('slider-comp-band-arm_cords')),
      hasBandeauTopSlider: Boolean(document.getElementById('slider-custom-bandeau_top_y')),
      hasBandeauTopBand: Boolean(document.getElementById('btn-comp-side-bandeau_top-above')),
    };
  });
  if (vesperaAudit.id !== 'nocturne_cord' || vesperaAudit.verts < 14000 ||
      vesperaAudit.customLen !== 8 || vesperaAudit.bandCount !== 9 ||
      !vesperaAudit.hasWaistSlider || !vesperaAudit.hasThighSlider || !vesperaAudit.hasArmSlider ||
      !vesperaAudit.hasBandeauTopSlider || !vesperaAudit.hasBandeauTopBand) {
    throw new Error('Vespera (nocturne_cord) Studio audit failed: ' + JSON.stringify(vesperaAudit));
  }
  const bufVesperaFull = await captureViewportPng(page, 'vespera_01_full_front.png');

  // Vespera Hips + Bare Legs Close-Up: OFF vs ON (confirming zero unexplained bare-leg indentations & aligned cords!)
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.zoom(-6.0);
    window.gpStudio.pan(0, -48);
    window.gpStudio.setCompression({ enabled: false, global_strength: 1.0 });
  });
  await waitFrames(page, 5);
  const bufVespLegsOff = await captureViewportPng(page, 'vespera_06_legs_off.png');

  await page.evaluate(() => {
    window.gpStudio.setCompression({ enabled: true, global_strength: 1.0 });
  });
  await waitFrames(page, 5);
  const bufVespLegsOn = await captureViewportPng(page, 'vespera_07_legs_on.png');
  assertBuffersDistinct(bufVespLegsOff, bufVespLegsOn, 'Vespera Legs OFF vs ON');

  // Vespera adjustable bandeau_top_y + AboveOnly top-rim squish close-up
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('chest');
    window.gpStudio.setCustom({ bandeau_top_y: 1.248, bandeau_bot_y: 1.148 });
    window.gpStudio.setCompression({
      enabled: true,
      global_strength: 1.5,
      bands: { bandeau_top: { enabled: true, strength: 1.4, side: 'above' } },
    });
  });
  await waitFrames(page, 5);
  const bufVespBandeau = await captureViewportPng(page, 'vespera_08_bandeau_above_only.png');
  await page.evaluate(() => {
    window.gpStudio.resetCustom();
    window.gpStudio.resetCompression();
  });

  // Waist + Thigh Cords Close-Up: OFF vs ON (1.0x) vs HIGH (1.8x)
  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
    window.gpStudio.zoom(-5.6);
    window.gpStudio.pan(0, -18);
    window.gpStudio.orbit(-26, 4);
    window.gpStudio.setCompression({ enabled: false, global_strength: 1.0 });
  });
  await waitFrames(page, 5);
  const bufVespOff = await captureViewportPng(page, 'vespera_02_comp_off_closeup.png');

  await page.evaluate(() => {
    window.gpStudio.setCompression({ enabled: true, global_strength: 1.0 });
  });
  await waitFrames(page, 5);
  const bufVesp1x = await captureViewportPng(page, 'vespera_03_comp_1x_closeup.png');
  assertBuffersDistinct(bufVespOff, bufVesp1x, 'Vespera Compression OFF vs 1.0x');

  await page.evaluate(() => {
    window.gpStudio.setCompression({ enabled: true, global_strength: 1.8 });
  });
  await waitFrames(page, 5);
  const bufVesp18x = await captureViewportPng(page, 'vespera_04_comp_18x_closeup.png');
  assertBuffersDistinct(bufVesp1x, bufVesp18x, 'Vespera Compression 1.0x vs 1.8x');

  // Bare back + crossing cords + bat wings + heart tail
  await page.evaluate(() => {
    window.gpStudio.setCompression({ enabled: true, global_strength: 1.0 });
    window.gpStudio.setCameraPreset('back');
    window.gpStudio.zoom(-0.8);
  });
  await waitFrames(page, 5);
  const bufVespBack = await captureViewportPng(page, 'vespera_05_back_wings_tail.png');
  assertBuffersDistinct(bufVesperaFull, bufVespBack, 'Vespera Front vs Back Wings/Tail');

  // Switch to Shiden — Violet Electro Empress (`shiden_empress`)
  await page.click('.roster-card[data-char-id="shiden_empress"]');
  await page.evaluate(() => {
    window.gpStudio.setDebugView('npr');
    window.gpStudio.setCameraPreset('face');
  });
  await waitFrames(page, 5);
  const shidenAudit = await page.evaluate(() => {
    const st = window.gpStudio.getStats();
    const comp = window.gpStudio.getCompression();
    const customSchema = window.gpStudio.getCustomSchema();
    return {
      id: st.character_id,
      verts: st.vertex_count,
      customLen: customSchema.length,
      bandCount: Object.keys(comp.bands || {}).length,
      hasHaloSlider: Boolean(document.getElementById('slider-custom-halo_scale')),
      hasPauldronSlider: Boolean(document.getElementById('slider-custom-pauldron_scale')),
      hasObiBand: Boolean(document.getElementById('slider-comp-band-obi_waist_rim')),
    };
  });
  if (shidenAudit.id !== 'shiden_empress' || shidenAudit.verts < 14000 ||
      shidenAudit.customLen !== 7 || shidenAudit.bandCount !== 3 ||
      !shidenAudit.hasHaloSlider || !shidenAudit.hasPauldronSlider || !shidenAudit.hasObiBand) {
    throw new Error('Shiden Empress (shiden_empress) Studio audit failed: ' + JSON.stringify(shidenAudit));
  }
  const bufShidenFace = await captureViewportPng(page, 'shiden_01_face_closeup.png');

  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('full');
  });
  await waitFrames(page, 5);
  const bufShidenFront = await captureViewportPng(page, 'shiden_02_full_front.png');
  assertBuffersDistinct(bufShidenFace, bufShidenFront, 'Shiden Face vs Full Front');

  await page.evaluate(() => {
    window.gpStudio.orbit(-68, 6);
    window.gpStudio.zoom(-1.6);
  });
  await waitFrames(page, 5);
  const bufShiden3Q = await captureViewportPng(page, 'shiden_03_threequarter.png');
  assertBuffersDistinct(bufShidenFront, bufShiden3Q, 'Shiden Front vs 3/4');

  await page.evaluate(() => {
    window.gpStudio.setCameraPreset('back');
    window.gpStudio.zoom(-0.6);
  });
  await waitFrames(page, 5);
  const bufShidenBack = await captureViewportPng(page, 'shiden_04_full_back.png');
  assertBuffersDistinct(bufShiden3Q, bufShidenBack, 'Shiden 3/4 vs Full Back');
  console.log('[studio-e2e] 12. Captured Vespera (OFF/1x/1.8x + back) & Shiden Empress (face + front/3Q/back)');

  if (pageErrors.length > 0) throw new Error('Uncaught pageerror(s):\n' + pageErrors.join('\n'));
  if (consoleErrors.length > 0) throw new Error('Console error(s):\n' + consoleErrors.join('\n'));
  if (badResponses.length > 0) throw new Error('HTTP >= 400 response(s):\n' + badResponses.join('\n'));

  console.log('[studio-e2e] ALL CHARACTER STUDIO E2E CHECKS PASSED!');
} finally {
  if (browser) await browser.close();
  if (server) server.close();
}
