# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划（`v0.1.5` Brimming Yellow Clogged Splashes, Open-Door Passersby, Mopping Auntie & Secret Wedding Ending）

> [!IMPORTANT]
> **动态工作假设与严苛熔断治理声明**
> 本文件是面向 `PROPOSAL.md`、`v0.1.1`～`v0.1.4` 与 **`PROPOSAL v0.1.5 — Brimming Yellow Clogged Splashes, Open-Door Passersby, Mopping Auntie & Secret Wedding Ending`** 的动态工作计划，**不是 100% 机械履约的刚性合同**。
> **熔断红线（Raised Bar）**：仅允许内部架构优化与根因重构，**严禁以熔断为由降级、延迟或省略任何 P0/P1/P2 玩家可见需求**。

---

## 1. `v0.1.5` 目标架构与核心不变量

### 1.1 P0 — 降低停用概率 & 满溢琥珀黄堵塞积水与夸张飞溅
- **停用率减半（[assets/data/themes.json](assets/data/themes.json)、[src/core/config_loader.hpp](src/core/config_loader.hpp)）**：将 `out_of_order_prob` 降至写字楼 `0.06`、90 年代学校 `0.09`、赛博夜店 `0.06`，让黄黑封条坑位成为恰到好处的偶发喜剧点缀。
- **全盆满溢浑浊黄水 + 随机初始水位（[src/core/run_generator.hpp](src/core/run_generator.hpp)、[src/core/urinal_sdf.hpp](src/core/urinal_sdf.hpp)、[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)）**：
  - 每个 `CloggedOverflow` 坑位由确定性 `Pcg32` 掷出 `clogged_init_level ∈ [0.40, 0.78]`（约半满至逼近前唇边缘），在大厅远观即清晰可见；
  - 积水网格铺满小便池/通槽内壁全宽全深，采用醒目的**浑浊琥珀黄 + 表面浅奶油泡沫粒**，随冲水实时上涨；
  - 冲击高水位积水时触发**夸张水花爆发**（[src/app/particle_system.hpp](src/app/particle_system.hpp) `emit_clogged_splash()` 发射更大更高初速的琥珀水滴与泡沫飞沫）、更沉重的声学溅射增益，水位突破 `0.90` 时自动向池前地面溢出卡通黄色水渍（`FluidSimulator::record_external_splat()`）。

### 1.2 P1 — 低概率现实男厕社死动态事件
1. **大门敞开与走廊路过女性（`OpenDoorPassersby`）**：
   - 按主题低概率确定性触发（`open_door_prob`: 写字楼 `0.14`、学校 `0.22`、夜店 `0.18`）；出口门敞开约 100° 并露出明亮的走廊外景，低多边形女性路人剪影周期性走过门外，伴随走廊脚步声与模糊交谈音效；
   - 位于门口直视视线的居中坑位标记 `exposed_to_open_door`：路人经过门框期间若未主动降压（`pressure_throttle <= 0.72`）或屏息（`hold_breath`），社死值急剧攀升；选择靠墙遮挡盲区坑位或及时收压屏息可完美规避。
2. **淡定拖地的保洁阿姨（`MoppingAuntie`）**：
   - 极低概率确定性触发（`mopping_auntie_prob`: 写字楼 `0.10`、学校 `0.14`、夜店 `0.08`）；低多边形保洁阿姨拎着拖把与黄色水桶淡定巡逻在小便池后方，地面切为刚拖完的湿滑高光（激活轻度侧滑重心微操），周期弹出三语冷幽默叮嘱，若此时往地上溅水将触发**双倍社死惩罚与升级版吐槽**。

### 1.3 P2 — 拥挤坑位 `"Are you Gay?"` 提示 & 隐藏《男厕奇缘》教堂婚礼结局
1. **拥挤坑位低概率对话提示**：在存在邻位 NPC 的坑位进入 `Aiming` 后，按低概率（确定性 `Pcg32`）于无 QTE/喷嚏冲突时段弹出 **`"Are you Gay?"  [Space] Yes`**（不按自动和平消失且零惩罚）。
2. **手拉手出男厕 → 低多边形婚礼教堂（`GameBeat::WeddingEnding = 14`）**：
   - 按 `Space` 响应后，按配置概率触发**隐藏结局 `WeddingEnding`**（其余概率触发冷幽默耸肩吐槽并继续本局），解锁稳定语义成就 ID `"secret_wedding_restroom_romance"`；
   - 两阶段演出：① `0.0–2.8s` 与邻位大哥手拉手冷静走出男厕大门；② `>= 2.8s` 切换至暖阳洒入的低多边形**婚礼教堂**（红毯、木长椅、花环拱门、管风琴、彩纸花瓣粒子飘落）；
   - `WeddingEnding` 纳入无条件释放指针锁/光标清单（Desktop + Web 双向同步），底部卡片不遮挡教堂主景，支持一键继续下一轮。
3. **程序化音频 50/50《葬礼进行曲》弹错谱恶搞（[src/audio/audio_engine.hpp](src/audio/audio_engine.hpp)）**：
   - 进教堂时由确定性 PRNG 掷 50/50 硬币：50% 直接奏响欢快合成版门德尔松《婚礼进行曲》；50% 先奏响约 `2.7s` 庄严肃穆的肖邦《葬礼进行曲》→ 骤停伴随弹错杂音与三语字幕（*"Oops, wrong sheet music!"* / *"哎呀，弹错了！"* / *"哎呀，彈錯譜了！"*）→ 丝滑切入欢快《婚礼进行曲》！

---

## 2. 迭代阶段状态

- [x] **v0.1.0 ~ v0.1.4 历史里程碑**：基础底座、旗舰桌面内视口 UI、液体与光标大修、精简 HUD/湿水渍/吐槽/活水/3 主题、倒挂池即时反馈/混装补丁行/白瓷尺寸/故障坑位/互动道具全部交付并验收。
- [x] **v0.1.5 Stage 1 — 更新 `plan.md`、主题概率（停用率减半 + 敞开门/保洁阿姨权重）、版本号、三语本地化与子集字体（`1,192` 码位，`0 missing`）**。
- [x] **v0.1.5 Stage 2 — 核心层：满溢随机初始水位（`0.40..0.78`）与溢出水渍、`OpenDoorPassersby`、`MoppingAuntie`、`"Are you Gay?"` 提示与 `WeddingEnding` 状态机（含 50/50 葬礼/婚礼乐章调度）**。
- [x] **v0.1.5 Stage 3 — 音频、粒子与几何：走廊脚步声、管风琴葬礼/婚礼进行曲合成器、高水位夸张水花/婚礼彩纸粒子、全盆满溢黄水/敞开门与走廊/女路人/保洁阿姨与拖把水桶/手拉手情侣/婚礼教堂 3D 网格**。
- [x] **v0.1.5 Stage 4 — 应用层与双端同步：3D 场景与教堂切换渲染、无条件光标释放（Desktop + Web `beat === 14`）、底部婚礼卡片及新事件横幅对等**。
- [x] **v0.1.5 Stage 5 — 测试闭环：扩展 C++ 17 套件 / 16,940 断言单测 + Playwright E2E（验证 `WeddingEnding` 指针锁释放并抓取全量 `v0.1.5` 实机渲染帧）**。
- [x] **v0.1.5 Stage 6 — 本地零警告编译测试、四端 CI/Pages 全绿、实机渲染帧逐帧验收精修并发布 `v0.1.5`**。

---

## 3. 实机渲染帧验收捕获的细微瑕疵与根治（零功能降级）

1. **多联 `VintageTrough` 槽桥前沿高度与主槽存在微小落差（[src/app/mesh_builder.hpp](src/app/mesh_builder.hpp)）**：首轮审视 `08_v014_pen_clogged_aiming.png` 发现增高主槽前唇后槽桥前唇未同步增高；将 `build_trough_bridge_mesh()` 前唇同步至 `y = 0.452, half_h = 0.072`，整排通槽边缘完全齐平。
2. **保洁阿姨初始位置偏左且在婚礼牵手离场过场中遮挡镜头（[src/core/game_session.hpp](src/core/game_session.hpp)、[src/app/main.cpp](src/app/main.cpp)）**：将阿姨起始位置调至 `auntie_x = -0.85f` 使大厅一进门即清晰看到阿姨、拖把与黄色水桶，并在 `WeddingEnding` 离场镜头隐藏阿姨保持画面干净。
3. **婚礼教堂右上角残留正戏分贝读数（[src/core/game_session.hpp](src/core/game_session.hpp)）**：在 `trigger_wedding_ending()` 重置 `snap_.acoustics = AcousticSample{}`，使教堂画面右上角回归宁静 `28 dB`。
4. **声控灯全黑时不与 `"Are you Gay?"` 争抢 `Space`（[src/core/game_session.hpp](src/core/game_session.hpp)）**：增加 `!snap_.sound_light_dark` 互斥条件，确保玩家轻咳续灯绝不会误触发婚礼选项。

---

## 4. `v0.1.5` Post-Run Review（供最终体验复核）

1. **停用率平衡 & 满溢琥珀黄堵塞水花**：确认黄黑封条坑位已降为低频点缀；堵塞坑位在大厅即呈 40%～78% 随机高水位满盆琥珀黄水与泡沫，冲刷时迸发夸张琥珀水滴飞沫并在逼近溢出（`>= 0.90`）时向地面自动溢出水渍。
2. **现实社死动态事件**：体验偶发的敞开男厕大门与走廊女性路人（靠墙角落坑位遮挡或路过期间收压/屏息躲避社死飙升）以及淡定巡逻的拖地保洁阿姨（刚拖地面微滑 + 溅地双倍社死与冷幽默叮嘱）。
3. **隐藏《男厕奇缘》婚礼结局**：在邻位有人时偶遇 `"Are you Gay?"  [Space] Yes`，按 `Space` 有概率触发牵手出男厕 → 阳光低多边形婚礼教堂（彩纸飘落 + 50/50 管风琴先误弹肖邦《葬礼进行曲》再 *"哎呀，弹错了！"* 切回门德尔松《婚礼进行曲》），并确认光标自动释放可顺畅点击下一轮。
