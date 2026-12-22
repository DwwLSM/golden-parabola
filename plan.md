# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.1` Flagship）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md` 与 `v0.1.1 Remediation & Flagship Quality Proposal` 的动态工作计划。
> **熔断红线升级**：仅允许**机制换道（Mechanism Pivot）**——即在遭遇真实工具链/技术冲突或发现更简洁架构时切换实现手段，同时**100% 交付玩家可见体验**；严禁以包体、极简或时间盒为借口降级或砍掉玩家功能（绝不再出现标题栏充当 HUD、空壳按钮或未接入的脚本）。

---

## 1. 架构与资产总览（`v0.1.1` 完整交付）

- **无头确定性核心（`src/core/`，15 份四契约头文件）**：零 SDL/GL/Audio、`-fno-exceptions` + `JSON_NOEXCEPTION`、PCG32+SplitMix64 两级确定性、固定 `1/120s` 物理步长、零热路径堆分配；新增无头大厅射线悬停检测（`LobbyTarget` + slab AABB）、`PausedMenu` 统一暂停态、全 3 语种展品画名/艺评本地化键与连招事件序列号。
- **真实接入的商用安全子集字体管线**：
  - 源字体：**LXGW WenKai Lite `v1.530`（SIL Open Font License 1.1）**；
  - 经 [tools/subset_fonts.py](file:///c:/Users/qingy/Documents/Antigravity/Toilet/tools/subset_fonts.py) 扫描 `assets/i18n/*.json`（简中/繁中/英文）与 `assets/data/*.json` 提取全部 **963 个唯一码位**，压缩自 `13,478 KB` → **`456.8 KB`** 输出至 `assets/fonts/gp_ui_subset.ttf`；
  - CI 与 Pages 流水线每次自动运行 `--verify-font assets/fonts/gp_ui_subset.ttf` 锁死 `0 missing`；
  - 桌面端通过 [src/app/font_atlas.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/font_atlas.hpp)（`stb_truetype` 动态 1024×1024 RGBA8 货架图集）单批次渲染全量 CJK+ASCII 文本。
- **极薄跨端 RHI（`src/rhi/`）**：在 GL 3.3 / 4.1 Core / WebGL 2 / GLES 3.0 公共子集内新增 `TextureHandle`、`draw_textured_triangles`、湿瓷砖高光闪烁与悬停金光高亮（`uHighlightBoost`）。
- **旗舰级桌面端内视口 UI（`src/app/ui_overlay.hpp`，零 ImGui 依赖）**：
  - 窗口与 `F11` / `Alt+Enter` 无边框全屏模式下完整内视口 HUD（本地化饮料名、体面币、图鉴数、余量/屏息/憋意、分贝、弹跳变色 Style 徽章、顶部喜剧事件横幅、居中浮动连招弹字、大厅射线悬停提示）；
  - 完整可鼠标点击 + 键盘操作的**自动售货机面板**、**镜子设置面板（三语切换/三路音量/灵敏度/5皮肤/全屏/9:16安全框）**、**卫生评比表与 15 异常图鉴+每日一厕面板**、**同屏渲染 480×640 CPU 作品卡纹理展板**、**社死定格覆层**与**`Esc` 暂停菜单**；
  - 彻底废除 `SDL_SetWindowTitle` 充当 HUD 的临时方案。
- **Web 端全模态对等（`web/index.html`）**：
  - 完整实现并双向同步 `#modal-mirror`、`#modal-board`（15 项异常图鉴卡片 + 统计 + 每日一厕）、`#modal-vending`、`#modal-pause`；
  - 进正戏后自动隐藏大厅专属按钮、HUD 严格显示本地化饮料名（无 `tap_water` 泄露）、`9:16 安全框` 按钮高亮与竖屏视口 Toast 提示。
- **场景化反馈与街机爽感（Arcade Juice）**：
  - 大厅平滑运镜对焦售货机 / 镜子 / 评比表与悬停 3D 高亮；
  - 3D 出口门正面上直接构建高对比度立体 **`PUSH` / `PULL`** 门牌；
  - 零堆分配 192 粒子流体撞击池（[src/app/particle_system.hpp](file:///c:/Users/qingy/Documents/Antigravity/Toilet/src/app/particle_system.hpp)：侧壁轻雾、黄金爆分环火花、苍蝇霓虹爆点、边缘/地面溅射水珠）；
  - Rush 冲刺 FOV 拉伸（`66°→73.5°`）、能量饮料子弹时间 FOV 收缩（`66°→57.5°`）、完美最后一滴 `50ms` 顿帧 + 金色闪屏、以及 SDL3 `SDL_RumbleGamepad` 分层手柄震动。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 基础底座**：无头确定性核心、四总线程序化音频、15 词条、5 饮料、四端 CI 与 Pages/Release 流水线、Wasm 1 MiB 堆分配栈溢出修复。
- [x] **v0.1.1 Stage 1 — 完整三语本地化 + SIL OFL 子集字体真实落地**：`LXGW WenKai Lite v1.530` 子集化至 `456.8 KB`（`963` 字形，`0 missing`），写入 `THIRD_PARTY_NOTICES.md` 并接入 CI 校验。
- [x] **v0.1.1 Stage 2 — RHI 2D 纹理管线 + `stb_truetype` 图集 + 3D `PUSH/PULL` 门牌**。
- [x] **v0.1.1 Stage 3 — 无头大厅射线悬停 + 平滑对焦运镜 + 零分配流体撞击粒子 + FOV/顿帧/震动**。
- [x] **v0.1.1 Stage 4 — 桌面端全功能内视口 HUD、交互菜单、480×640 同屏展画与暂停菜单**。
- [x] **v0.1.1 Stage 5 — Web 端 `#modal-mirror` / `#modal-board` / `#modal-vending` 全对等与 C ABI 扩展**。
- [x] **v0.1.1 Stage 6 — 无头单测（9 套件 / 9,379 断言）+ 端到端无头 Chromium 冒烟测试扩展**。
- [x] **v0.1.1 Stage 7 — 四端 CI、E2E 浏览器冒烟、GitHub Pages 与 `v0.1.1` 桌面 Release 全绿验证**。

---

## 3. 熔断复盘与本轮零降级确认

- **对 `v0.1.0` 熔断 #3 的纠偏**：`v0.1.0` 中以“瘦身”为由跳过桌面端真实字体渲染、以窗口标题栏充当 HUD 并留下未接入的 `subset_fonts.py`，属于**无效的范围降级**。在 `v0.1.1` 中已彻底纠正，通过真实子集字体（`456.8 KB`）+ `stb_truetype` 单图集方案兼顾轻量包体与完整桌面内视口体验。
- **本轮单测捕获的真实机制缺陷修复**：新增大厅射线单测时发现 `step_lobby()` 未用 `first_substep` 约束每帧相对鼠标位移，导致 60Hz 下大厅转向灵敏度被 120Hz 物理子步加倍；已在 `src/core/game_session.hpp` 根治，确保大厅视角完全帧率无关。
- **零玩家功能降级确认**：`v0.1.1` 提案中的每一项桌面端、Web 端、场景化交互与街机爽感条目均已 100% 落地且无任何空壳或降级替代。

---

## 4. `v0.1.1` Post-Run Review（供人类最终复核项）

1. **桌面端实机视觉复核**：建议下载 `v0.1.1` 便携包分别在窗口模式与 `F11` 全屏下体验：大厅射线悬停提示 → 售货机/镜子/评比表平滑运镜交互 → 流体撞击粒子与 Style 徽章弹跳 → 结算页同屏 480×640 展画与 `C` 键导 PNG。
2. **中文字体观感**：当前采用 **LXGW WenKai Lite Medium（SIL OFL 1.1）** 子集；若偏好更硬朗的机构黑体，只需替换源字体重新运行 `python tools/subset_fonts.py --font <新OFL字体> --out-font assets/fonts/gp_ui_subset.ttf` 即可零代码切换。
3. **手柄震动强度**：已在 `main.cpp` 中配置克制的四档震动曲线（掩护脉冲 / 喷嚏 / 完美最后一滴 / 撞门社死），后续真机接 Xbox / DualSense 手柄可按手感微调时长与幅值。
