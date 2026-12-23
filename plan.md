# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.3` Living Restroom & Clean HUD）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`、`v0.1.2` 与 **`PROPOSAL v0.1.3 — Clean HUD (9:16 Hotkey-Only), Visible Wet Splats & Living Restroom Comedy`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部架构优化与根因重构，**严禁以熔断为由降级、延迟或省略任何 P0/P1/P2 玩家可见需求**（9:16 按钮彻底移除仅留 `F9` 快捷键、地面/边缘光泽水渍渲染、三语邻位吐槽与完整 CJK 字体覆盖、洗手台动态水流、以及可实时切换并持久化的多套男厕主题）。

---

## 1. `v0.1.3` 范围与架构设计

### 1.1 P0 — 清理 9:16 安全框按钮，保留安静 `F9` 快捷键
- **Web 端（[web/index.html](file:///c:/Users/qingy/Documents/Antigravity/Toilet/web/index.html)）**：移除 `#btn-portrait` 按钮及相关 UI 同步代码；进入正戏后彻底隐藏底部 `.lobby-only` 容器（瞄准期底部零按钮干扰）；新增静默 `window` `keydown` 监听 `F9`（`e.preventDefault()` → `gp_web_toggle_portrait`）。
- **桌面端（[src/app/ui_overlay.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/ui_overlay.hpp)、[src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp)）**：从镜子设置面板移除 `9:16 竖屏安全框` 按钮，让无边框全屏切换按钮整行居中；保留底层 `HudRenderer` 的 `F9` 静默开关（零提示弹窗干扰）及 `--portrait` 启动参数；保持旧存档 `portrait_preview` 字段向后兼容。
- **三语操作提示（[assets/i18n/zh-CN.json](file:///c:/Users/qingy/Documents/Antigravity/Toilet/assets/i18n/zh-CN.json)、[zh-TW.json](file:///c:/Users/qingy/Documents/Antigravity/Toilet/assets/i18n/zh-TW.json)、[en-US.json](file:///c:/Users/qingy/Documents/Antigravity/Toilet/assets/i18n/en-US.json)）**：从 `hud.lobby_controls` 移除 `F9` 竖屏框提示文本。

### 1.2 P1 — 光泽卡通湿水渍渲染（接入 `fluid().splats()`）
- 在 [src/app/mesh_builder.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/mesh_builder.hpp) 新增零每帧堆分配的 `WetSplatBuilder`（对应 `FluidSimulator::kMaxSplats = 128` 预分配定长顶点/索引缓冲），沿表面法线按槽位叠加微小高度偏移（`0.003m + (idx % 16) * 0.00035m`），杜绝水渍与地面/瓷边及水渍相互之间的 Z-fighting。
- 在 [src/rhi/shaders.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/shaders.hpp)、[src/rhi/rhi.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/rhi.hpp)、[src/rhi/rhi_gl.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/rhi/rhi_gl.hpp) 新增零外部纹理的解析光泽水渍着色器 `WetSplat`（GL 3.3 / WebGL 2 / GLES 3.0 公共子集 + 严格 VAO/EBO 隔离）：不规则多瓣有机水洼边缘 + 飞溅小水滴卫星点 + 视角空间 Fresnel 与顶灯弯月反光 + 跟随当前饮料/水流皮肤染色。
- 水渍持续留存于当轮余下阶段（`Aiming` → `FinalDrop` → `Exit*` → `CringeEnding` / `ExhibitionSummary`），开启下一轮时由 `FluidSimulator::clear_splats()` 自动清空。

### 1.3 P2 — 鲜活男厕喜剧：邻位吐槽、洗手台活水与多主题切换
1. **三语冷幽默邻位/异常吐槽（Desktop + Web 对等）**：
   - 在 [src/core/game_session.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/core/game_session.hpp) 增加零堆分配 `banter_loc_key` + `banter_event_seq` + 冷却调度，围绕 `ChattyBossNeighbor`、`SideEyePeeker`、`FirehoseNeighbor`、`AwakenedFlySticker` 触发 9 条三语冷幽默吐槽；
   - 桌面端（[src/app/ui_overlay.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/ui_overlay.hpp)）与 Web 端（[web/index.html](file:///c:/Users/qingy/Documents/Antigravity/Toilet/web/index.html)）均以非遮挡右上侧吐槽气泡呈现（绝不挡住瞄准准星与抛物线），并用 [tools/subset_fonts.py](file:///c:/Users/qingy/Documents/Antigravity/Toilet/tools/subset_fonts.py) 重新抽子集至 `0 missing`。
2. **洗手台动态水流（`ExitFaucet` / `ExitStealthWash`）**：
   - 在 [src/app/mesh_builder.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/mesh_builder.hpp) 补充立体水龙头弯嘴与浅水盆槽；在 [src/app/main.cpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/main.cpp) 于洗手/虚空洗手阶段复用零分配 `FluidRibbonBuilder` + 玻璃感液体着色器与软水雾粒子，渲染清澈自来水流柱与盆内溅雾。
3. **数据驱动 3 套男厕主题切换与持久化**：
   - 在 [assets/data/themes.json](file:///c:/Users/qingy/Documents/Antigravity/Toilet/assets/data/themes.json) 与 [src/core/config_loader.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/core/config_loader.hpp) 定义 3 套鲜明主题：`institutional_office_v1`（冷静机构写字楼）、`retro_school_90s_v1`（90 年代怀旧学校）、`cyber_nightclub_v1`（赛博夜店霓虹），含各自瓷砖/地板/环境光/顶灯/清屏背景色板；
   - 在 `IRenderBackend` / `GlRenderBackend` 增加零泄漏原地替换接口 `replace_static_mesh()`，切换主题即时重建房间/镜子/尿兜/警示牌网格与光照，并通过 `SaveSettings::equipped_theme_id` 持久化（未知 ID 自动安全回退至默认主题）。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 基础底座**：无头确定性核心、四总线音频、15 词条、5 饮料、四端 CI/Pages/Release、Wasm 堆分配修复。
- [x] **v0.1.1 旗舰整改**：SIL OFL 子集字体接入、桌面全功能内视口 HUD/菜单/480×640 同屏展画、Web 全模态对等、大厅悬停、3D 门牌、粒子池、手柄震动。
- [x] **v0.1.2 手感与液体大修**：无条件光标释放、Web 双向指针锁同步、零延迟瞄准运镜、无缝 UV/CCW 液柱、真视角 Fresnel 液体着色器、软边水滴粒子、VAO EBO 隔离根治。
- [ ] **v0.1.3 Stage 1 — 更新 `plan.md`、3 套主题数据、三语邻位吐槽与重新抽子集字体**。
- [ ] **v0.1.3 Stage 2 — 核心层主题查找/持久化、水渍清空与邻位吐槽冷却调度**。
- [ ] **v0.1.3 Stage 3 — RHI `WetSplat` 解析着色器、`replace_static_mesh` 与洗手台动态水流**。
- [ ] **v0.1.3 Stage 4 — 彻底移除 9:16 界面按钮（保留 `F9`）+ 桌面/Web 主题切换与吐槽气泡对等**。
- [ ] **v0.1.3 Stage 5 — 新增 C++ 单测与扩展 E2E 浏览器脚本（`F9`、无 `#btn-portrait`、主题切换、水渍/水流/吐槽帧抓取）**。
- [ ] **v0.1.3 Stage 6 — 本地零警告编译测试、四端 CI/Pages 全绿与实机渲染帧像素级验收**。

---

## 3. 熔断记录与零降级核查

- *（执行中如有机制调整将实时记入此处；确认 P0/P1/P2 零功能降级。）*

---

## 4. `v0.1.3` Post-Run Review（待最终验收更新）

- 待 Stage 6 视觉帧验收与四端构建全绿后汇总。
