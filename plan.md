# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.4` Ceiling Feedback, Urinal Styles, Malfunctions & Theme-Weighted Props）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`、`v0.1.2`、`v0.1.3` 与 **`PROPOSAL v0.1.4 — Interactive Ceiling Anomaly, Urinal Variants, Clogged/Out-of-Order States & Theme-Weighted Basin Props`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部架构优化与根因重构，**严禁以熔断为由降级、延迟或省略任何 P0/P1/P2 玩家可见需求**。

---

## 1. `v0.1.4` 目标架构与核心不变量

### 1.1 P0 — `InvertedCeilingUrinal` 即时反馈与互动完善
- **零帧延迟分数同步（[src/core/game_session.hpp](src/core/game_session.hpp)）**：大厅抬头发现 `InvertedCeilingUrinal` 时，立即执行 `snap_.score = static_cast<int64_t>(score_float_)`，确保大厅 HUD 当帧跳增 `+250`。
- **视听与喜剧反馈闭环**：新增 `AudioCueEvents::ceiling_anomaly_discovered` 驱动专属亮晶发现和弦（[src/audio/audio_engine.hpp](src/audio/audio_engine.hpp)）、触发高优先级三语吐槽气泡、轻柔手柄触觉提示，并驱动 `SessionSnapshot::ceiling_urinal_flash` 令天花板倒挂小便池暖金闪光、轻幅喜剧摆动并滴落一缕小水滴粒子。

### 1.2 P1 — 确定性小便池款式（`UrinalStyle`）与故障状态（`UrinalCondition`）
- **独立子随机流保障两级确定性（[src/core/run_generator.hpp](src/core/run_generator.hpp)）**：沿用自研 `Pcg32` 派生独立环境子流生成款式、安装高度偏移、故障状态、池内道具组合与地面散落纸团；既确保同种子/同主题 100% 逐 bit 一致，又允许在大厅镜子切换主题时即时重掷场景环境而不破坏原定异常种子。
- **4 种小便池款式（物理 SDF 与 3D 网格严格同源）+ 真实混装补丁行 + 白瓷尺寸亚型**：
  - **补丁式混装排布（Patchwork Replacement Rows）**：非通槽排位先掷整行主导壁挂款，再对单坑按低概率掷出“维修临时换装”的异款（如 3 个白瓷混 1 个不锈钢或超高/超低位）；`VintageTrough` 则以连贯整排或左侧连续多坑通槽段出现（相邻通槽间以无缝槽桥连通、仅在与壁挂单坑交界处保留隔板）。
  - `StandardPorcelain`（配 3 种尺寸/轮廓亚型，非均匀三分：**72% 经典中号 `Classic`、14% 窄小紧凑 `Compact`、14% 宽深大盆 `Oversized`**，SDF 静音区/水池/盆沿与 3D 网格严格一致，小盆确实更考准头、大盆更宽裕）；
  - `VintageTrough`：宽体怀旧通槽（90 年代学校高概率，横向盆腔/水池/奖励环更宽、混响更深）；
  - `TallOrLowMount`：反人类超高（`+0.15m`）或超低（`-0.15m`）安装位（SDF 与 3D 网格同步垂直偏移，配伸长金属供水管，迫使玩家真实调整俯仰角）；
  - `StainlessSteel`：拉丝不锈钢金属盆（高镜面反光 `glossiness=0.92` + 专属金属敲击/擦壁高频共振音色，赛博夜店与写字楼高概率）。
- **2 种故障状态（安全位永保 `Working` 且每轮至多 1 个停用位）**：
  - `OutOfOrder`：塑料袋罩体 + 黄黑 X 型封条 + 醒目停用牌；尝试走近或点击触发喜剧拒入吐槽、小幅憋意惩罚、屏幕微震与低沉拒入音效，迫使改选可用坑位。
  - `CloggedOverflow`：起始即带偏高浑浊积水；瞄准冲水期间随流量实时抬升 SDF 水位与 3D 积水液面（低水压可减缓上涨），抬高溅射分贝并在高水位拉升社死风险与吐槽。

### 1.3 P1/P2 — 主题加权池内互动道具与地面纸团
- **全数据驱动配置（[assets/data/themes.json](assets/data/themes.json) + [assets/data/props.json](assets/data/props.json)）**：带 `schema_version`，声明各主题的款式权重、故障概率与道具组合概率（90 年代学校大幅倾向圆珠笔、恶搞贴纸、地面纸团与通槽；赛博夜店偏向不锈钢与冰块；写字楼保持白瓷 + 除臭香饼基线）。
- **5 类道具与真实互动**：
  - `ballpoint_pen`：经典蓝白圆珠笔横卧盆底，水流命中附近时真实旋转与滑动、触发塑料脆响与冷幽默吐槽并加风格分；
  - `urinal_sticker`：瓷壁靶标贴纸，命中闪光并弹出吐槽与小额加分；
  - `ice_cubes`：盆底冰块堆，受热流冲刷肉眼可见地逐渐融化缩小、伴随轻柔蒸汽嘶声与融化完毕奖励；
  - `urinal_cake`：除臭香饼与滤网，支持与圆珠笔/冰块同盆组合；
  - `floor_tissues`：确定性散落低多边形揉皱地面纸团，纯氛围叙事不阻挡走位。
- **三语本地化与子集字体零缺字**：补充 `en-US` / `zh-CN` / `zh-TW` 全量文案并重新运行 [tools/subset_fonts.py](tools/subset_fonts.py) 验证 `0 missing`。

---

## 2. 迭代阶段状态

- [x] **v0.1.0 ~ v0.1.3 历史里程碑**：核心底座、旗舰桌面内视口 UI、液体与光标大修、精简 HUD/湿水渍/吐槽/活水/3 主题全部交付并验收。
- [x] **v0.1.4 Stage 1 — 更新 `plan.md`、主题权重与 `props.json` 配置、三语本地化文案与字体重新抽子集（`1,135` 码位，`0 missing`）**。
- [x] **v0.1.4 Stage 2 — 核心层：`InvertedCeilingUrinal` 即时反馈、补丁混装排布与白瓷尺寸亚型 SDF/物理、堵塞涨水与圆珠笔/冰块/贴纸互动**。
- [x] **v0.1.4 Stage 3 — 音频与几何：发现和弦/金属音色/圆珠笔脆响/冰块嘶声 + 通槽/槽桥/端盖/3 尺寸白瓷/不锈钢/斜纹封条/浑浊水位/圆珠笔/冰块/贴纸/纸团 3D 网格**。
- [x] **v0.1.4 Stage 4 — 应用层与双端同步：3D 动态渲染、桌面悬停提示升级、Web HUD JSON 字段扩展与版本号升至 `0.1.4`**。
- [x] **v0.1.4 Stage 5 — 测试闭环：新增 C++ 14 套件 / 16,269 断言单测（含 500 轮主题权重与白瓷尺寸统计验证）+ 扩展 Playwright E2E 与多主题实机抓帧**。
- [x] **v0.1.4 Stage 6 — 本地零警告验证、四端 CI/Pages 全绿、实机渲染帧逐帧验收精修并发布 `v0.1.4`**。

---

## 3. 实机渲染帧验收捕获的细微瑕疵与根治（零功能降级）

1. **`OutOfOrder` 黄黑封条局部埋入塑料袋正面（[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)）**：首轮审视 `07_v014_school_lobby_trough_ooo.png` 发现原先用轴对齐方块拼出的斜线被塑料袋前表面截断；改为前移且真实倾斜的连续黄黑斜纹胶带 `X` 双丝带，视觉一目了然。
2. **双联 `VintageTrough` 堵塞水位呈椭圆孤岛（[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)、[src/app/main.cpp](src/app/main.cpp)）**：首轮审视 `08_v014_pen_clogged_aiming.png` 发现圆形积水盘在通槽里像两片绿荷叶；新增通槽专用矩形浑浊积水液面 `build_clogged_trough_water_mesh()` 与相邻堵塞通槽桥接水面，整条通槽无缝漫涨。
3. **邻位 NPC 站立在停用封条小便池前（[src/core/run_generator.hpp](src/core/run_generator.hpp)）**：首轮审视 `09_v014_office_patchwork_lobby.png` 发现邻位剪影会挡在 `OutOfOrder` 坑位前；在 `populate_round_environment()` 中自动将邻位避开停用坑位，既合理又让封条完全可见。

---

## 4. `v0.1.4` Post-Run Review（供最终体验复核）

1. **`InvertedCeilingUrinal` 即时反馈**：大厅抬头发现天花板倒挂小便池时，确认左上角分数当帧 `+250`、浮现黄金提示与右上吐槽气泡、触发亮晶发现和弦并伴随倒挂池暖金闪光轻摆与滴水粒子。
2. **补丁混装排布与白瓷尺寸亚型**：在写字楼与夜店主题中观察现实感混装行（主白瓷行偶见单个不锈钢或超高/超低位补丁替换，白瓷大概率为标准中号、低概率出现窄口紧凑或宽深大盆且物理判定同步），在 90 年代学校中观察无缝多联怀旧通槽与散落地面纸团。
3. **故障坑位与互动道具**：尝试点击或靠近贴满黄黑斜纹封条的 `OutOfOrder` 坑位体验喜剧拒入与憋意惩罚；在堵塞坑位中调节水压应对实时上涨的浑浊积水；用抛物线冲刷盆底掉落圆珠笔（看其旋转滑动）与冰块（看其滋滋融化缩小）。
