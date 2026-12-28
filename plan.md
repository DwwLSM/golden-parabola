# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.15.0` dev 预览：大型漫展主题 Mega Comic-Con Exhibition Theme）

> [!IMPORTANT]
> **治理优先级与分支发布红线**
> - 决策优先级：**Proposal（玩家体验与工艺意图）→ 真实代码库与工程事实 → `plan.md`（动态工作假设）**。
> - **零降级红线**：不缩水成空旷盒子 MVP；按真实大型漫展体量（`84 m × 82 m × 14.5 m` 钢结构桁架展馆）分层打磨 5 大功能区、微道具、3D 程序化标牌图集、5 位原创漫展 Coser（含 60% 女装大佬反差梗）+ 3 位既有明星 Coser、数据驱动 `CoserSlot` 表、视锥裁剪与空间网格碰撞。
> - **STRICT `dev` ONLY**：版本号升至 `0.1.15.0`，仅提交并推送到 `dev` 分支；**严禁合入 `main`、严禁推送 `main`、严禁创建或推送 Release Tag**。

---

## 0. 前置基线修复（Pre-existing Windows MSVC Bug）
- **根因已定位**：`src/app/characters/linglong_azure.hpp:145` 中 `pts[std::max<std::size_t>(0u, i - 1u)]` 在 `i == 0` 时发生无符号整数下溢（`SIZE_MAX`），在 Windows MSVC Release 堆上读出越界字节导致 ~893 个顶点法线与坐标变成 `-nan`，使 `gp_core_tests` 2 个用例失败。
- **修复**：改为 `(i > 0u) ? (i - 1u) : 0u`，并在 `CMakeLists.txt` 中为 MSVC 补齐 `/Zc:__cplusplus`、`/Zc:preprocessor` 及 `/STACK:8388608`。

---

## 1. 空间总平面规划（`FloorPlanSpec::door_pose` 局部坐标系，兼容全部 9 种男厕拓扑）
原点 `z = 0` 为男厕大门门槛，`z < 0` 为男厕室内，`z >= 0.06` 为大型漫展场馆（总足迹 **`84 m × 82 m`**，主体挑高 **`14.5 m`**）：

| 区域 | 局部坐标范围 | 核心建筑与玩法内容 |
|---|---|---|
| **Zone 5 — 漫展洗手间连廊** | `x ∈ [-10, 10], z ∈ [0.06, 8.5], H = 4.2 m` | 门外“严禁 Coser 占坑换装 40 分钟”发光大牌、非阻塞排队铁马与 3 位焦急排队观众（大纸板剑/痛袋/看表）、地面引导胶带箭头、行李寄存架、绿色 EXIT 指示牌、通向主馆的巨型门廊拱门 |
| **Zone 1 — 宏伟迎宾大厅与安检入场区** | `x ∈ [-42, 42], z ∈ [8.5, 22.0], H = 14.5 m` | 12 m 宽巨型桁架迎宾拱门 (`GP-EXPO 2026`)、双侧场馆导览大屏、西侧蛇形铁马队列与电子检票闸机、道具武器安检台（泡沫大剑+量尺+安检标牌）、东侧彩色 Cosplay 行李寄存柜墙、无料/帆布袋派发长桌 |
| **Zone 2W — 商业展区（西侧 `A1–A4`）** | `x ∈ [-38, -6], z ∈ [22.0, 56.0]` | **A1** 机甲/手办巨型玻璃展柜亭（发光底座+大型人物立牌+桁架背板）；**A2** 扭蛋机乐园（12 台双层彩色透明球罩扭蛋机+兑币机）；**A3** 独立游戏试玩岛（8 台发光显示器试玩位+霓虹吊环）；**A4** 能量饮料赞助/女仆咖啡快闪摊（粉白条纹雨棚+饮品拾取+女装大佬小樱哥） |
| **Zone 2E — 同人摊位街（东侧 `B1–B4`）** | `x ∈ [6, 38], z ∈ [22.0, 56.0]` | 16 个差异化手工同人摊位（不同桌布配色、叠放同人本、挂满吧唧/亚克力挂件的网格架、立式价目牌、折叠椅、桌底纸箱、独立社团横幅）、悬挂式过道编号吊旗、地面彩色分道胶带、同人海报集章柱 |
| **Zone 3 — 中心主舞台与摄影广场** | `x ∈ [-24, 24], z ∈ [56.0, 80.5]` | 抬升 1.45 m 巨型主舞台（侧边楼梯、9.5 m 高钢桁架灯光架、三色舞台聚光灯与半透明光束锥、18 m×6.8 m 发光主 LED 大屏、线阵音箱柱、防爆护栏）+ 摄影广场（圆形地面拍照环、三脚架、柔光箱、反光板、焦点 Coser 阵容） |
| **Zone 4 — 美食区、贩卖机巷与咸鱼休息墙** | `x ∈ [-41.5, -24.5]` & `[24.5, 41.5], z ∈ [56.0, 80.5]` | 西侧美食街（珍珠奶茶/章鱼小丸子/拉面屋三座条纹蓬摊位+餐桌垃圾桶）；东侧 6 台发光自动贩卖机排+沿墙长椅+巨型痛袋/周边纸袋山+靠墙瘫坐喘气的累瘫观众+多项 Hold-It 续命/饮料拾取 |

---

## 2. 模块化架构与 60 FPS 性能预算
- **独立模块目录 `src/app/comic_con/`**（避免继续膨胀 `exterior_mesh_builder.hpp` 与 `main.cpp`）：
  - `comic_con_types.hpp`：`ZoneMeshChunk`、`Frustum6` 6 平面视锥裁剪、局部 AABB 转换工具。
  - `comic_con_graphics.hpp`：内存生成 `1024×1024` 漫展标牌与主舞台 LED 纹理图集（复用 `gp_ui_subset.ttf`，零外部图片依赖）。
  - `comic_con_hall.hpp` / `.cpp`：巨型展馆主体钢结构（沃伦屋顶桁架、天窗采光带、检修天桥、I 型钢柱网格、分区分色地坪、洗手间连廊与排队群像）。
  - `comic_con_zones.hpp` / `.cpp`：按区域分批构建 8 个静态 GPU Chunk（建筑壳、迎宾大厅、西商业区、东同人街、主舞台与摄影广场、美食休息区、半透明光束与玻璃、纹理标牌面片），渲染时按 AABB 视锥裁剪。
- **空间网格碰撞加速（`src/core/exterior_venue.hpp`）**：
  - 扩充 `ExteriorVenueSpec` 容量支持大型展馆（多区域、多障碍物、12 个拾取物、16 个 `CoserSlot`），并内置零堆分配 `UniformGrid2D` 空间网格索引，保证百米级展馆内 `is_local_walkable()` 与射线检测保持 `O(1)`（`< 0.01 ms/帧`）。
- **相机远裁剪面**：`main.cpp` 透视矩阵 `far` 从 `64.0f` 提升至 `180.0f`（`near = 0.06f`），确保 117 m 对角通视零裁剪、零深度闪烁。

---

## 3. `CoserSlot` 数据驱动阵容与 `CharacterRegistry` 扩展
- **零耦合槽位表 (`CoserSlotSpec`)**：位置、朝向、区域标签、姿态标签、台词与回复键、`CharacterRegistry` ID 完全数据驱动，后续换人/扩编零改动场馆几何。
- **5 位全新原创漫展 Coser (`src/app/characters/comic_con_cosers.hpp`)** 统一注册进 `CharacterRegistry`（`category = "ComicCon"`）：
  1. `coser_maid_crossdresser` — 女仆咖啡店女装大佬·小樱哥（宽肩方下巴胡茬+黑白蕾丝女仆装+粉色双马尾，发特调能量饮）
  2. `coser_magical_uncle` — 魔法少女女装大佬·星光叔（浓眉胡子大叔+粉金魔法少女裙+星形魔杖+背后大蝴蝶结）
  3. `coser_cyber_swordsman` — 赛博机甲浪客·零刃（发光青色护目镜+机甲肩甲+发光道具太刀+不对称羽织）
  4. `coser_sailor_bro` — JK水手服女装大佬·阿凯（1.88 m 壮汉+海蓝水手服百褶裙+拎着巨型周边痛袋，吐槽厕所排队）
  5. `coser_neko_idol` — 星光猫耳偶像·咪咪（复用精雕 SDF 身材与 NPR 动漫渲染管线的元气猫耳偶像，手持麦克风登台互动）
- **同步进驻 3 位既有明星角色**：`anime_straight_drop`（银发兔女郎）、`linglong_azure`（玲珑·青缨）、`suyue_sapphire`（素月·蓝宝石），组成 8 位可交互、可对话、可 `[Space]` 搞笑回复的漫展 Coser 阵容！

---

## 4. 分阶段执行与验证清单

- [x] **Phase 0 — 同步 `dev@8112d82`、修复 `linglong_azure.hpp` MSVC 无符号下溢 Bug、确立 `plan.md`**
- [x] **Phase 1 — 核心数据层：`themes.json`、`ExteriorVenueKind::ComicCon`、空间网格碰撞、`CoserSlotSpec`、漫展饮料/续命道具与 `GameSession` 交互逻辑**
- [x] **Phase 2 — 模块化大型漫展建筑与 5 大区域：`src/app/comic_con/`（结构壳、5 大功能区、微道具、1024×1024 纹理标牌图集、视锥裁剪）**
- [x] **Phase 3 — 5 位原创漫展 Coser (`src/app/characters/comic_con_cosers.hpp`) 注册至 `CharacterRegistry` 并在 `main.cpp` 零拷贝缓存渲染 + Desktop/Web UI & i18n & 字体子集重构**
- [x] **Phase 4 — 单元测试 (`test_core.cpp`)、Playwright 漫展多机位截图扩展 (`web_smoke_test.mjs`)、本地 `-Werror` 全套测试（44/44 通过）与 `dev` 推送 CI 四端验证**
- [ ] **Phase 5 — 多角度渲染帧视觉自审（入口/主过道/商业展区/同人街/主舞台/美食休息区/洗手间连廊/Coser 特写）→ 针对性二轮细节打磨与复验绿灯**
