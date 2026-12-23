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
- [ ] **v0.1.4 Stage 1 — 更新 `plan.md`、主题权重与 `props.json` 配置、三语本地化文案与字体重新抽子集**。
- [ ] **v0.1.4 Stage 2 — 核心层：`InvertedCeilingUrinal` 即时反馈、`UrinalStyle`/`UrinalCondition` SDF 与物理、堵塞涨水与圆珠笔/冰块/贴纸互动**。
- [ ] **v0.1.4 Stage 3 — 音频与几何：发现和弦/金属音色/圆珠笔脆响/冰块嘶声 + 通槽/不锈钢/封条/浑浊水位/圆珠笔/冰块/贴纸/纸团 3D 网格**。
- [ ] **v0.1.4 Stage 4 — 应用层与双端同步：3D 动态渲染、桌面悬停提示升级、Web HUD JSON 字段扩展与版本号升至 `0.1.4`**。
- [ ] **v0.1.4 Stage 5 — 测试闭环：新增 C++ 确定性/500 轮主题统计分布/涨水与圆珠笔互动单测 + 扩展 Playwright E2E 与多主题实机抓帧**。
- [ ] **v0.1.4 Stage 6 — 本地零警告验证、四端 CI/Pages 全绿、实机渲染帧逐帧验收并发布 `v0.1.4`**。

---

## 3. 根因记录与熔断日志

- （执行期间如发现任何工具链/物理/渲染根因问题，将在此如实记录，零功能降级。）

---

## 4. `v0.1.4` Post-Run Review（待全部阶段完成后汇总）
