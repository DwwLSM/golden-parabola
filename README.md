# 《黄金抛物线》 Golden Parabola

一款“一本正经胡说八道”的抽象男厕物理喜剧游戏——将**场景化男厕大厅（Diegetic Lobby）+ 流体抛物线微操 + 借声掩护节奏 + 《8 号出口》式异常轮回 + 反人类公厕硬件故障**融成一场荒诞又上头的无缝循环。

- **在线试玩（GitHub Pages / WebAssembly）**：`https://dwwlsm.github.io/golden-parabola/`
- **桌面便携版（Windows x64 / Linux x64 / macOS ARM64）**：见 [GitHub Releases](https://github.com/DwwLSM/golden-parabola/releases)

## 核心架构亮点

- **自研极简 C++23 引擎（`GP-Engine`）**：支持可选 `-DGP_ENABLE_CPP26=ON` 特性探测；核心与 Wasm 路径禁用 C++ 异常（`-fno-exceptions` + `JSON_NOEXCEPTION`）。
- **无头两级确定性核（`src/core/`）**：自研 `PCG32` + `SplitMix64` 与固定整数映射（禁 `std::uniform_*`），保证关卡生成、15 词条抽卡、每日一厕与 `?v=1&seed=...` 挑战链在四端逐 bit 一致；固定 `1/120s` 流体物理步长、零热路径堆分配。
- **极薄跨端 RHI**：严格限定 OpenGL 3.3 / 4.1 Core、WebGL 2 与 GLES 3.0 公共着色器子集；结算《当代流体艺术展》作品卡在纯 CPU 侧绘制 RGBA 缓冲，桌面导 PNG、网页直推 Canvas。
- **双端差异手感与无缝四拍循环**：桌面精密键鼠（`WASD`、`Q/E` 独立双叉、`A/D` 湿滑抗滑、Pointer Lock 丢失自动暂停、`F9`/`--portrait` 竖屏安全框）+ 移动端直觉触屏（双指独立双叉、iOS `gesturestart` 拦截与手势 WebAudio 恢复）。

## 本地构建

### 桌面端（CMake + C++23）

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

开启开发态 Dear ImGui 物理调参面板：

```bash
cmake -B build-dev -DCMAKE_BUILD_TYPE=Debug -DGP_ENABLE_IMGUI=ON
cmake --build build-dev --parallel
```

### 网页端（Emscripten / WebAssembly，单线程零 `SharedArrayBuffer`）

```bash
emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release -DGP_BUILD_TESTS=OFF
cmake --build build-web --parallel
```

## 反馈与贡献说明

**欢迎提交 Issue 与游玩体验反馈，暂不接受外部代码 Pull Request**（以保证项目版权清晰与个人后续多平台商业发行权不受污染）。

## 许可证

本项目采用独立自定义非商业许可证 **`DwwLSM Personal Non-Commercial & No-Claude License (DwwLSM-NC)`**，详见 [`LICENSE`](./LICENSE)（注意：本项目**不是** MIT 协议）。

- 禁止任何第三方将源码、构建产物或资产用于商业用途；
- **明确豁免视频创作者、UP 主、主播与媒体**录制、直播、剪辑并商业变现实机游玩画面；
- 明确允许除 **Anthropic PBC / Claude** 以外的 AI 模型抓取与训练，严格禁止 Claude 系列模型与爬虫抓取、摄入或训练；
- 版权持有人 `Lam Sik Man (DwwLSM)` 保留完整的个人商用及商店发行权利。
