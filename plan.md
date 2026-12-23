# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.2` Craft & Input Polish）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1 Remediation & Flagship Quality Proposal` 与 **`PROPOSAL v0.1.2 — Cursor Release Reliability, Crisp Aiming & Stylized Liquid Overhaul`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许机制优化与根因重构，**严禁以熔断为由降级、延迟或绕开任何 P0/P1/P2 玩家可见需求**。

---

## 1. `v0.1.2` 完整交付总结

### 1.1 P0 — 无条件光标释放与双向指针锁同步（Desktop & Web）
- **单一真实来源**：在 [src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp) 中引入权威查询 `is_pointer_locked_authoritative()`（桌面端直接查询 `SDL_GetWindowRelativeMouseMode(app.window)`，Web 端同步浏览器 `pointerlockchange` 状态），解锁时显式执行 `SDL_SetWindowRelativeMouseMode(window, false)` + `SDL_ShowCursor()`（Emscripten 下同步调用 `document.exitPointerLock()`）。
- **全模态无条件解锁**：进入或处于 `MirrorSettings` / `HygieneBoard` / `VendingMachine` / `ExhibitionSummary` / `CringeEnding` / `PausedMenu` / `PausedPointerLost`（beat `1, 2, 3, 10, 11, 12, 13`）时，桌面端与 Web 端均无条件释放指针锁并恢复可见可点击光标。
- **Web 双向同步**：在 [src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp)、[CMakeLists.txt](file:///c:/Users/qingy/Documents/Antigravity/Toilet/CMakeLists.txt) 与 [web/index.html](file:///c:/Users/qingy/Documents/Antigravity/Toilet/web/index.html) 新增 `gp_web_on_pointer_lock_changed(int locked)` 双向同步机制；`resumePointerLock()` 先恢复 C++ 状态再请求指针锁，消除跨暂停/恢复的状态错位；同时将 `assets/fonts/gp_ui_subset.ttf` 通过 `@font-face` 接入 Web 壳层，彻底消除 Linux/极简浏览器的中文方块乱码。

### 1.2 P1 — 零延迟瞄准运镜与全压力俯角校准
- 在 [src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp) 的 `render_scene()` 中，`Aiming` 与 `FinalDrop` 拍直接对齐 `cam_eye_smooth` / `cam_target_smooth` 至目标瞄准姿态（零指数滞后），完整保留 `screen_shake`、子弹时间 FOV 缓动（`66° ↔ 57.5°`）以及 `Lobby ↔ Vending/Mirror/Board`、`Approach`、`Exit*` 拍的平滑运镜。
- 将瞄准俯角下界由 `-0.85 rad` 放宽至 `-1.12 rad`（[src/core/game_session.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/core/game_session.hpp)），确保桌面与触屏玩家在默认站距与满水压下均可流畅下压直击 `WaterPit` 与 `BonusRing`。

### 1.3 P2 — 玻璃感风格化液柱与软边水滴/瓷雾粒子（GL 3.3 / 4.1 Core / WebGL 2 / GLES 3.0 公共子集）
- **有机液体几何（[src/app/mesh_builder.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/mesh_builder.hpp) `FluidRibbonBuilder`）**：10 边无缝圆环（`kRingVerts = kRingSides + 1`，`u` 单调由 `0.0 → 1.0` 零反向接缝）、严格朝外 CCW 绕序 + 单层背面剔除半透明、连续性方程启发的流速渐变 $r \propto 1/\sqrt{v}$、末端随 `tau` 顺滑收细、以及双频无理比（~8–9%）非周期表面张力起伏；零每帧堆分配。
- **真视角空间 Fresnel 液体着色器（[src/rhi/rhi.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/rhi.hpp)、[src/rhi/shaders.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/shaders.hpp)、[src/rhi/rhi_gl.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/rhi_gl.hpp)）**：彻底移除 `sin(vUv.y * 28.0 - uTime * 22.0)` 机械环纹；传入真实 `uCamPos` 与 `uLightDir`，结合整周期无缝纵向流丝噪声（`periodicNoiseX`）、Beer-Lambert 半透明金琥珀核心 + 湿润高光亮边与克制自发光（仅子弹时间与 `S`/`SSS` 风格抬升辉光）。
- **软边水滴与贴瓷微雾粒子（[src/app/particle_system.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/particle_system.hpp) + `FluidParticle` 解析着色器）**：零外部纹理的解析 UV 软遮罩着色器（三模式：`0` 贴瓷软雾、`1` 速度拉伸水滴泪滴、`2` 黄金/荧光黄绿星芒火花），`SilentSide` 贴瓷切向轻雾、`WaterPit`/`RimLip`/`FloorOut` 柔和着色水滴弧线、`BonusRing`/`TargetFly` 醒目奖励火花。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 基础底座**：无头确定性核心、四总线音频、15 词条、5 饮料、四端 CI/Pages/Release、Wasm 堆分配与栈溢出修复。
- [x] **v0.1.1 旗舰整改**：SIL OFL 子集字体接入、桌面全功能内视口 HUD/菜单/480×640 同屏展画、Web 全模态对等、大厅射线悬停、3D 门牌、粒子池、手柄震动。
- [x] **v0.1.2 Stage 1 — 规划与版本基线更新**。
- [x] **v0.1.2 Stage 2 — P0 光标无条件释放 + Web 双向指针锁同步 + P1 零延迟瞄准运镜**。
- [x] **v0.1.2 Stage 3 — P2 流体几何（无缝 UV / CCW / 连续性渐变 / 非周期张力）、真 Fresnel 液体着色器与软水滴粒子着色器**。
- [x] **v0.1.2 Stage 4 — 新增 C++ 几何/粒子单测（10 套件 / 10,477 断言）与全流程 E2E 指针锁释放（`Vending` / `Mirror` / `Board` / `PausedMenu` / `ExhibitionSummary` / `CringeEnding`）+ 实机帧抓取脚本**。
- [x] **v0.1.2 Stage 5 — 本地 `g++ -Wall -Wextra -Werror` 零警告单测、四端 CI（Win/Linux/macOS/Wasm）与 GitHub Pages 全绿验证**。
- [x] **v0.1.2 Stage 6 — 实机渲染帧像素级验收与根因精修（修复动态网格 VAO EBO 串扰、瓷釉曝光过曝、水潭/黄金环高度遮挡、邻位穿模与 Web 子集字体）并发布 `v0.1.2`**。

---

## 3. 实机渲染帧验收捕获的真实机制缺陷与根治（零功能降级）

通过首次抓取并逐像素审视 WebGL 2 实机帧，发现并彻底根治了 5 项单靠单测无法发现的真实视觉/交互缺陷：
1. **动态网格 VAO `GL_ELEMENT_ARRAY_BUFFER` 串扰（[src/rhi/rhi_gl.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/rhi_gl.hpp)）**：`update_dynamic_mesh(mesh_particles)` 在 `mesh_stream_primary.vao` 仍绑定时绑定了 `mesh_particles.ebo`，导致第二帧起流体柱错误使用粒子方块索引缓冲而断成碎三角；已在 `update_dynamic_mesh()` 内显式绑定/解绑自身 VAO，并在所有绘制函数结束时统一 `gl_bind_vao(0)` 根治。
2. **瓷釉过曝与液柱白光洗白（[src/rhi/shaders.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/shaders.hpp)、[src/app/mesh_builder.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/mesh_builder.hpp)）**：场景光照能量上限过冲把尿兜内壁冲成平白 `#FFFFFF`，与液柱宽泛白色高光叠加导致液柱隐身；已平衡场景漫反射与凉瓷釉基色，并将液体着色器精调为 Beer-Lambert 金琥珀轮廓深度 + 锐利顶灯高光点。
3. **水潭圆盘与黄金爆分环被底座遮挡（[src/app/mesh_builder.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/mesh_builder.hpp)、[src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp)）**：下槽体顶面 `y=0.510` 埋住了 `y=0.495` 水潭与 `y=0.498` 黄金环；下调底座顶面至 `y=0.480`、补齐水潭顶盖并将黄金环抬至 `y=0.502` 后完整呈现。
4. **邻位 NPC 穿模挡镜（[src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp)）**：相邻尿兜偏移 `±0.78m` 使邻位模型跨过隔板站进玩家右肩；已校正至相邻隔间 `±0.96m` 并避开玩家占用的尿兜，同时微调瞄准相机（`z=0.34, pitch=-0.74`）完整展示抛物线弧度。
5. **满水压下压俯角受限（[src/core/game_session.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/core/game_session.hpp)）**：放宽 `aim_pitch` 下限至 `-1.12 rad`，双端皆可流畅直击中心水潭与黄金环。

---

## 4. `v0.1.2` Post-Run Review（供最终体验复核）

1. **光标与指针锁体验**：建议在桌面端（窗口/全屏）与网页端分别试玩 `Lobby ↔ Vending/Mirror/Board`、`Aiming → Esc Pause → Resume`、`Aiming → ExhibitionSummary` 以及故意溅地触发 `CringeEnding`（beat 11），验证光标每次都能立即自由点击按钮。
2. **零延迟瞄准手感**：验证 `Aiming` 与 `FinalDrop` 下鼠标微操与喷嚏反甩是否跟手无粘滞，同时 `Lobby ↔ 售货机/镜子/评比表` 仍保持丝滑缓动。
3. **液体与粒子观感**：在 `SilentSide`（贴瓷轻雾）、`WaterPit`（细水滴弧线）与 `BonusRing`（黄金星芒火花）间切换，复核清透玻璃质感、真实视角边缘高光与零周期环纹表现。
