# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.3` Living Restroom & Clean HUD）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`、`v0.1.2` 与 **`PROPOSAL v0.1.3 — Clean HUD (9:16 Hotkey-Only), Visible Wet Splats & Living Restroom Comedy`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部架构优化与根因重构，**严禁以熔断为由降级、延迟或省略任何 P0/P1/P2 玩家可见需求**。

---

## 1. `v0.1.3` 完整交付总结

### 1.1 P0 — 清理 9:16 安全框按钮，保留静默 `F9` 快捷键
- **Web 端（[web/index.html](web/index.html)）**：彻底移除 `#btn-portrait` 按钮与 UI 同步代码；进入正戏后完整隐藏底部 `.lobby-only` 操作条（瞄准期底部零按钮干扰）；通过 `window` `keydown` 监听 `F9`（`e.preventDefault()` → `gp_web_toggle_portrait`）提供安静开发开关。
- **桌面端（[src/app/ui_overlay.hpp](src/app/ui_overlay.hpp)、[src/app/main.cpp](src/app/main.cpp)）**：从镜子设置面板移除 `9:16 竖屏安全框` 按钮，无边框全屏切换按钮整行居中；保留底层 `HudRenderer` 的 `F9` 静默开关（Emscripten 下屏蔽 SDL 重复触发，杜绝双次翻转）及 `--portrait` 启动参数；完全兼容旧存档中的 `portrait_preview` 字段。
- **三语操作提示（[assets/i18n/zh-CN.json](assets/i18n/zh-CN.json)、[zh-TW.json](assets/i18n/zh-TW.json)、[en-US.json](assets/i18n/en-US.json)）**：从 `hud.lobby_controls` 清理 `F9` 安全框文案。

### 1.2 P1 — 光泽卡通湿水渍渲染（接入 `fluid().splats()`）
- 在 [src/app/mesh_builder.hpp](src/app/mesh_builder.hpp) 实现零每帧堆分配的 `WetSplatBuilder`（对应 `FluidSimulator::kMaxSplats = 128`），沿表面法线附加按槽位微抬升（`0.003m + (idx % 16) * 0.00035m`）与确定性旋转，彻底杜绝与地面/瓷边及水渍间的 Z-fighting。
- 在 [src/rhi/shaders.hpp](src/rhi/shaders.hpp)、[src/rhi/rhi.hpp](src/rhi/rhi.hpp)、[src/rhi/rhi_gl.hpp](src/rhi/rhi_gl.hpp) 新增零外部纹理的解析光泽水渍着色器 `WetSplat`（GL 3.3 / WebGL 2 / GLES 3.0 公共子集 + 严格 VAO/EBO 隔离）：不规则多瓣有机轮廓 + 卫星溅射水点 + 真实视角 Fresnel 与顶灯弯月高光 + 当前饮料/皮肤染色；整轮留存并于下一轮由 `FluidSimulator::clear_splats()` 自动清空。

### 1.3 P2 — 鲜活男厕喜剧：邻位吐槽、洗手台活水与 3 套实时主题
1. **三语冷幽默邻位/异常吐槽（Desktop + Web 对等）**：
   - 在 [src/core/game_session.hpp](src/core/game_session.hpp) 增加零堆分配 `banter_loc_key` / `banter_event_seq` 与冷却调度，围绕 `ChattyBossNeighbor`、`SideEyePeeker`、`FirehoseNeighbor`、`AwakenedFlySticker` 触发 9 条三语冷幽默吐槽；
   - 桌面端（[src/app/ui_overlay.hpp](src/app/ui_overlay.hpp)）与 Web 端（[web/index.html](web/index.html) `#banter-toast`）均于右上侧非遮挡区域浮现，绝不遮挡中心瞄准视线；重新运行 [tools/subset_fonts.py](tools/subset_fonts.py) 将 `assets/fonts/gp_ui_subset.ttf` 更新至 `1,034` 码位（`489.7 KB`，`0 missing`）。
2. **洗手台动态水流（`ExitFaucet` / `ExitStealthWash`）**：
   - 在 [src/app/mesh_builder.hpp](src/app/mesh_builder.hpp) 细化洗手盆凹槽、排水环与曲颈感应水龙头，并在 [src/app/main.cpp](src/app/main.cpp) 复用零分配 `FluidRibbonBuilder` + 玻璃感液体着色器与软水滴/水雾粒子，在洗手/虚空洗手拍渲染清澈动态自来水流与盆内溅雾。
3. **数据驱动 3 套男厕主题实时切换与持久化**：
   - 在 [assets/data/themes.json](assets/data/themes.json) 与 [src/core/config_loader.hpp](src/core/config_loader.hpp) 定义 3 套迥异主题：`institutional_office_v1`（冷静机构写字楼）、`retro_school_90s_v1`（90 年代怀旧学校）、`cyber_nightclub_v1`（赛博夜店霓虹）；
   - 通过 `IRenderBackend::replace_static_mesh()` 实现零 GPU 泄漏的实时场景重建，桌面与 Web 镜子设置面板同步提供主题切换并持久化至 `SaveSettings::equipped_theme_id`（未知主题 ID 安全回退默认主题）。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 基础底座**：无头确定性核心、四总线音频、15 词条、5 饮料、四端 CI/Pages/Release、Wasm 堆分配修复。
- [x] **v0.1.1 旗舰整改**：SIL OFL 子集字体接入、桌面全功能内视口 HUD/菜单/480×640 同屏展画、Web 全模态对等、大厅悬停、3D 门牌、粒子池、手柄震动。
- [x] **v0.1.2 手感与液体大修**：无条件光标释放、Web 双向指针锁同步、零延迟瞄准运镜、无缝 UV/CCW 液柱、真视角 Fresnel 液体着色器、软边水滴粒子、VAO EBO 隔离根治。
- [x] **v0.1.3 Stage 1 — 更新 `plan.md`、3 套主题数据、三语邻位吐槽与重新抽子集字体（`1,034` 字形，`0 missing`）**。
- [x] **v0.1.3 Stage 2 — 核心层主题查找/持久化、水渍清空与邻位吐槽冷却调度**。
- [x] **v0.1.3 Stage 3 — RHI `WetSplat` 解析着色器、`replace_static_mesh` 与洗手台动态水流**。
- [x] **v0.1.3 Stage 4 — 彻底移除 9:16 界面按钮（保留 `F9`）+ 桌面/Web 主题切换与吐槽气泡对等**。
- [x] **v0.1.3 Stage 5 — 新增 C++ 单测（11 套件 / 10,648 断言）与扩展 E2E 浏览器脚本（无 `#btn-portrait`、`F9`、3 主题切换、水渍/水流/吐槽帧抓取）**。
- [x] **v0.1.3 Stage 6 — 本地零警告编译测试、四端 CI/Pages 全绿、实机渲染帧逐帧验收精修并发布 `v0.1.3`**。

---

## 3. 实机渲染帧验收捕获的真实细微瑕疵与根治（零功能降级）

1. **Linux 无头浏览器 `<button>` 未继承子集字体（[web/index.html](web/index.html)）**：浏览器 UA 默认样式让 `<button>` 忽略 `body` 的 `GPSubset` 字体导致极简系统上按钮文字出现豆腐块；增加 `button, input { font-family: inherit; }` 后全量按钮中文字形清晰锐利。
2. **液体着色器 Beer-Lambert 硬编码偏黄乘子污染清澈自来水（[src/rhi/shaders.hpp](src/rhi/shaders.hpp)）**：首轮审视 `03_faucet_wash.png` 发现原先 `vec3(0.86, 0.68, 0.26)` 将蓝白色自来水压成微黄绿；改为物理准确的材质自平方吸收 `mix(uTint.rgb * 0.84, uTint.rgb * uTint.rgb, 0.78)`，在保持琥珀流金浓郁蜜金边缘的同时，让洗手台自来水与清水皮肤呈现通透冰蓝。
3. **Emscripten 下 `F9` 键盘事件双重触发防护（[src/app/main.cpp](src/app/main.cpp)）**：在 Web 构建中将 `F9` 统一交由 `window` `keydown` 处理（`#if !defined(__EMSCRIPTEN__)` 隔离 SDL `F9`），确保单次按 `F9` 稳定翻转。

---

## 4. `v0.1.3` Post-Run Review（供最终体验复核）

1. **极简 HUD 与静默 `F9`**：确认大厅与瞄准期均无 9:16 按钮干扰、镜子设置面板全屏按钮居中美观，同时按 `F9` 仍可安静开关竖屏开发参考框。
2. **湿水渍喜剧反馈**：故意偏射地面或瓷边后观察光泽卡通水洼在地面与边缘自然贴合（无 Z-fighting）、并在进入下一轮后彻底清空。
3. **鲜活男厕细节**：在镜子设置中实时切换三套主题（冷静写字楼 / 90 年代学校 / 赛博夜店），在含社牛老板/余光哥/水枪哥/觉醒苍蝇的局中观察右上角非遮挡吐槽气泡，并在 `ExitFaucet` 洗手环节体验清澈动态水龙头水流。
