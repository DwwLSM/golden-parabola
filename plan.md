# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.6` 3-Stage Hold-It Comedy, Weighted Random Themes & Layouts, Interactive Doors & Wet-Tissue Decorating）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`～`v0.1.5` 与 **`PROPOSAL v0.1.6 — 3-Stage Hold-It Comedy (Tremble → Wet Pants → Sink Cover-Up), Weighted Random Themes & Layouts, Interactive Doors & Wet-Tissue Decorating`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部架构与几何/射线检测实现优化，**严禁以熔断为由降级、延迟或省略任何 P0/P1/P2 玩家可见需求**。

---

## 1. `v0.1.6` 目标架构与核心不变量

### 1.1 P0 — 无遮挡憋意条、三段式大厅憋尿喜剧、加权随机主题默认 & 降低开门概率
- **双端无遮挡憋意条（[src/app/hud_renderer.hpp](src/app/hud_renderer.hpp)、[src/app/ui_overlay.hpp](src/app/ui_overlay.hpp)、[web/index.html](web/index.html)）**：
  - 修复 Web 端顶部 `#hud-top` 胶囊遮挡左上角 `(22, 22)` 憋意条的问题：在 `#hud-top` 正下方新增独立的 `#hud-hold-wrap` 实时憋意百分比与进度条（>75% 脉冲红闪，发抖阶段显示 10s 倒计时，尿裤子阶段显示去洗手盆善后提示）；Desktop 端同步红闪脉冲与三阶段标签。
- **三段式憋意喜剧（保留 ~27.8s 基础攀升，取消生硬大厅瞬间定格，[src/core/game_session.hpp](src/core/game_session.hpp)）**：
  1. **阶段一（`HoldItStage::Climbing`，`0% → 100%`，`0.036/s`）**：维持完整憋意倍率奖励与镜子/评比墙/售货机暂停规则；
  2. **阶段二（`HoldItStage::Trembling`，`10.0s` 发抖缓冲窗）**：满 100% 后不立即定格，进入 10 秒发抖状态（镜头微颤、紧急红色横幅倒计时、冷幽默吐槽）；期间赶到可用小便池仍可正常开启正戏并享满额憋意倍率；
  3. **阶段三（`HoldItStage::WetPants`，卡通尿裤子自由漫游 + 洗手台善后结局）**：10 秒耗尽后在脚下留下卡通水渍并播放水花音效与吐槽，玩家仍可自由逛大厅、开关门或贴纸巾（小便池提示已空仓无法使用）；前往洗手盆互动（`LobbyTarget::Sink`）触发专属 **`CringeEndingType::SinkCoverUp`** 洗手台泼水善后定格并无条件解锁光标。
- **默认加权随机主题 & 降低开门频率（[assets/data/themes.json](assets/data/themes.json)、[src/core/save_system.hpp](src/core/save_system.hpp)、[src/core/run_generator.hpp](src/core/run_generator.hpp)）**：
  - `SaveSettings::equipped_theme_id` 默认改为 `"random"`（兼容旧存档显式主题 ID），每轮用确定性 `Pcg32` 按 `random_weight` 掷出主题：写字楼 `50%` > 90 年代学校 `32%` > 赛博夜店 `18%`；镜子设置双端均支持在「随机主题」与三套固定主题间切换；
  - `open_door_prob` 下调为写字楼 `0.06`、学校 `0.10`、夜店 `0.08`。

### 1.2 P1 — 倒挂小便池随机位置、建筑布局变体 & 可互动男厕大门/隔间门
- **倒挂小便池加权随机点位（[src/core/run_generator.hpp](src/core/run_generator.hpp)、[src/core/game_session.hpp](src/core/game_session.hpp)）**：
  - 保留中央默认点位 `(0.0, 3.05, 1.45)` 为最高概率（`55%`），其余 `45%` 分布于左/右小便池上方、洗手台侧与门口侧共 4 个备选天花板点位；发现判定改用抬头仰角 + 视线与实际生成坐标的点积对齐校验。
- **建筑布局变体（[src/core/data_models.hpp](src/core/data_models.hpp)、[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)）**：
  - `RestroomLayout::Classic`（`55%` 默认经典布局）、`StallsOnly`（`18%` 右侧新增 1–2 个带铰链门与低多边形陶瓷马桶的隔间，马桶互动触发冷幽默台词）、`ScenicWindowOnly`（`17%` 后墙上方开设全景外景窗与匹配三套主题的 3D 窗外风景盒：写字楼天际线云朵 / 90 年代校园绿树蓝天 / 赛博夜店霓虹雨夜）、`StallsAndWindow`（`10%` 隔间与全景窗同框组合）。
- **可互动男厕出口大门（[src/core/game_session.hpp](src/core/game_session.hpp)、[src/app/main.cpp](src/app/main.cpp)）**：
  - 正常轮次大门可通过点击/`E` 自由开合（门板与 3D PUSH/PULL 门牌随铰链平滑转动）；`OpenDoorPassersby` 轮次大门初始敞开，尝试关门触发卡死抖动动画与吐槽台词，保持走廊路人暴露机制不被破坏。

### 1.3 P2 — 干/湿纸巾“万物皆可贴”互动沙盒
- **纸巾盒拾取与洗手台沾湿**：在洗手台左侧放置 3D 纸巾盒（`LobbyTarget::TissueDispenser`，无限补充）；点击/`E` 拾取干纸巾，持干纸巾点击洗手盆（`LobbyTarget::Sink`）短暂放出水流并变为湿纸巾；右下角 3D 手持视觉与双端 HUD 清晰区分干/湿状态。
- **全表面法线对齐贴附（零堆分配固定 64 槽位池）**：持干/湿纸巾瞄准男厕内任意固体表面（墙面、镜子、大门、小便池、隔板、售货机、隔间墙/门、马桶、地面、天花板）点击/`E`，按精确射线-表面法线贴附持久纸巾贴片（换轮清空）；干纸巾采用洁白微皱立体折纸几何，湿纸巾采用专用 `WetTissue` 着色器呈现暗淡半透明湿边、平贴微垂与湿润高光；首次贴湿纸巾触发冷幽默吐槽。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 ~ v0.1.5 历史里程碑**：全部核心与内容特性验收并发布。
- [x] **v0.1.6 Stage 1 — 代码库审计、更新 `plan.md`、主题权重/开门概率与版本号**。
- [x] **v0.1.6 Stage 2 — 核心层：三段式憋意（Climbing → 10s Trembling → WetPants → SinkCoverUp）、加权随机主题、建筑布局与倒挂池随机点位、可互动大门/隔间门、干/湿纸巾状态机与全表面射线检测**。
- [x] **v0.1.6 Stage 3 — 3D 几何、着色器与音频：外景窗三主题风景盒、隔间与陶瓷马桶、纸巾盒、3D 干纸巾 & `WetTissue` 湿纸巾着色器、脚下尿裤子水渍、手持纸巾视图、门牌随门旋转与新增程序化音效**。
- [x] **v0.1.6 Stage 4 — 双端 UI、三语本地化与子集字体：无遮挡 Web/Desktop 憋意条与三阶段横幅、镜子随机主题项、全套新交互提示与吐槽文案、重跑 `subset_fonts.py`（`1,255` 码位，`0 missing`）**。
- [x] **v0.1.6 Stage 5 — 无头 C++ 单元测试（20 套件 / 18,169+ 断言全绿，`-Wall -Wextra -Werror` 零警告）**。
- [x] **v0.1.6 Stage 6 — 扩展 Playwright E2E 冒烟测试、四端 CI/Pages 全绿、实机帧逐帧验收精修并发布 `v0.1.6`**。

---

## 3. 实机渲染帧逐帧验收与根因精修（零功能降级）

1. **隔间门铰链开启方向（[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)、[src/core/game_session.hpp](src/core/game_session.hpp)、[src/app/main.cpp](src/app/main.cpp)）**：首轮实机帧中隔间门绕 `+Z` 铰链向视角一侧打开会略挡住隔间内马桶；改为绕 `-Z` 侧铰链向外转开（`-1.48 rad`），开门瞬间白瓷马桶与卷纸筒一览无余。
2. **邻位 NPC 去重防重合（[src/app/main.cpp](src/app/main.cpp)）**：当左右相邻坑位同时指向同一中间坑位站邻位 NPC 时会出现重叠穿模；增加邻位世界 X 坐标去重检查，彻底杜绝 Z-fighting。
3. **贴在门上的纸巾随门转动 + 背光墙干纸巾明度修正（[src/core/data_models.hpp](src/core/data_models.hpp)、[src/core/game_session.hpp](src/core/game_session.hpp)、[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)、[src/app/main.cpp](src/app/main.cpp)）**：
   - 审视实机帧发现：贴在关闭男厕大门上的纸巾在随后推开门时会留在原地；为 `PlacedTissueDecal` 增加 `attached_door` 铰链局部坐标绑定，贴在出口大门或隔间门上的干/湿纸巾从此**随门平滑开合转动**、永不悬空；
   - 为干纸巾批次提供独立柔和纸面环境光补偿，确保干纸巾在背光门板与任意朝向墙面上均保持**洁白立体折纸感**，与**暗淡半透明下垂湿边 + 湿润高光**的湿纸巾形成一眼可辨的鲜明反差。

---

## 4. `v0.1.6` Post-Run Review（供最终体验复核）

1. **无遮挡憋意条 & 三段式大厅喜剧**：确认 Web 与 Desktop 憋意条均无遮挡清晰展示（>75% 红闪）；约 27.8 秒满槽后进入 **10 秒发抖硬撑**（镜头微颤 + 紧急红框倒计时，期间冲向小便池仍可开局）；发抖耗尽后进入 **卡通尿裤子自由漫游**（脚下卡通水渍、小便池空仓提示、仍可逛大厅/开关门/贴纸巾），前往洗手盆互动触发专属 **《洗手台紧急善后》** 定格结局并解锁光标。
2. **默认加权随机主题 & 降低开门频率**：镜子设置默认选中「随机主题」（按写字楼 50% > 90 年代学校 32% > 赛博夜店 18% 权重每轮确定性切换，亦可手动锁定任意主题）；敞开门事件概率已调低为偶发惊喜。
3. **建筑布局变体、倒挂小便池随机点位 & 可互动大门**：默认经典布局与中央倒挂点位保持最高权重（~55%），同时可随机刷出带可开合隔间门与参观马桶的隔间布局，以及匹配三套主题的 3D 全景窗外风景（写字楼蓝天高楼 / 90 年代校园绿树教学楼 / 赛博霓虹雨夜）；正常轮次男厕大门可自由开关，敞开门异常轮次大门卡死抖动并吐槽。
4. **干/湿纸巾“万物皆可贴”沙盒**：在洗手台旁纸巾盒无限抽干纸巾，点击洗手盆接水浸湿，瞄准墙面、镜子、门板、小便池、隔间、马桶、地面或天花板点击即可法线对齐贴附（贴在门上的纸巾随门转动！），干纸巾洁白立体、湿纸巾暗淡微垂带湿润高光，首次贴湿纸巾触发冷幽默吐槽。
