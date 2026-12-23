# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.7` Synced Final Drop, Free-Walk Sink/Exit, Stream-Gesture Rhythm Track & Playable 88-Key Upright/Grand Restroom Piano）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`～`v0.1.6` 与 **`PROPOSAL v0.1.7 — Synced Final Drop, Free-Walk Sink/Exit, Stream-Gesture Rhythm Track (←↑↓→ V ∧ O) & Playable 88-Key Upright/Grand Restroom Piano`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部架构、几何与 DSP 实现优化，**严禁以熔断为由降级、延迟或省略任何 P0/P1/P2 玩家可见需求**。

---

## 1. `v0.1.7` 目标架构与核心不变量

### 1.1 P0 — 1:1 精确同步“最后一滴”与 0.5 秒判定弹窗
- **严格 1:1 缩圈同步（[src/core/game_session.hpp](src/core/game_session.hpp)、[src/app/hud_renderer.hpp](src/app/hud_renderer.hpp)）**：
  - 隐藏目标延迟 `final_drop_hidden_sec_` 按确定性 `Pcg32` 掷于 `[0.45s, 1.25s]`；
  - `final_drop_ring_phase` 直接由 `final_drop_elapsed_ / final_drop_hidden_sec_` 驱动（超过 `1.0` 后平滑钳制至 `1.35` 并转暖红提示已过窗），确保外侧黄色收缩环在 **`phase == 1.0`** 时与固定绿色目标环精确重合。
- **震感反馈与 0.52 秒双端同步结果横幅**：
  - 每次 `FinalDrop` 中按下 `Space` 触发干脆的微镜头点头（`final_drop_jolt`）、尾段水滴粒子爆发（`emit_final_drop_burst`）与抖动音效；
  - 命中或过早/超时后停留 `~0.52s` 显示双端一致结果横幅：**`PERFECT FINAL DROP! +450`**（`完美收尾！+450` + 金闪 + 叮声）或 **`SHOE SLAP! -80`**（`滴鞋上了！-80` + 镜头微震 + 拍鞋音效）。

### 1.2 P1 — 玩家自主步行洗手与出门（取消强制传送）
- **尿后自由漫游（[src/core/game_session.hpp](src/core/game_session.hpp)）**：
  - `FinalDrop` 判定结束后不再瞬移到洗手台或出口门，而是直接在当前小便池正前方交还第一人称自由行走控制（`GameBeat::Lobby` + `post_aim_phase = true`，憋意清零不再上涨）。
- **自愿洗手奖励 vs 不洗手直接开溜喜剧分支**：
  - 走到洗手台互动进入短暂的 `ExitFaucet` 动画流水洗手（完成后 `+250` 卫生奖励、`hands_washed = true`，交还控制让玩家自行走去大门）；
  - 期间依然可弹钢琴、贴纸巾、逛隔间；直接走到大门互动（推/拉门牌检查后）结算到 `ExhibitionSummary`：已洗手获洁净离场奖励与 **`[HYGIENE CERTIFIED]`** 印章；**不洗手直接开溜**触发冷幽默吐槽（*“不洗手就直接溜了？！”*）并在 CPU 作品卡与结算铭牌盖上 **`[UNWASHED ESCAPE]`** 喜剧徽章。

### 1.3 P1/P2 — 随机男厕广播舞曲 & 抛物线手势音游轨（`← ↑ ↓ →`, `V`, `∧`, `O`）
- **纯无头零分配识别器（[src/core/gesture_rhythm.hpp](src/core/gesture_rhythm.hpp)）**：
  - 固定 72 采样滑动环形缓冲（`0.60s @ 120Hz`），输入统一为瞄准角增量 `(aim_delta_yaw, aim_delta_pitch)`，天然兼容键鼠、触控与手柄；
  - 精准识别 `←`、`→`、`↑`、`↓` 方向甩动、`V`（先下后上折线）、`∧`（先上后下拱弧）与 `O`（顺/逆时针 `>= 240°` 完整画圈），静置抖动严格零误报。
- **低概率初始/半途突袭广播与顶部音游轨**：
  - 约 26% 轮次触发男厕广播音乐（初始播放或瞄准中途突然响起），播放 3 首程序化带瓷砖混响的动感曲目并自动赋予声学掩护窗口；顶部展示无遮挡横向节拍轨与 7 种手势图标，踩点弹出 `PERFECT!` / `GREAT!`、金色火花与风格加分，漏拍仅轻微晃动绝不强制失败。

### 1.4 P2 — 完整 88 键立式/三角男厕钢琴 + 宽敞音乐厅布局 + 4 轨音游模式
- **两款 3D 钢琴与新宽敞布局（[src/core/piano.hpp](src/core/piano.hpp)、[src/core/run_generator.hpp](src/core/run_generator.hpp)、[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)）**：
  - 保留 `Classic`（`50%`）最高权重；标准布局以 `22%` 概率在左前墙边生成紧凑**立式钢琴（`Upright`）**；新增宽敞 **`GrandHall`（10%）** 与 **`GrandHallWindow`（6%）** 布局（向左拓展至 `X=-5.20`、向前拓展至 `Z=4.40`），在左侧沙龙区摆放带支杆琴盖、金弦音板与琴凳的**三角钢琴（`Grand`）**，四周留足无穿模步行通道。
- **真 88 键几何（A0–C8：52 白键 + 36 黑键）与十二平均律复音合成（[src/audio/audio_engine.hpp](src/audio/audio_engine.hpp)）**：
  - 每枚琴键拥有精确世界 AABB、悬停高亮与按下回弹动画；12 复音零堆分配钢琴合成器按 $f = 440 \cdot 2^{(n-69)/12}$ 实时发声并带男厕瓷砖短延迟混响。
- **严格双轨互动规则**：
  - **直接左键/点击任意白键或黑键**（黑键射线优先级严格高于白键）：立刻下压该键并奏响精确音高，停留在 Lobby 自由弹奏，**不进入**小游戏；
  - **点击非琴键琴体/琴凳或瞄准钢琴按 `E`**：进入 4 轨（`D F J K`）**`GameBeat::PianoRhythm`**（无条件解锁光标，支持键鼠与触屏点击轨道，内置《致爱丽丝》《小星星》《婚丧进行曲串烧》3 首公版曲目，连击里程碑触发鼓掌吐槽与单轮封顶 `45` 体面币奖励，`Esc` 随时退回 Lobby）。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 ~ v0.1.6 历史里程碑**：全部验收发布。
- [x] **v0.1.7 Stage 1 — 纯无头核心模块**：`piano.hpp`、`gesture_rhythm.hpp`、`data_models.hpp`、`input_semantics.hpp`、`acoustics.hpp`、`run_generator.hpp`、`exhibition_card.hpp`。
- [x] **v0.1.7 Stage 2 — 状态机与程序化复音音频**：`game_session.hpp` 全面整合四大支柱、`audio_engine.hpp` 新增 12 复音 88 键钢琴 + 3 首广播舞曲 + 新喜剧音效。
- [x] **v0.1.7 Stage 3 — 3D 钢琴/宽敞布局、动态 88 键、粒子与 Desktop HUD/UI**：`mesh_builder.hpp`、`particle_system.hpp`、`hud_renderer.hpp`、`ui_overlay.hpp`、`main.cpp`。
- [x] **v0.1.7 Stage 4 — Web 完整交互同步、三语本地化与子集字体**：`web/index.html`、`CMakeLists.txt`、`assets/i18n/*.json`、`gp_ui_subset.ttf`（`1,324` 码位，`0 missing`）。
- [x] **v0.1.7 Stage 5 — 无头 C++23 单元测试（23 套件 / 18,877 断言全绿，`-Wall -Wextra -Werror` 零警告） & Playwright E2E 扩展**。
- [x] **v0.1.7 Stage 6 — 四端 CI / Pages 全绿、实机帧逐帧视觉验收精修与 `v0.1.7` 发布**。

---

## 3. `v0.1.7` 根因修复记录与实机视觉验收日志

### 3.1 实际排障与升维根因修复（零范围降级）
1. **88 键钢琴宽相位射线盒“身处包络内拒判”根因（[src/core/piano.hpp](src/core/piano.hpp)）**：
   - *现象*：玩家走近琴键时射线原点落入宽相位外框内部，原 `if (tmin < 0.05f) return false;` 导致宽相位直接剪枝。
   - *治本修复*：为 `piano_detail::ray_box` 增加 `bool allow_inside = false`，宽相位包围盒启用 `allow_inside = true`（仅校验 `tmax >= 0.02f`），叶节点琴键/琴体盒保持 `tmin >= 0.05f` 与黑键优先判定，88/88 琴键射线全通过。
2. **手势识别 `V` / `∧` 被误判为 `O` 圆圈根因（[src/core/gesture_rhythm.hpp](src/core/gesture_rhythm.hpp)）**：
   - *现象*：开口 `V` 折线绕包围盒质心扫角可达 ~250°，超过原 `240°` 阈值导致误触发 `Circle`。
   - *治本修复*：`matches_circle()` 升级为双重几何不变式——累计扫角 `>= 270°`（`4.712 rad`）**且**首尾闭合距离 `<= max_span * 0.72f`，7 类手势（`← ↑ ↓ → V ∧ O` 含顺/逆时针）与静置微抖动 100% 精准区分。
3. **Web 端弹窗 `Escape` 与 `D/F/J/K` 双重触发根因（[src/app/main.cpp](src/app/main.cpp)、[web/index.html](web/index.html)）**：
   - *现象*：在 Web 端 4 轨钢琴/设置弹窗按 `Escape` 时，`window.keydown` 先调用 `gp_web_close_modal()` 回到 Lobby，随后同帧 SDL 事件队列又处理 `SDL_SCANCODE_ESCAPE` 误开暂停菜单；`D/F/J/K` 在 Web 端亦会被 `window.keydown` 与 SDL 各触发一次。
   - *治本修复*：在 `AppState` 引入 `web_modal_esc_debounce`（关闭弹窗置 `0.25s` 屏蔽同拍重复 SDL `Escape`），并将 `SDL_SCANCODE_D/F/J/K` 钢琴轨按键限定于非 Emscripten 桌面端；在 `tools/web_smoke_test.mjs` 中新增 `Esc` 退出后 `180ms` 稳定停留 `beat === 0` 永久回归守卫。
4. **实机帧逐帧视觉验收精修（[web/index.html](web/index.html)、[src/app/main.cpp](src/app/main.cpp)）**：
   - 审阅 CI 渲染帧后立即消除三项视觉瑕疵：① `FinalDrop` 结果弹出期间隐藏顶部 `#hud-banner`，消除与居中金/红结果卡的文案重复；② `#banter-toast` 下移至 `top: max(106px, ...)`，彻底避开右上角尴尬/风格条；③ 修正 `LaggingMirrorSelf` 经 `rotate_y(pi/2)` 后的贴镜面压缩轴（由 `scale({0.06, 0.58, 0.72})` 改为 `scale({0.72, 0.58, 0.06})`），使镜中倒影贴合镜面且不穿出洗手台。

### 3.2 `Post-Run Review`（供最终复核）
- **玩法完整性（零妥协）**：`PROPOSAL v0.1.7` 全部 P0/P1/P2 项均已实装并经无头单元测试（`23` 套件 / `18,877` 断言，`-Wall -Wextra -Werror` 零警告）、四端 CI（Windows MSVC / Linux GCC / macOS AppleClang / WebAssembly WebGL2）、Playwright E2E 与 28 张实机截图验收闭环：
  - `23_v017_final_drop_verdict.png`：1:1 同步缩圈、`Space` 尾段水滴爆发与 0.52s 居中金卡（无重复顶条）；
  - `03_faucet_wash.png`：尿后自由走动到洗手台流水洗手（`+250`）且右上角吐槽气泡零遮挡；
  - `24_v017_gesture_rhythm_track.png`：男厕广播舞曲触发声学掩护与顶部矢量手势轨（`V` / `∧` 等清晰滑行）；
  - `25_v017_upright_piano_88keys.png` & `26_v017_grand_piano_88keys.png`：立式钢琴与宽敞音乐厅三角钢琴（带支杆琴盖、金弦、乐谱与红毡 88 枚黑白键），单键直点发声停留大厅；
  - `27_v017_piano_rhythm_4lane.png`：点击琴体或按 `E` 进入 4 轨（`D F J K`）音乐会，光标无条件解锁、可点击轨道、`Esc` 干净退回大厅。
- **默认值与审美权衡记录**：
  - 广播舞曲总触发率约 `26%`（开局 `11%` + 瞄准中途突袭 `15%`），`Classic` 维持 `50%` 最高基准权重，`GrandHall`（`10%`）+ `GrandHallWindow`（`6%`）总计 `16%` 生成三角钢琴，标准布局 `22%` 生成立式钢琴；
  - 钢琴 4 轨音游单轮体面币上限锁定为 `45` 枚，既鼓励摸鱼开独奏会又不破坏饮料经济平衡。
- **合规与发布卫生**：单线程 Wasm（`1 MiB` 栈）、Release/Web 彻底剥离 ImGui、子集字体 `gp_ui_subset.ttf`（`1,324` 码位，`0 missing`）、`git remote -v` 零明文凭证。
