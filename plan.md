# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.10` Bounce-Free Mouse Look, Automatic Walk-Out Round Exit, HiDPI-Safe HUD, Isolated `dev` Pages Preview & 50/50 Stylized Bunny Server Variants）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件面向 `PROPOSAL.md`、`v0.1.1`～`v0.1.9` 与 **`PROPOSAL v0.1.10`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：允许优化内部实现细节（如双路径 Pages 工件保活方式、尖峰过滤阈值、相机站台过渡标记与程序化网格拆分），**严禁以熔断为由**：
> - 保留 `Lobby` 自由视角对 `cam_target_smooth` 的 `lerp_v3` 滞后，或省略 Pointer Lock 2 帧预热与尖峰过滤；
> - 在 `post_aim_phase` 走过已打开大门时仍强制要求点击门扇才能结算；
> - 让 WebGL 2D HUD 进度条在 1.25x–2.0x HiDPI 下未缩放或与 `#hud-top` 重叠；
> - 允许 `dev` 部署覆盖或破坏稳定的根路径 `/` 线上版本；
> - 省略 50% `ClassicDeadpan` 保留、50% 精细化 `AnimeBunnyGirl` 升级或 50/50 第二只兔耳姿态随机（`upright` vs `drooped`）。

---

## 1. `v0.1.10` 目标架构与五大核心支柱

### 1.1 P0 — 零回弹鼠标视角与 Pointer Lock 卫生（`src/core/input_semantics.hpp` + `src/app/main.cpp` + `src/core/game_session.hpp`）
- **纯无头 `MouseLookFilter`**：
  - **2 帧 Pointer Lock 过渡预热**：每次获取或释放 Pointer Lock（无论经 SDL 相对鼠标模式还是浏览器 `pointerlockchange`）均丢弃随后 2 个渲染帧内的相对鼠标增量，彻底杜绝 Chromium/SDL3 光标回中跳变；
  - **非物理尖峰过滤**：丢弃单事件 `|dx| > 160` 或 `|dy| > 160`（以及非有限值）的异常跳变，同时保留快速有意甩动；
  - **洁净拖拽/锁指针交接**：`Lobby` 未锁状态下点击画布请求 Pointer Lock 时，抑制当次按住期间的未锁拖拽增量直至松键，避免未锁拖拽与异步锁指针回中叠加；
  - **统一灵敏度**：在 `GameSession::step_lobby()` 中将 `save_.settings.mouse_sensitivity` 同步应用到 `Lobby` 自由视角，与 `Aiming` 手感一致。
- **零延迟 `Lobby` 自由视角相机**：
  - 正常 `Lobby` 漫游（含室内与三大室外场馆）直接由 `player_yaw` / `player_pitch` 计算 `cam_eye_smooth` 与 `cam_target_smooth`，零 `lerp_v3` 滞后；
  - 仅在进入/退出各交互站点（售货机、镜子设置、评比表、钢琴音游、洗手台、出口大门、Approach）时保留平滑指数过渡。

### 1.2 P0 — 尿完迈出门自动触发结算（`src/core/game_session.hpp`）
- 在 `step_lobby()` 中完成 `resolve_combined_walk()` 后：当 `snap_.post_aim_phase && snap_.lobby_door_open && fp.door_pose.to_local(snap_.player_pos).z > 0.65f` 时，自动调用 `enter_exit_door()` 进入推/拉门结算并通往 `ExhibitionSummary`。
- 完整保留两种卫生分支：未洗手迈出门稳定记录 `unwashed_escape == true`，洗手后再迈出门稳定记录 `clean_wash_exit == true`；9 种旋转/镜像拓扑统一基于 `door_pose.to_local()` 零偏差触发；尿前（`post_aim_phase == false`）自由探索室外零回归。

### 1.3 P0 — HiDPI 安全顶部 HUD 与动态防遮挡布局（`src/app/hud_renderer.hpp` + `src/app/main.cpp` + `web/index.html`）
- **DPI 缩放 WebGL 2D HUD**：由 `pix_w / css_w`（实际 framebuffer/CSS 比值）计算 `dpi_scale`，缩放 `HudRenderer` 中所有进度条坐标、边距、字轨高度、准星与圆环，并接收 Web 端实时测量的 `#hud-top` 底边 `top_inset_css`，确保 1.0x–2.0x 屏幕下左上（`tau`+屏息）与右上（尴尬+Style）条始终位于 `#hud-top` 胶囊下方零重叠。
- **换行安全的 HTML 布局**：在 `web/index.html` 中动态根据 `#hud-left` / `#hud-right-pill` 实时渲染底边定位 `#hud-hold-wrap`、`#hud-buff-bar`、`#hud-banner` 与 `#banter-toast`，彻底杜绝窄屏折行遮挡。

### 1.4 P1 — 隔离 `dev` 分支与非破坏性双路径 GitHub Pages（`/` 稳定 + `/dev/` 预览）
- **分支与发布工作流**：
  1. **日常开发在 `dev` 分支推进**（`git checkout dev` → 提交推送），自动触发 4 端 CI（`.github/workflows/ci.yml`）与 `/dev/` 预览部署（`.github/workflows/pages.yml`）；
  2. **非破坏性双路径 Pages 机制**：
     - 推送 `dev` 时：构建并运行 Playwright 冒烟测试（含 `/dev/` 子路径校验）→ 拉取当前线上稳定 `/` 文件并严格校验完整性（拉取失败则中止部署，绝不覆盖线上 `/`）→ 将新构建放入 `site/dev/` 合并发布；
     - 推送 `main` 时：构建并冒烟测试稳定版放入 `site/` 根目录 → 尽量保留现有线上 `/dev/` 预览目录 → 发布至 `/`；
  3. **验收合入与打标**：在 `https://dwwlsm.github.io/golden-parabola/dev/` 实机验证通过后，快进/合并 `dev` 至 `main`，等待 `main` CI 与根路径 `/` Pages 全绿后推送 `vX.Y.Z` 标签触发 `.github/workflows/release.yml` 自动产出三端便携包；
  4. **相对路径与通道标识**：全部 Web 资源保持相对路径；仅在路径匹配 `/dev/` 时于左下角显示不遮挡 HUD 的精简 `DEV` 徽章，根路径 `/` 隐藏。

### 1.5 P1 — 夜店 50/50 双版兔女郎服务员与 50/50 兔耳姿态（`src/core/exterior_venue.hpp` + `src/core/run_generator.hpp` + `src/app/mesh_builder.hpp` + `src/app/exterior_mesh_builder.hpp`）
- **确定性 50/50 双版本**：
  - 50% `ClassicDeadpan`：完整保留 `v0.1.9` 平胸淡定“兔男郎”模型（并配专属冷幽默着装台词）；
  - 50% `AnimeBunnyGirl`：使用平滑椭球体、锥形四肢与椭圆截台原语构建高完成度银白发二次元兔女郎模型——光泽纯黑抹胸兔女郎装配绯红心形领边与露背下沿滚边、清晰立体的女性胸腰臀曲线、高马尾绯红发圈与垂至腰后的多段银白长马尾、纯白蓬松兔尾、透黑丝袜与大腿袜带、红底细高跟鞋、白袖口与绯红臂环、蓝紫高光二次元大眼、银色托盘配天蓝马提尼与加柠檬片的绯红冰饮。
- **确定性 50/50 第二只兔耳姿态**：一只兔耳始终挺立微外倾，另一只兔耳每轮按种子 50/50 在 `upright`（双耳挺立）与 `drooped`（中段折耳俏皮前垂）之间切换。

---

## 2. 迭代阶段清单

- [x] **v0.1.10 Stage 1 — 源码审计与 `plan.md` 架构设计**
- [x] **v0.1.10 Stage 2 — `MouseLookFilter` 防回弹输入、零滞后 `Lobby` 相机与尿完迈出门自动结算**
- [x] **v0.1.10 Stage 3 — HiDPI WebGL 2D HUD 缩放与 HTML 换行安全动态锚定**
- [x] **v0.1.10 Stage 4 — 50/50 双版夜店兔女郎模型（含 50/50 兔耳姿态）、三语台词与子集字库重建**（`1,533` 字形，`724.5 KB`，`0` 缺失）
- [x] **v0.1.10 Stage 5 — `dev` 分支建立、双路径非破坏性 Pages & CI 扩展与 `DEV` 通道徽章**（已放行 `github-pages` 环境 `dev` 分支策略并实测 `/` 稳定版与 `/dev/` 预览版共存）
- [x] **v0.1.10 Stage 6 — C++23 无头单测（`33 / 33` 用例、`22,221` 断言、`0` 警告）、1x/2x HiDPI & `/dev/` 子路径 Web E2E 与双轮实机视觉帧审计**
- [x] **v0.1.10 Stage 7 — `dev` 预览验证、合入 `main`、四端 CI/双路径 Pages 绿灯与 `v0.1.10` 发布**

---

## 3. `v0.1.10` 实机视觉帧双轮审计与根因修复记录

通过 Playwright 无头 Chromium（WebGL 2，覆盖 `deviceScaleFactor: 1` 与 `deviceScaleFactor: 2`）采集并逐帧肉眼审计了两轮 `v0.1.10` 实机渲染帧：
- **1x / 2x HiDPI HUD 审计**：`05_v0110_hud_1x_aiming.png`、`06_v0110_hud_2x_lobby.png`、`07_v0110_hud_2x_aiming.png` 均实现像素级等比缩放，`#hud-top` 与 WebGL 左上/右上进度条、`#hud-hold-wrap`、`#banter-toast` 完全零重叠。
- **首轮 `AnimeBunnyGirl` 审计（`a29806d`）发现并根治的 4 项精修项（`362750f`）**：
  1. **下巴叠层椭球高光条**：首轮叠加的独立下巴椭球上沿在嘴角处产生亮斑，统一为平滑单一动漫头型椭球后脸颊与唇线完全干净；
  2. **露背肩胛球偏凸**：将背部肩胛过渡椭球扁平化（`rz: 0.036 -> 0.020`），二轮背面帧呈现平滑流畅的露背线条；
  3. **绯红心形领边圆润度与高马尾细化**：将心形领边升级为每侧 3 段贴合曲线并将马尾圆周细分升至 `16` 段，胸腰臀曲线与银白长马尾观感显著提升；
  4. **正面视角折耳可读性**：将 `Drooped` 第二只兔耳前垂外展角略微向外展开，二轮正面与背/3/4 视角均可一眼识别俏皮折耳轮廓。

---

## 4. `Post-Run Review`（`v0.1.10` 总结与取舍说明）

1. **零熔断降级承诺兑现**：`PROPOSAL v0.1.10` 全部 P0/P1 玩家可见与工程隔离需求 100% 落地——2 帧 Pointer Lock 预热 + 160 px 尖峰过滤 + 洁净拖拽交接 + 零滞后 `Lobby` 自由视角 + 统一灵敏度；尿完走过已开大门自动触发结算（9 拓扑通用、洗手/未洗手双分支完整、尿前室外探索零回归）；1.0x–2.0x HiDPI 安全顶部 HUD 与动态换行锚定；`dev` 分支隔离与 `/` + `/dev/` 非破坏性双路径 GitHub Pages；以及夜店 50/50 `ClassicDeadpan` / `AnimeBunnyGirl` 与 50/50 `upright` / `drooped` 兔耳姿态。
2. **双路径发布工作流约定**：后续开发默认在 `dev` 分支迭代推送并于 `https://dwwlsm.github.io/golden-parabola/dev/` 预览验收，确认无误后再合入 `main` 更新稳定根路径 `/` 并打 `vX.Y.Z` 标签触发三端桌面 Release。
