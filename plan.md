# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.15.1` dev 预览：三大主题程序化大型版 + 全景天际线 Interior Mapping）

> [!IMPORTANT]
> **治理优先级与分支发布红线**
> - 决策优先级：**Proposal（玩家体验与工艺意图）→ 真实代码库与工程事实 → `plan.md`（动态工作假设）**。
> - **零降级红线**：完整保留既有 3 大主题的紧凑经典版（`Classic`）原貌，为 **90 年代校园 / 赛博夜店 / 机关办公楼** 各打造 **2 套建筑语汇完全独立的程序化大型原型（`MegaA` / `MegaB`）**，以严格确定性的 **1 : 2（1/3 Classic : 1/3 MegaA : 1/3 MegaB）** 概率生成，并配套 **零多边形开销的 Interior Mapping 全景城市天际线**。
> - **拒绝伪复用**：不强行造一个“通用多层楼生成器”硬套三主题；只下沉极薄的底层原语（多层高程/楼梯导航、6 平面视锥裁剪、分块静态网格、Interior Mapping 视差着色器），让三个主题各自拥有独立 `.cpp` 模块与原汁原味的建筑拓扑。
> - **STRICT `dev` ONLY**：版本号升至 `0.1.15.1`，仅提交并推送到 `dev` 分支；**严禁合入 `main`、严禁推送 `main`、严禁创建或推送 Release Tag**。

---

## 1. 核心架构与数据契约设计

### 1.1 确定性 1:2（1/3 Classic : 1/3 MegaA : 1/3 MegaB）版本抽取
- 在 `src/core/exterior_venue.hpp` 中新增：
  - `enum class ExteriorEdition : uint8_t { Classic = 0, MegaA = 1, MegaB = 2 };`
  - `enum class MegaFacilityKind : uint8_t`（覆盖校园教室/实验室/微机室/图书馆/音美室/教师办公室/医务室/小卖部；夜店鸡尾酒吧/复古街机角/香槟VIP包厢/DJ设备间/沙发休闲湾/霓虹拍照亭；写字楼开放工位/玻璃会议室/总监全景角办/闪烁机房/档案室/茶水间/文印室）。
  - `struct MegaRoomRecord`（记录每个程序化房间的 `floor_index`, `wing_index`, `facility`, `bounds_xz`, `floor_y`, `door_x`, `door_z`），供 3D 渲染器、3D 标牌系统与 `gp_tests` 确定性断言共享。
- 在 `src/core/run_generator.hpp` 中为 `School90s` / `Nightclub` / `Office` 引入独立种子流 `edition_rng`（基于 `seed ^ round_index ^ rule_version ^ theme_id`）：
  - `next_bounded(3u)`：`0 -> Classic`（1/3）、`1 -> MegaA`（1/3）、`2 -> MegaB`（1/3），保证 `?v=1&seed=...` 跨平台 100% 比特级复现。
  - 支持可选调试覆盖 `forced_venue_edition`（`-1` 为自动抽取，`0/1/2` 强制指定，用于 Playwright E2E 与单元测试验证）。
  - `ComicCon` 保持既有 84m×82m 漫展主馆不变。

### 1.2 薄底层：多楼层高程行走与平滑楼梯导航（`src/core/exterior_venue.hpp`）
- **扩展 POD 几何原语（零热路径堆分配，总 `sizeof(ExteriorVenueSpec) ≈ 22 KiB`，Windows MSVC 栈安全）**：
  - `ElevatedFloorZone { float min_x, max_x, min_z, max_z, floor_y, ceiling_y; }`（上限 44 块，Classic 仅用 1–3 块 `floor_y = 0`）。
  - `StairRamp { float min_x, max_x, min_z, max_z, y_start, y_end; bool along_z; }`（上限 16 段）：玩家进入楼梯区域时沿 `along_z` 或 `X` 线性插值脚底高度 `floor_y`，并在上下楼口留 `0.65 m` 衔接容差，保证丝滑上下楼、零卡步、零瞬移。
  - `SolidObstacle2D` 增补 `float y_min{0.0f}` 字段（默认 `0.0f` 兼容既有全部代码）：碰撞检测仅拦截与玩家当前垂直区间 `[floor_y + 0.08f, floor_y + 1.75f]` 重叠的障碍物，彻底隔离 1F / 2F / 3F / 屋顶各层碰撞体。
  - `ExteriorVenueSpec::resolve_combined_walk_3d(fp, door_open, prev_world, desired_world, cur_floor_y, out_floor_y)`：
    - 男厕室内（`dl.z <= 0.02f`）恒定 `floor_y = 0.0f`；
    - 室外支持多楼层区域 + 门洞衔接 + 楼梯爬升 + 世界/局部轴平滑贴墙滑动；
    - `GameSession` 维护 `snap_.player_floor_y`（`player_pos.y = player_floor_y + player_eye_height`），蹲下（`Shift`）与所有楼层、屋顶观景台无缝叠加；按 `R` 狂奔回男厕时自动平滑归零高程并导回门洞。
  - 扩充 `ObstacleGrid2D`（`20×20` 网格，覆盖高达 `[-70, 70] × [0, 120]` 大尺幅场景，支持最多 240 个障碍物，`uint8_t` 索引零溢出）。

### 1.3 零多边形深度：全景城市天际线 Interior Mapping 着色器管线
- **RHI 扩充（严格遵守 OpenGL 3.3 Core / macOS 4.1 / WebGL 2 / GLES 3.0 公共子集）**：
  - 在 `src/rhi/shaders.hpp` 新增 `kInteriorMapVertBody` + `kInteriorMapFragBody`：
    - 输入复用标准 `Vertex3D`（`aPos`, `aNormal`, `aColor` = 外立面窗框色与 `a = seed/mood`, `aUv` = 窗户网格连续坐标 `(u_cell, v_cell)`）。
    - 片元着色器执行真正的 **Ray-Box 视差求交（Interior Mapping）**：
      1. 窗户边缘绘制金属幕墙竖梃与层间 spandrel，带天空菲涅尔反射；
      2. 窗玻璃内根据 `V = normalize(vWorldPos - uCamPos)` 投射至窗面局部房间坐标系 `(T, B, -N)`，解析求解光线与内盒 5 面（背墙、左/右墙、天花、地板）的最近交点；
      3. 按每扇窗的确定性哈希 `hash21(floor(vUv) + building_seed)` 随机分配 **亮灯/微光/暗室**、**暖金/冷白/赛博青品红光色**、**随机百叶窗遮挡高度** 与 **4 象限程序化室内贴图（开放工位/白板会议室/暖光书架休憩室/赛博机房霓虹店）**；
      4. 叠加天花灯管、内角深度 AO 与外层玻璃菲涅尔天空反射。
  - 在 `src/rhi/rhi.hpp` / `rhi_gl.hpp` 新增 `draw_interior_mapping_mesh(MeshHandle, TextureHandle atlas, const SceneUniforms&, Vec3 sky_tint, float night_mix)`。
  - 在 `src/app/mega_venues/interior_mapping.hpp/.cpp` 内存程序化合成 `512×512` 4 象限室内贴图集（零外部 PNG），并提供通用低模天际线摩天楼群生成器（供写字楼 360° 壮丽全景天际线、赛博夜店后巷霓虹楼宇、校园远景教学/宿舍楼复用）。
  - 相机远裁剪面从 `185.0f` 提升至 `360.0f`（`near = 0.07f`），保证百米外摩天楼群完整无裁切。

---

## 2. 三大主题程序化大型版空间蓝图（各自独立模块）

模块化目录 `src/app/mega_venues/`（增量编译快速，彻底避免继续膨胀 `exterior_mesh_builder.hpp` 与 `main.cpp`）：
- `mega_venue_types.hpp`：共享分块结构 `MegaVenueMeshes`（含 opaque 分区块、translucent 玻璃/光束块、3D 纹理标牌块、Interior Mapping 天际线块）、AABB 与视锥裁剪、通用楼梯/围栏/灯具/家具微观原语。
- `interior_mapping.hpp/.cpp`：`512×512` 室内视差图集 + 城市天际线建筑壳生成器。
- `mega_venue_graphics.hpp/.cpp`：基于 `gp_ui_subset.ttf` 的程序化 3D 标牌图集（校园标语/楼层牌/科室牌、夜店霓虹灯箱/舞池屏幕/包厢门牌、写字楼大堂Logo墙/楼层导览/屋顶观景牌）。

### 2.1 Mega 90 年代校园 (`src/app/mega_venues/mega_school.hpp/.cpp`) — 露天开阔完整校园
- **环境气质**：真正开阔的露天天空（延续并强化 50% 午后暖阳 / 25% 雨天课间 / 25% 黄昏晚自习三种天色与光影）、围墙绿树、塑胶跑道操场、双篮架篮球场、升旗台与红旗、自行车棚、露天小卖部亭、多层半开放外廊教学楼。
- **Archetype A (`MegaA` — U 型合围教学楼校园，`72 m × 68 m`)**：
  - 1F (`y = 0.0`)：男厕出来直接步入主教学楼南连廊（保留经典走廊气息与储物柜），东西两翼合围中央广场，前方便是开阔中庭、升旗台、全尺寸篮球场、红白跑道操场与露天校园小卖部！
  - 东西双楼梯间平滑爬升至 **2F (`y = 3.80 m`)** 与 **3F (`y = 7.60 m`)** 露天环廊，凭栏可俯瞰整座操场、球场与教学楼群；远景宿舍楼与实验楼立面使用 Interior Mapping 视差窗。
- **Archetype B (`MegaB` — 双翼空中连廊校园，`74 m × 68 m`)**：
  - 男厕出口直通宽阔中央过厅广场，左右分立 **东教学楼** 与 **西实验综合楼**（各 2–3 层），在 **2F (`y = 3.80 m`)** 横跨一座可自由行走的 **全景玻璃空中连廊（Skybridge）**，俯瞰下方林荫步道、操场看台、篮球场与小卖部。
- **种子驱动随机化**：每层每翼随机生成 **3、4 或 5 间可进入功能室**，从 8 类校园设施池（经典教室、理化实验室、复古 CRT 微机室、校园图书馆、音乐美术教室、教师办公室、校医务室、小卖部/食堂）确定性抽取并布置专属家具、拾取物（8–10 个野味饮品+憋意道具）与校园 NPC（小卖部摊主、巡逻教导主任、教室补觉同学）。

### 2.2 Mega 赛博夜店综合体 (`src/app/mega_venues/mega_nightclub.hpp/.cpp`) — 低层高、大横展霓虹综合体
- **环境气质**：严格保持 **1–2 层低层高 + 超大水平展开** 的暗调霓虹室内巨型综合体（绝不做成多层写字楼堆叠），配重低音灯架、斜射半透明激光光束锥、霓虹灯带与 3 套随机霓虹主题色（赛博青品红 / 紫罗兰金 / 酸橙猩红）。
- **Archetype A (`MegaA` — 下沉舞池中庭巨型夜店，`58 m × 54 m`, `1F + 2F 环绕夹层`)**：
  - 男厕出口接入天鹅绒围栏衣帽间/迎宾玄关 → 豁然开朗的 **9.5 m 挑高巨型中央舞池主厅**（巨型 DJ 台、发光均衡器幕墙、重低音音箱阵列、钢桁架灯光与半透明激光束）。
  - 东西双霓虹楼梯通向 **2F 环绕 VIP 夹层观景廊 (`y = 3.80 m`)**（高空酒水吧台、香槟皮沙发卡座、玻璃护栏俯瞰主舞池）。
  - 1F 周边连通主吧台区与随机 **3–5 间侧翼酒廊/KTV VIP 包厢/复古街机角/DJ 设备间/霓虹拍照亭**；完整保留并高亮展示 15/15/34/34/2 兔女郎服务员 NPC！
- **Archetype B (`MegaB` — 霓虹后巷与多翼夜店综合体，`62 m × 56 m`, `1F + 局部 VIP 观景台`)**：
  - 男厕出口步入霓虹前厅，一条可自由穿行的 **湿漉漉赛博霓虹后巷中庭**（两侧高耸楼宇立面采用 **Interior Mapping** 视差亮窗 + 霓虹招牌 + 空调外机 + 路灯）将 **主电音舞池大厅**、**复古街机与鸡尾酒长吧翼**、**VIP 卡拉 OK 包厢长廊** 及 **高架 VIP 俯瞰台 (`y = 3.40 m`)** 串联为横向漫游迷宫。
- **种子驱动随机化**：随机 3–5 间 VIP 包厢/功能区、随机设施组合、随机霓虹配色、8–10 个调酒/能量饮/续命道具、兔女郎 NPC 与氛围蹦迪/驻场角色。

### 2.3 Mega 机关写字楼 (`src/app/mega_venues/mega_office.hpp/.cpp`) — 高耸多层垂直大楼 + 全景屋顶天际线
- **环境气质**：气派又带一丝“一本正经荒诞感”的真正垂直多层办公大楼，大面积落地玻璃幕墙将楼外 **360° 壮丽城市天际线（Interior Mapping 视差亮灯摩天楼群）** 尽收眼底！
- **Archetype A (`MegaA` — 核心筒全景写字楼大厦，`46 m × 44 m`, `1F 大堂 + 2F + 3F + 屋顶观景台 y = 11.40 m`)**：
  - **1F (`y = 0.0`)**：宏伟石材大堂（刷卡安检闸机、前台总服务台、企业标语背景墙、4 部电梯厅、大堂咖啡亭），并可走出正门踏上 **露天城市入口广场** 抬头仰望四周百米摩天楼群！
  - **中央核心筒步行楼梯间**：从 1F (`0.0 m`) → 2F (`3.80 m`) → 3F (`7.60 m`) → **屋顶全景露台与观景平台 (`11.40 m`)** 全程顺畅爬升。
  - **2F / 3F 环绕全景幕墙走廊**：四周落地玻璃幕墙尽揽窗外 Interior Mapping 城市夜景/晨景，每层随机划分 **3–5 间功能区/部门**（开放式工位区、玻璃大会议室、落地窗角部总监办公室、红蓝闪烁服务器机房、堆满公文的档案室、茶水咖啡间、文印复印室）。
  - **屋顶全景观景平台 (`y = 11.40 m`)**：玻璃安全护栏、停机坪标线、楼顶暖通机组、休闲长椅、观景望远镜与限定饮品，360° 无遮挡饱览千窗亮灯的 3D 视差城市天际线！
- **Archetype B (`MegaB` — 政务中庭双翼机关大楼，`50 m × 46 m`, `1F 政务中庭 + 2F/3F 双翼 + 空中连廊屋顶观景台 y = 11.40 m`)**：
  - 挑高 `11.4 m` 宏大政务中庭大厅（红毯仪式主楼梯、花岗岩立柱、行政服务台、大厅标语横幅、观光电梯井），向东西延展三层部门双翼（每翼随机 3–5 间科室）与顶部 **全景天台观景廊 (`y = 11.40 m`)**，同样被 360° Interior Mapping 都市摩天楼群环抱。

---

## 3. 分阶段实施与验证清单

- [x] **Phase 0 — 同步 `dev@327ae3c`、代码审计、撰写本 `plan.md`**
- [x] **Phase 1 — 核心层扩展（`src/core/exterior_venue.hpp`, `src/core/mega_venue_layout.hpp`, `src/core/run_generator.hpp`, `src/core/game_session.hpp`）**
  - 新增 `ExteriorEdition` (`Classic`/`MegaA`/`MegaB`)、`ElevatedFloorZone`、`StairRamp`、`MegaRoomRecord`、`y_min` 分层碰撞与 `resolve_combined_walk_3d`；
  - 完整实现 3 大主题 1/3 : 1/3 : 1/3 确定性抽取、6 套 Mega 原型布局规格与房间/设施/楼梯/拾取物/NPC 生成；
  - `GameSession` 接入 `player_floor_y` 平滑上下楼、Mega 区域步速、跨楼层 Rush 归位与 HUD 信息同步。
- [x] **Phase 2 — RHI Interior Mapping 全景天际线着色器与共享基础模块**
  - `src/rhi/shaders.hpp` + `rhi.hpp` + `rhi_gl.hpp` 接入 `InteriorMap` 着色器管线；
  - 新增 `src/app/mega_venues/mega_venue_types.hpp`、`interior_mapping.hpp/.cpp`（512×512 室内图集 + 城市天际线构建）、`mega_venue_graphics.hpp/.cpp`（3D 标牌图集）。
- [x] **Phase 3 — 三大主题独立 Mega 3D 场景建造（各自 `.cpp`）**
  - `src/app/mega_venues/mega_school.hpp/.cpp`（U 型合围校园 + 双翼连廊校园，露天操场/篮球场/升旗台/多层廊道/8 类功能室）；
  - `src/app/mega_venues/mega_nightclub.hpp/.cpp`（下沉中庭巨型夜店 + 霓虹后巷综合体，1–2 层横展/VIP 夹层/舞池灯光/包厢街机）；
  - `src/app/mega_venues/mega_office.hpp/.cpp`（核心筒全景大厦 + 政务中庭双翼大楼，1F–3F + 11.4m 屋顶观景台 + 360° Interior Mapping 天际线）。
- [x] **Phase 4 — 应用渲染管线、UI/HUD、i18n 与字体子集重构**
  - `CMakeLists.txt` 版本升至 `0.1.15.1` 并纳入新 `.cpp` 源文件；
  - `src/app/main.cpp` 集成 Mega 分块视锥裁剪渲染、Interior Mapping 绘制、远裁剪面 `380.0f`、主题光影调优、Web 调试导出 `gp_web_force_venue_edition` / `gp_web_debug_move_door_frame_3d` 与 `gp_web_get_hud_json` 扩展字段；
  - `web/index.html` 展示当前版本原型与楼层提示 (`1F/2F/3F/RF`)；
  - 同步补齐 `assets/i18n/{en-US,zh-CN,zh-TW}.json` 并通过 `tools/subset_fonts.py` 重建与校验 `assets/fonts/gp_ui_subset.ttf`（1917 字形，0 缺失）。
- [x] **Phase 5 — 确定性/分布/连通性单元测试 + E2E 多机位视觉自审与精修循环**
  - 本地 45/45 单元测试（13,706,095 断言，0 失败，0 警告）通过 300 种子 1:2 (`1/3:1/3:1/3`) 分布检验、比特级确定性检验、6 套 Mega 原型全楼梯连续爬升与 11.4m 屋顶 Rush 检验；
  - 首轮 9 机位 WebGL2 渲染帧视觉自审并完成精修：
    - 为 Interior Mapping 片元着色器增加远距/掠射角抗闪烁滤波与高楼发光楼冠灯带，消除远景与陡角百叶窗摩尔纹；
    - 畅通 Mega School A 2F/3F 中央观景柱廊视口，无遮挡俯瞰升旗台、篮球场与跑道；
    - 丰富 Mega Nightclub A/B 两侧霓虹灯柱、2F 夹层鸡尾酒高脚桌与霓虹后巷竖向灯牌及湿路面反光条；
    - 修正 Mega Office A 大堂总部 Logo 墙与楼梯交叠，补齐大堂灯带吊顶、大理石立柱、闸机玻璃门与 3F 办公显示器防 Z-fighting 偏移；校正 11.4m 屋顶观景台 E2E 机位并补拍 Mega Office B 中庭与屋顶全景帧。
