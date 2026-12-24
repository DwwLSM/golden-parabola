# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.9` Explorable Exterior Venues, Hold-It Extension Pickups & Wild Drink Buffs）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`～`v0.1.8` 与 **`PROPOSAL v0.1.9 — Explorable Exterior Venues (Full School, Nightclub w/ Bunny Girl NPC & Office), Hold-It Extension Pickups & Wild Drink Buffs`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部网格批处理、碰撞分区与渲染实现优化，**严禁以熔断为由将室外场景退化为不可行走的小走廊、省略 90 年代校园多区探索（走廊+可进教室+小卖部+阳台楼梯间）、省略三大主题任一室外场馆、省略延憋道具或野饮料实战数值增益（延长 `tau` 游玩时长+倍率/词条）、省略夜店可交互兔女郎服务员 NPC、破坏 9 种拓扑大门对齐或往 `#hud-actions` 回塞设施快捷按钮**。

---

## 1. `v0.1.9` 目标架构与核心不变量

### 1.1 P0 — 门控室外穿行 & 基于 `door_pose` 的拓扑无关挂载（[src/core/exterior_venue.hpp](src/core/exterior_venue.hpp)）
- **规范外向局部坐标系**：所有室外场馆几何、可行走多 AABB 区域、内部门洞桥、静态碰撞障碍、可拾取物与室外 NPC 全部定义在 `FloorPlanSpec::door_pose` 局部空间（`z = 0` 为男厕门框，`+Z` 朝室外延伸，室外墙起始于 `z = 0.06` 杜绝与内墙 Z-fighting）。
- **9 种拓扑 100% 自动对齐**：包括 90° 旋转的 `side_door_right_urinals`、镜像 `mirrored_classic`、双翼盲角 `l_shaped`、`narrow_corridor`、`center_island`、`compact_mixed`、`grand_hall`、`open_scenic` 与 `classic`，全部通过 `door_pose.to_local / to_world` 零偏差衔接。
- **门控通行与无缝返回**：`lobby_door_open == false` 时大门严格阻挡穿行；`Click / E` 打开大门后，穿过门洞桥（`|dl.x| <= 0.36, dl.z in [-0.55, +0.55]`）自由进出室外；从室外触发 Rush 或回厕瞄准均先经门洞回室不穿墙。

### 1.2 P0 — 三大主题完整可探索室外场馆
1. **90 年代校园（`retro_school_90s_v1`）**：
   - 主教学走廊（绿白墙裙、走廊储物柜、黑板报、饮水机、外墙大窗）；
   - **可进入教室**（1.40m 敞开门洞、黑板、讲台、课桌椅与宽敞过道、窗外校园树影）；
   - **小卖部窗口**（条纹遮阳篷、柜台罐装零食、可抓取饮料与道具）；
   - **楼梯间 & 走廊阳台眺望台**（下行楼梯护栏、外眺操场跑道/篮球场/教学楼远景）。
2. **赛博夜店（`cyber_nightclub_v1`）**：
   - 霓虹门厅、发光吧台与酒架、吧凳、紫色/洋红卡座沙发与发光玻璃桌、DJ 均衡器背景墙、室外低沉夜店节拍混响；
   - **可交互兔女郎服务员 NPC（PG-13 轻喜剧风）**：兔耳发箍、红领结、低领马甲/紧身礼服轮廓、淡定俏皮像素表情与发光托盘特调；`Click / E` 转身面对玩家，首次对话赠予托盘特调（每轮一次），对 Stage 2 发抖 / Stage 3 尿裤子 / 湿纸巾有专属台词，并提供非阻塞 `[Space]` 互动回复（不误触 Rush）。
3. **写字楼（`institutional_office_v1`）**：
   - 日光灯办公走廊、总经理办公室门牌与盆栽、开放式茶水间（饮水机、咖啡台、室外售货机、圆桌）与开放工位隔断区（电脑显示器、办公桌与“老板的枸杞保温杯”）。

### 1.3 P1 — 主题野饮料实战增益 & 延憋道具（全量有界、每轮重置）
- **12 种主题野饮料（每场馆 4 种，0 体面币）**：
  - 校园：玻璃瓶橘子汽水、冰袋酸梅汤、小卖部冲泡奶茶、课桌神秘保温杯（免费赌博）；
  - 夜店：扎啤大杯、霓虹特调鸡尾酒、卡座半罐能量饮料（免费赌博）、兔女郎特调赠饮（托盘领取）；
  - 写字楼：冰美式外带杯、气泡水易拉罐、茶水间免费速溶、老板的枸杞保温杯（免费赌博）。
  - **实战机制**：显著提升 `duration_scale`（实测延长 `Aiming` 的 `tau` 持续时间，上限 `+1.20`）+ 提升分数/节奏倍率或咖啡因微抖或炫彩水色或短时分叉奇效，同时带来即时的憋意张力抬升（激励限时冲刺回厕！）。
- **延憋道具（3 类机制）**：
  - 即时降压（冰敷袋 / 冰凉湿毛巾 / 强效薄荷糖盒）：直接降低 `hold_it_tension`（发抖初期还可拉回 Stage 1）；
  - 分心暂停（课桌漫画书 / 数学小测卷 / 夜店演出传单）：暂停憋意攀升数秒并点亮暂停指示；
  - 耐力慢攀（勒紧皮带 / 深呼吸海报）：降低本轮大厅剩余时间憋意攀升速率（下限 `0.45x`）。
- **室外尿裤子喜剧**：在室外触发 Stage 3 尿裤子时播放场馆专属社死台词并附加适度尴尬惩罚（`< 95` 永不软锁），仍可跑回室内洗手盆假装洗手溅湿善后。

### 1.4 P2 — 纯净场景化交互、HUD 增益徽章与三语全覆盖
- `web/index.html` `#hud-actions` 严格保持 4 键（`#btn-rush`、`#btn-vending`、`#btn-mirror`、`#btn-board`），**零室外设施快捷按钮**；
- 顶部憋意条下方紧贴渲染精简非遮挡增益胶囊（时长加成 / 倍率 / 暂停倒计时 / 减速倍率），不遮挡顶栏与憋意条；
- 完整补齐 `zh-CN` / `zh-TW` / `en-US` 本地化词条，重建 `assets/fonts/gp_ui_subset.ttf` 并确保 `0` 缺失字形。

---

## 2. 迭代阶段清单

- [x] **v0.1.0 ~ v0.1.8 历史里程碑**：全部验收发布。
- [ ] **v0.1.9 Stage 1 — `ExteriorVenueSpec` 与数据模型核心**（`exterior_venue.hpp`、`data_models.hpp`）。
- [ ] **v0.1.9 Stage 2 — 门控穿行、室外碰撞/射线、野饮料/延憋道具增益与兔女郎 NPC 状态机**（`game_session.hpp`、`fluid_sim.hpp`、`run_generator.hpp`）。
- [ ] **v0.1.9 Stage 3 — 三大主题室外场馆 3D 建筑、拾取物与兔女郎 NPC 网格构建**（`mesh_builder.hpp`）。
- [ ] **v0.1.9 Stage 4 — 室外渲染、增益 HUD 徽章、夜店/室外环境音效与 Web C ABI 整合**（`main.cpp`、`hud_renderer.hpp`、`ui_overlay.hpp`、`audio_engine.hpp`、`web/index.html`、`CMakeLists.txt`）。
- [ ] **v0.1.9 Stage 5 — 三语本地化词条补全与 `gp_ui_subset.ttf` 子集字库重建**（`assets/i18n/*.json`、`assets/fonts/gp_ui_subset.ttf`）。
- [ ] **v0.1.9 Stage 6 — C++23 无头全拓扑/全主题/道具/兔女郎单元测试（`-Wall -Wextra -Werror`）**（`tests/test_core.cpp`）。
- [ ] **v0.1.9 Stage 7 — Web E2E 全流程扩展、四端 CI 实机渲染帧采集与视觉审计修缮**（`tools/web_smoke_test.mjs`）。
- [ ] **v0.1.9 Stage 8 — `Post-Run Review` 更新、Pages / Release 绿灯验收与 `v0.1.9` 发布**。
