# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.2` Craft & Input Polish）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1 Remediation & Flagship Quality Proposal` 与 **`PROPOSAL v0.1.2 — Cursor Release Reliability, Crisp Aiming & Stylized Liquid Overhaul`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：执行过程中如遇到真实工具链/SDL3/WebGL 2 行为冲突或发现更简洁优雅的内部实现，必须先修正本计划再推进；但**严禁以熔断为由降级、延迟或绕开任何 P0/P1/P2 玩家可见需求**（无条件光标释放、零延迟瞄准运镜、真视角空间 Fresnel 非螺旋液柱、软边水滴/瓷壁水雾粒子与真实渲染帧验收）。

---

## 1. `v0.1.2` 精准整改范围与架构设计

### 1.1 P0 — 无条件光标释放与双向指针锁同步（Desktop & Web）
- **单一真实来源（Single Source of Truth）**：
  - 废除仅依赖缓存布尔值 `app.pointer_locked` 决定是否解锁的逻辑；在 [src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp) 中通过 `SDL_GetWindowRelativeMouseMode(app.window)` 与 `SDL_CursorVisible()` 实时查询真实 SDL 状态。
  - 解锁时显式执行 `SDL_SetWindowRelativeMouseMode(app.window, false)` + `SDL_ShowCursor()`，在 Emscripten 下同时执行 `document.exitPointerLock()`。
- **全模态无条件解锁**：进入或处于任意非瞄准模态/结算/社死/暂停拍（`MirrorSettings` / `HygieneBoard` / `VendingMachine` / `ExhibitionSummary` / `CringeEnding` / `PausedMenu` / `PausedPointerLost`，即 beat `1, 2, 3, 10, 11, 12, 13`）时，桌面端与 Web 端均无条件释放指针锁并确保光标可见可点击。
- **Web 双向同步**：
  - 新增 C ABI 导出 `gp_web_on_pointer_lock_changed(int locked)`（保留 `gp_web_on_pointer_lock_lost` 作为兼容别名），在 [web/index.html](file:///c:/Users/qingy/Documents/Antigravity/Toilet/web/index.html) 的 `pointerlockchange` 回调中双向同步锁定与解锁状态；若浏览器在模态拍期间误获指针锁则立即自动拒绝并 `document.exitPointerLock()`。
  - `pollHudOverlay()` 进入任意模态拍（`1, 2, 3, 10, 11, 12, 13`）且 `document.pointerLockElement` 非空时立即调用 `document.exitPointerLock()`。

### 1.2 P1 — 零延迟瞄准运镜（Zero-Lag Aiming Camera）
- 在 [src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp) 的 `render_scene()` 中：
  - `Aiming` 与 `FinalDrop` 拍直接将 `cam_eye_smooth` / `cam_target_smooth` 对齐到 `target_eye` / `target_look`（零指数滞后），保留微震（`screen_shake`）与子弹时间 FOV 平滑过渡（`66° ↔ 57.5°`）。
  - 完整保留 `Lobby ↔ VendingMachine / MirrorSettings / HygieneBoard`、`Approach` 与 `Exit*` 拍的指数平滑运镜与 Rush FOV 拉伸。

### 1.3 P2 — 风格化玻璃质感液柱与软边水滴/瓷雾粒子（GL 3.3 / 4.1 Core / WebGL 2 / GLES 3.0 公共子集）
1. **有机流体几何（[src/app/mesh_builder.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/mesh_builder.hpp) `FluidRibbonBuilder`）**：
   - 保持零每帧堆分配；环截面提升至 `kRingSides = 10` 且采用 `kRingVerts = kRingSides + 1`（`u` 从 `0.0` 单调增至 `1.0`，消除闭合面反向 UV 插值接缝）；
   - 修正为严格**朝外 CCW 绕序**，配合 `draw_fluid_mesh()` 临时启用 `GL_CULL_FACE`（背面剔除），使半透明液柱单层着色、彻底杜绝前后壁双重叠加发脏；
   - **连续性方程启发的粗细渐变**：基于每节点速度 $r \propto 1/\sqrt{v}$ 实现出口微润稳定 → 重力加速中段自然收细 → 撞击处柔和过渡 → 末端随 `tau` 顺滑变细；
   - **双频无理比非周期表面张力起伏（~8–10%）**：仅在出口下游渐显，避免形成任何机械螺旋或等距环纹。
2. **玻璃感风格化液体着色器（[src/rhi/rhi.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/rhi.hpp)、[src/rhi/shaders.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/shaders.hpp)、[src/rhi/rhi_gl.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/rhi_gl.hpp)）**：
   - 彻底移除 `sin(vUv.y * 28.0 - uTime * 22.0)` 机械周期环纹；
   - 改用按圆周整周期无缝拼接（`mod(i.x, px)`）的**纵向拉长非对称流丝高光**；
   - 向液体着色器传入真实相机世界位置 `uCamPos` 与光照方向 `uLightDir`，计算真视角空间 Fresnel（`dot(N, V)`）：核心清透半透明（白瓷隐约透出）+ 轮廓边缘湿润高光亮边 + 双峰顶灯镜面反光；
   - 克制自发光：常规液柱呈清亮湿润饮料/皮肤色泽，仅在子弹时间（`uBulletTime`）与峰值风格评级（`S` / `SSS` `uStyleGlow`）下抬升霓虹辉光。
3. **软边水滴与瓷壁微雾粒子（[src/app/particle_system.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/particle_system.hpp) + 专属 `FluidParticle` 解析着色器）**：
   - 新增零外部纹理的解析 UV 软粒子着色器（支持 3 种模式编码于 `aNormal.x`：`0` 贴瓷软雾、`1` 速度拉伸水滴/泪滴、`2` 黄金/霓虹星芒火花），彻底消除硬边方块；
   - 粒子面片沿投影到相机平面的速度方向动态拉伸；
   - 命中区分层视觉：
     - `SilentSide`：低透明、贴瓷切向滑散的淡白微雾/水膜光泽（不再向上飘灰方块）；
     - `WaterPit` / `RimLip` / `FloorOut`：重力驱动的清脆弧线细水滴，柔和染以当前水流颜色；
     - `BonusRing` / `TargetFly`：醒目的黄金 / 荧光黄绿星芒火花。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 基础底座**：无头确定性核心、四总线程序化音频、15 词条、5 饮料、四端 CI/Pages/Release、Wasm 堆分配与栈溢出修复。
- [x] **v0.1.1 旗舰整改**：SIL OFL 子集字体接入、桌面全功能内视口 HUD/菜单/同屏 480×640 展画、Web 全模态对等、大厅射线悬停、3D 门牌、粒子池、手柄震动。
- [x] **v0.1.2 Stage 1 — 规划与版本基线更新**（本计划写入 `plan.md`）。
- [ ] **v0.1.2 Stage 2 — P0 光标无条件释放 + Web 双向指针锁同步 + P1 零延迟瞄准运镜**。
- [ ] **v0.1.2 Stage 3 — P2 流体几何（无缝 UV / CCW / 连续性渐变 / 非周期张力）、真 Fresnel 液体着色器与软水滴粒子着色器**。
- [ ] **v0.1.2 Stage 4 — 新增 C++ 几何/粒子单测与 E2E 指针锁释放（`CringeEnding` / `ExhibitionSummary` / 大厅模态）+ 实机帧抓取脚本**。
- [ ] **v0.1.2 Stage 5 — 本地 `g++` 零警告单测、四端 CI 与 GitHub Pages 绿灯验证**。
- [ ] **v0.1.2 Stage 6 — 抓取并人工视觉检验 `SilentSide` / `WaterPit` / `BonusRing` 实机渲染帧，如有瑕疵当场精修并发布 `v0.1.2`**。

---

## 3. 熔断记录与零降级核查

- *（执行中如有机制调整将实时记入此处；确认 P0/P1/P2 零功能降级。）*

---

## 4. `v0.1.2` Post-Run Review（待最终验收更新）

- 待 Stage 6 视觉帧验收与四端构建全绿后汇总。
