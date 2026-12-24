# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.8` World Restroom Topologies, Divider/Density Variations, Diegetic Interaction Cleanup & Talkable Cleaning Auntie）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`～`v0.1.7` 与 **`PROPOSAL v0.1.8 — World Restroom Topologies, Divider/Density Variations, Diegetic Interaction Cleanup & Talkable Cleaning Auntie`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部数学或网格构建优化，**严禁以熔断为由将多拓扑建筑退回单一矩形、省略真多 AABB L 形拐角碰撞、省略破损/缺失隔板或超高密度微间距小便池、在 `web/index.html` 残留已删除底栏按钮或跳过可对话保洁阿姨**。

---

## 1. `v0.1.8` 目标架构与核心不变量

### 1.1 P0 — 单一事实来源 `FloorPlanSpec`（[src/core/floor_plan.hpp](src/core/floor_plan.hpp)）
- **统一局部坐标系 `Pose2D{pos, yaw}`**：
  - 彻底解除对“小便池必在 `-Z`、大门必在 `+Z`、洗手台必在 `-X`、售货机必在 `+X`”的硬编码假设；
  - 所有设施（每个小便池槽位、大门+走廊、洗手台/镜子/纸巾盒、自动售货机、卫生评比表、隔间马桶排、烘手机、外景窗、立式/三角钢琴）均通过 `Pose2D` 定义规范局部帧与碰撞体；
  - 房间建筑由 `floor_zones`（支持 1～2 个多 AABB 联合，用于真实 L 形拐角）、`walls`（带门洞/外景窗洞口与朝向法线）、`obstacles`（中心岛、隔间、柜体、钢琴）驱动，**漫游碰撞、射线拾取、流体瞄准、水渍投影、湿纸巾贴合、邻居站位、走廊路人视线、保洁阿姨巡逻与 3D 渲染 100% 同源**。

### 1.2 P1 — 9 种世界男厕建筑平面图（`classic` 保持最高单概率）
- 确定性按权重从 9 种真实差异拓扑抽取（`Classic` 占 `32%` 最高，其余 8 种 `7%～10%`）：
  1. `classic`（32%）：经典矩形男厕基准；
  2. `side_door_right_urinals`（10%）：左侧墙进门、右侧 `+X` 墙小便池，进门立刻 90° 空间转角；
  3. `mirrored_classic`（9%）：左右完整镜像布局；
  4. `l_shaped`（10%）：真双翼 2-AABB L 形平面，存在真实盲区拐角（阻挡穿入缺角、允许绕弯进入小便池翼）；
  5. `narrow_corridor`（9%）：狭长地铁/旧商场窄巷男厕，配高混响瓷砖回声（`reverb_scale = 1.48`）；
  6. `center_island`（8%）：带独立中岛双面背靠背小便池的宽敞大厅，支持绕中岛 360° 环行；
  7. `compact_mixed`（7%）：紧凑咖啡馆/校园小隔间，1～2 个小便池紧邻单间马桶；
  8. `grand_hall`（8%）：宽敞钢琴沙龙厅，固定配备三角钢琴；
  9. `open_scenic`（7%）：大跨度全景窗/半开放观景廊，必带主题匹配外景。
- **可组合修饰符**：兼容隔间马桶（0～3 间）、外景窗、开着的大门、立式/三角钢琴、按房型缩放的瓷砖混响；玩家出生恒面向室内方向；`InvertedCeilingUrinal` 候选点严格约束在有效天花板投影区内。

### 1.3 P1 — 隐私隔板工况 & 超高密度肩并肩微间距小便池
- **`DividerState`（`Normal` ~72% / `Broken` ~14% / `None` ~14%）**：
  - `Broken` 渲染明显歪斜/脱落挂架的破损隔板；
  - `None` 完全移除所有隔板，在有邻位 NPC 时略微放大社恐尴尬上升倍率并触发吐槽。
- **`ultra_dense_urinals`（低概率 ~13%）**：
  - 在兼容墙面紧贴塞入 `5～6` 个迷你紧凑型小便池（`0.46m` 间距、无隔板），网格、SDF 命中区、逐槽射线盒与邻位站位严格同步，触发“这间距连胳膊肘都架不开……”吐槽。

### 1.4 P0/P1 — 回归纯粹场景化交互（清理 `web/index.html` 冗余底栏按钮）
- 从 `web/index.html` 的 `#hud-actions` 彻底移除 `#btn-door`、`#btn-piano`、`#btn-tissue`、`#btn-wet-tissue`、`#btn-stick-tissue`、`#btn-wash-hands`、`#btn-exit-door`、`#btn-sink-cover`；
- 仅保留精简的顶层大厅快捷项（Rush / 售货机 / 镜子设置 / 评比表图鉴），所有 3D 设施交互完全回归走近瞄准准星提示 + `Click / E`（88 键琴键直点弹音、琴体或 `E` 进 4 轨音游）。

### 1.5 P2 — 可对话保洁阿姨（`MoppingAuntie`）
- 大厅中可用射线直接瞄准保洁阿姨（`LobbyTarget::CleaningAuntie`）并按 `Click / E` 搭话；
- 搭话暂停拖地步态并转身面向玩家，根据当前战况（尿裤子 / 墙面湿纸巾 / 地上溅射水渍 / 三角钢琴 / 天花板倒挂尿兜 / 无隔板 / 日常寒暄）输出情境化冷幽默台词；
- 弹出非阻塞 `[Space] 不好意思阿姨！` 快速回复提示，按 `Space` 可缓和尴尬值并获得单轮一次 `+10` 体面币奖励与暖心回话。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 ~ v0.1.7 历史里程碑**：全部验收发布。
- [x] **v0.1.8 Stage 1 — `FloorPlanSpec` 与 9 种建筑拓扑核心**（`floor_plan.hpp`、`math.hpp`、`data_models.hpp`、`piano.hpp`）。
- [x] **v0.1.8 Stage 2 — 生成器、会话状态机、隔板/高密度与可对话阿姨整合**（`run_generator.hpp`、`game_session.hpp`、`audio_engine.hpp`）。
- [x] **v0.1.8 Stage 3 — 通用平面 3D 网格/渲染、破损隔板与 Desktop UI 适配**（`mesh_builder.hpp`、`ui_overlay.hpp`、`main.cpp`）。
- [x] **v0.1.8 Stage 4 — Web 底栏瘦身、三语本地化与子集字体重建**（`web/index.html`、`assets/i18n/*.json`、`gp_ui_subset.ttf` `1,388` 字形 `0` 缺失、`CMakeLists.txt`、`release.yml`）。
- [x] **v0.1.8 Stage 5 — C++23 全拓扑无头单元测试（`-Wall -Wextra -Werror`）**（`tests/test_core.cpp`：`26 / 26` 用例、`21,358 / 21,358` 断言全绿、`0` 警告）。
- [x] **v0.1.8 Stage 6 — Web E2E 回归扩展、四端 CI / Pages 全绿、多拓扑实机帧审计与 `v0.1.8` 发布**。

---

## 3. `v0.1.8` 实机视觉帧审计与根因修复记录

通过 Playwright 无头 Chromium（WebGL 2）采集并逐帧肉眼审计了 **13 张 `v0.1.8` 实机渲染帧**：
- **6 种独立世界男厕拓扑首帧验证**：`classic`、`side_door_right_urinals`（侧门进门即见右侧 `+X` 墙小便池 + 立式钢琴/售货机）、`l_shaped`（真实双翼盲角 + 外景窗 + 隔间）、`narrow_corridor`（复古窄巷地铁男厕 + 远端双隔间 + `1.48x` 强瓷砖混响）、`center_island`（赛博夜店双面背靠背中岛 + 左右环行通道）、`open_scenic`（大跨度落地窗 + 城市天际线）、`grand_hall`（宽敞三角钢琴沙龙）。
- **隔板工况、高密度微间距与可对话阿姨验证**：倾斜挂架破损隔板（`08_v018_broken_dividers.png`）、无隔板（`09_v018_no_dividers.png`）、6 槽肩并肩超高密度迷你小便池（`10_v018_ultra_dense_urinals.png`）、90° 旋转房间实战瞄准黄金环（`10b_v018_rotated_room_aiming.png`）、精简 4 键底栏无冗余快捷按钮（`01_v018_clean_hud_classic.png`）以及可对话保洁阿姨与 `[Space] “不好意思阿姨！”` `+10` 体面币反馈（`11_v018_talkable_auntie.png`、`12_v018_auntie_replied.png`）。
- **实机视觉审计当场揪出并修复的 3 项细节缺陷（`3f8b66a`）**：
  1. **中岛/内墙射线遮挡**：首轮审计发现 `CenterIsland` 出生直视中岛时会穿透中岛高亮背面隔间门；已在 `GameSession::update_lobby_raycast()` 顶部加入 `fp.island_box` 与 `fp.walls` 遮挡深度截断，二轮实机帧确认彻底消除穿墙悬停；
  2. **倒挂天花板尿兜贴顶高度**：首轮审计发现倒挂尿兜在 `y=3.05` 直接绕 Z 翻 180° 后下沿低至 `y=1.55m`（接近视线高度）；改为贴顶挂载（`y = cu_pos.y + 0.42f`，下沿稳居 `1.97m..3.02m`），二轮帧视野清爽无遮挡；
  3. **保洁阿姨淡定正脸细节**：在 `build_mopping_auntie_mesh()` 正面 `+Z` 新增淡定像素双眼、平眉与嘴型，搭话转身面对玩家时喜剧表现力拉满。

---

## 4. `Post-Run Review`（`v0.1.8` 总结与取舍说明）

1. **零熔断降级承诺兑现**：`PROPOSAL v0.1.8` 全部 P0/P1/P2 玩家可见需求 100% 完整落地——单一事实来源 `FloorPlanSpec`、9 种差异世界男厕平面图（`classic` 32% 最高单概率）、真 2-AABB L 形盲角阻挡、破损/缺失隔板与 5～6 槽超高密度微间距小便池、`web/index.html` 8 个冗余底栏快捷按钮彻底移除、以及可射线交互+情境台词+`[Space]` 快速道歉的保洁阿姨。
2. **房间混响比例**：`AudioEngine` 通过无锁原子 `room_reverb_scale_` 实时驱动双声道瓷砖延迟混响，使 `narrow_corridor`（`1.48x`）与 `open_scenic`（`0.78x`）具有清晰可辨的空间声学反差。
3. **测试与字库覆盖**：26 组无头 C++23 单元测试（`21,358` 断言，`-Wall -Wextra -Werror` 零警告）、`assets/fonts/gp_ui_subset.ttf`（`1,388` 字形、`654.4 KB`、`0` 缺失）与四端 CI / GitHub Pages / GitHub Releases 流水线全链路绿灯验证。
