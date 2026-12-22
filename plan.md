# `plan.md` — 《黄金抛物线》（Golden Parabola）动态工程计划

> [!IMPORTANT]
> **动态工作假设声明（非 100% 刚性合同）**
> 本文件仅作为推进 `PROPOSAL.md` 的**动态工作假设**，**绝不是必须机械履约的刚性合同**，也不拥有高于真实代码、工具链事实与架构优雅度的优先级。
> 只要触发以下任一熔断红线，立即停手重构计划并记录推翻理由，绝不为了凑旧勾选框写脏胶水：
> 1. **前提冲突**（计划假设与 C++23/Emscripten/SDL3/OpenGL 行为不符）；
> 2. **被迫写脏胶水**（为凑旧条目不得不引入临时 Hack）；
> 3. **发现更简洁优雅的方案**；
> 4. **触发 $\pi$ / $\pi(t)$ 时间盒**（陷入局部死锁或无休止微调）。

---

## 1. 架构蓝图（长远演进“零返工”底座）

遵循五层原则（复杂度下沉、意图与保证优先、升维治本、零成本美感、极简克制与透明），明确**严守区**（`src/core/`、`src/rhi/`、存档与配置契约）与**灵活区**（喜剧演出细节、HUD 视觉动效）：

- **无头两级确定性核（`src/core/`，15 份头文件，全部附四项头注释契约）**：零 SDL / GL / Audio 依赖、`-fno-exceptions` + `JSON_NOEXCEPTION`、零 `<iostream>`/`<regex>`、100% 自研 `PCG32` + `SplitMix64` + 固定整数映射（禁用 `std::uniform_*`），固定 `1/120s` 物理步长与零堆分配热路径。
- **全数据驱动 + `schema_version: 1`（`assets/data/` & `assets/i18n/`）**：尿兜参数化 SDF、5 种饮料 Build、15 个融合词条（含 `conflicts_with` 与预算 $B(k)$）、双端 `feel_profiles`、男厕主题与广告节奏配置、简中/繁中/英文 3 语种本地化表。
- **极薄跨端 RHI（`src/rhi/`）**：严格使用 OpenGL 3.3 / 4.1 Core、WebGL 2 与 GLES 3.0 公共着色器子集；桌面仅按需经 `SDL_GL_GetProcAddress` 动态加载约 26 个核心 GL 函数，零 GLAD 代码生成膨胀。
- **四总线程序化声学（`src/audio/audio_engine.hpp`）**：基于 `miniaudio` 的零分配实时合成（BGM 日光灯/电梯轻乐、流体擦壁嘶声/水潭冒泡、烘手机/冲水/电钻/广场舞低保真旋律掩护总线、演出 UI 喜剧音效）。
- **CPU 端作品卡渲染（`src/core/exhibition_card.hpp`）**：480×640 RGBA 软件光栅器，彻底避开 GPU FBO / `glReadPixels`；桌面通过 `stb_image_write.h` 导 PNG，网页直推 HTML5 `<canvas>` 导出并附 `?v=1&seed=...&drink=...` 分享链。

---

## 2. 依赖精确锁定表（零浮动 `main`）

| 依赖 | 锁定版本 / Commit SHA | 许可证（商用安全） | 用途 |
| --- | --- | --- | --- |
| `libsdl-org/SDL` | `release-3.4.22` | zlib | 跨端窗口、GL 上下文、输入与手柄 |
| `mackron/miniaudio` | `0.11.26` | MIT-0 / Public Domain | 四总线程序化实时声学合成 |
| `nlohmann/json` | `v3.12.0` | MIT | 数据驱动 JSON 解析（`JSON_NOEXCEPTION`） |
| `nothings/stb` | `21866938dc8288aec83f31bb02e655a0d3847cd7` | MIT / Public Domain | `stb_image_write.h` 桌面 PNG 作品卡导出 |
| `doctest/doctest` | `v2.5.3` | MIT | 无头确定性核心单元测试 |
| `ocornut/imgui` | `v1.93.1` | MIT | **仅开发构建**实时物理调参（Release/Web 彻底剥离） |

---

## 3. 六阶段 $\pi(t)$ 迭代与阶段自审状态

- [x] **Stage 0：仓库初始化与合规基座**
  - 初始化 `main` 分支，建立公开仓库 `DwwLSM/golden-parabola`（零明文凭证远端）。
  - 独立起草 `LICENSE`（`DwwLSM-NC`，已脚本自查零 MIT 商用残句、含创作者豁免与单禁 Claude 条款）、`web/robots.txt`、`THIRD_PARTY_NOTICES.md`、`README.md`。
- [x] **Stage 1：配置数据、CMake 工程与四端缓存 CI / Pages / Release 流水线**
  - 完成全部 6 份 `assets/data/*.json` 与 3 语种 `assets/i18n/*.json`。
  - 完成 `CMakeLists.txt`、`third_party/CMakeLists.txt`、`.github/workflows/ci.yml`、`pages.yml`、`release.yml` 与 `tools/subset_fonts.py`（实测扫描提取 759 个唯一字符）。
- [x] **Stage 2：纯无头确定性核心（`src/core/`）**
  - 15 份核心 `.hpp` 全部落位并通过四项头注释契约与禁膨胀头审查。
- [x] **Stage 3：无头测试、手感数值校验与 50 轮自动压力闭环**
  - 本地 `g++ 14.2.0 -std=c++23 -O2 -fno-exceptions -Wall -Wextra -Werror` 编译通过，`8 / 8` 测试用例、`9,359 / 9,359` 断言全绿。
  - 验证两级确定性、双叉总流量守恒、平滑尾衰 `S_tail`、SDF 防穿透、借声掩护分贝差、全部 15 词条与 5 饮料行为、镜子观察 vs 设置态张力暂停、Pointer Lock 自动暂停、0.7s 防误触锁与断网降级、存档迁移、CPU 480×640 作品卡与 50 轮完整四拍压力循环。
- [x] **Stage 4：极薄 RHI、程序化声学、3D 卡通男厕场景与双端外壳**
  - 完成 `src/rhi/`、`src/audio/`、`src/app/`（PTF 黄金丝带、低多边形男厕与 15 词条道具、双端独立 `A/D` 与 `Q/E` 操控、手柄、F9/`--portrait` 竖屏安全框、Dev-only ImGui）与 `web/index.html`（推门解 Audio、iOS `touchend` 音频恢复、`gesturestart` 拦截、Canvas 导卡）。
- [x] **Stage 5：全仓优雅终审、推送 GitHub、开启 Pages 与四端 CI 绿灯闭环**
  - *(推送后同步校验 GitHub Actions 四端编译与 Pages 部署状态)*

---

## 4. Plan 熔断与升维演进记录

1. **熔断 1 — 尿兜内壁几何与站位升维修正（Stage 3 数值自审发现）**：
   - **现象**：首次跑 50 轮无头压力测试时，尾段平滑衰减 `S_tail(tau)` 在 `tau ∈ [0.06, 0.09]` 处频繁落短到 `FloorOut`，且内腔侧壁因偏球形导致切线入射角高达 `50°`、并被误判为 `RimLip`。
   - **升维治本（拒绝打补丁）**：将内腔 Z 半径加深至 `0.225m` 形成真实弧形静音侧壁，把 `WaterPit` 判定严格限定在水平水面（`hit_normal.y > 0.72`），把 `RimLip` 收缩至真实前唇缘，并将默认发射口移至贴近前唇的真实站位 `nozzle_z = -0.12m`、提速起步斜率 `k1_ramp = 48.0`。改动后 50 轮压力循环 100% 稳定通关，侧壁静音与水潭轰鸣分贝差立竿见影。
2. **熔断 2 — 极简 GL3.3 符号加载替代重型 GLAD**：
   - **理由**：本项目仅需 26 个 OpenGL 3.3 Core 函数；在 `src/rhi/rhi_gl.hpp` 中经 `SDL_GL_GetProcAddress` 轻量加载（macOS/Emscripten 走原生 `<OpenGL/gl3.h>` / `<GLES3/gl3.h>`），零外部生成器依赖，四端零摩擦。
3. **熔断 3 — Web 端混合 UI 与 CPU 作品卡瘦身**：
   - **理由**：网页端 CJK 文本通过轻量 DOM HUD 覆层直接消费 C++ 导出的 `gp_web_get_hud_json()`，免去在首包内嵌数 MB 中文字体；发版流程仍保留 `tools/subset_fonts.py` 随时支持后续接入 SIL OFL 字体做 3D 场景内告示牌字体子集化。
4. **熔断 4 — 四端 CI 实测闭环修正**：
   - 解决了 `doctest` / `miniaudio` 与上游 CMake 同名目标冲突（改为 `gp_doctest` / `gp_miniaudio` / `gp_stb` 纯头文件接口）、Windows PowerShell 行续接语法、Linux SDL3 `libxtst-dev` 依赖、以及 GitHub Actions `macos-14` 退役切换至 `macos-latest`（ARM64）。
5. **熔断 5 — WebAssembly 启动栈溢出根治与无头浏览器冒烟门禁**：
   - **根因**：`main()` 在栈上直接分配了含预分配固定缓冲的 `AppState`（~194 KiB），击穿了 Emscripten 默认 64 KiB 栈并在 `-sASSERTIONS=0` 下静默破坏静态内存；同时前端未按就绪态门禁门把手按钮并在 `pollHudOverlay()` 中静默吞掉异常。
   - **升维治本**：将 `AppState` 改为全局堆所有权（`std::unique_ptr<AppState> g_app_owner`）并采用 `simulate_infinite_loop = false`；在 `CMakeLists.txt` 显式配置 `-sSTACK_SIZE=1048576` + `-sSTACK_OVERFLOW_CHECK=2` + 导出 `_malloc`/`_free`/`_gp_web_is_ready`；在 `web/index.html` 加入内联 SVG favicon、就绪门禁与显式错误透出；并在 `ci.yml` 与 `pages.yml` 部署前加入真实无头 Chromium + WebGL2 冒烟测试（`tools/web_smoke_test.mjs`）。

---

## 5. Post-Run Review（供人类最终统一复核的主观取舍与真机体验清单）

1. **物理手感默认值（可在 `src/core/fluid_sim.hpp` / 开发态 ImGui 面板微调）**：
   - 当前 `P_max = 3.85 m/s`、`k1_ramp = 48.0`、`nozzle_z = -0.12m`（桌面 `W/S` 可后撤至 `+0.20m` 狙击倍率）、`fan_wind_amp = 3.20 m/s²`、静音切线阈角桌面 `18°` / 触屏 `22°`。建议真机键鼠与手机触屏各试 2 轮，感受是否要再加大打喷嚏上抬幅度（当前 `0.44 rad`）或延长借声掩护窗（当前 `2.5–3.5s`）。
2. **艺术基调与比例**：
   - 采用冷静机构风低多边形配色（暖灰绿瓷砖 + 冷白日光灯 + 琥珀流金丝带 + 荧光绿紧急出口光）。15 词条的可视道具（倒挂小便池、洗西瓜大哥、湿滑黄牌、倒转排风扇、社牛邻居剪影）均已程序化建模，后续可按需导入外部商用安全 `.glb` 模型（预留 `cgltf` 扩展位）。
3. **专属许可证终稿措辞**：
   - 请复核 [`LICENSE`](./LICENSE) 中 `DwwLSM-NC` v1.0 全文（确认禁止第三方商用、显式豁免视频创作者/主播录屏直播变现、允许除 Anthropic/Claude 外 AI 训练、保留 `Lam Sik Man (DwwLSM)` 完整个人商用权与 AS IS 免责条款）。
4. **真机与跨端体验待验收项**：
   - 在 iOS Safari / Android Chrome 真机实测推门解 WebAudio、切后台返回后轻触恢复声音、以及双指操控「清晨双叉」不触发缩放；
   - 在 Windows / macOS 真机实测 Pointer Lock 按 `Esc` 自动暂停与点“继续”重锁，以及 `F9` / `--portrait` 9:16 竖屏安全框与 `C` 键导出 PNG 作品卡；
   - 如需正式挂出桌面便携安装包到 GitHub Releases，推送 `v0.1.0` Tag 即可自动触发 `.github/workflows/release.yml`。
