# KerneTile (KTUI)

**基于 C++20 的超轻量跨平台声明式 UI 框架与官方示例（Fluent 2 / WinUI 3 风格）。**

> **核心优势**
> - **极致轻量**：最小应用 ~600 KB，完整 60+ 控件 Gallery ~1 MB（零第三方运行时 / VC++ Redist 依赖）。
> - **超低内存**：Windows Pure-GDI 模式下私有工作集仅 ~8.2 MB，无需重型浏览器内核或脚本虚拟机。
> - **双后端同源渲染**：依托 [KerneTile-Core](https://github.com/Laster-dev/KerneTile-Core)，同时支持 **GPU Compute**（D3D12 / Vulkan / Metal / WebGPU）与 **多线程 SIMD CPU 瓦片光栅器**（Windows Pure-GDI / Linux / 嵌入式），外加 16×16 脏瓦片局部更新与 Dual-Kawase 毛玻璃。
> - **开箱即用**：C++20 指定初始化器声明式语法、弹簧微动效、2D `VectorPath` 贝塞尔矢量绘图、`TransformScope`/`OpacityScope` 变换与透明度、线性空间亚像素字体与彩色 Emoji、UAX #14 英文按词折行与中文避头尾标点、内存 `.ttf/.otf` 字体注册（`FontRegistry`）、OS 级独立非激活浮窗（Popup）、内置 PNG/JPG/BMP/GIF/SVG 解码、原生文件对话框、IME 与跨平台无障碍支持。
> - 🌐 **在线体验（WebAssembly）**：https://laster-dev.github.io/KerneTile/

---

## 生态仓库划分

本项目采用**内核、UI 框架、扩展组件、外部叠层**四仓解耦架构，按需组合：

| 仓库 | 定位 | 解决什么问题 |
| :--- | :--- | :--- |
| **[KerneTile](https://github.com/Laster-dev/KerneTile)**（本仓库） | **KTUI 声明式 UI 框架 + Gallery 示例** | 提供窗口生命周期、布局引擎、响应式绑定、Fluent 2 基础控件库及 `ktui_gallery` 完整展厅。 |
| **[KerneTile-Core](https://github.com/Laster-dev/KerneTile-Core)** | **底层 2D 绘制内核** | 负责图元分箱、脏瓦片追踪、文本字形图集、SDF/圆角/阴影/毛玻璃光栅化与多端 GPU/CPU 后端；本仓库通过 CMake `FetchContent` 自动引入。 |
| **[KTUI-Extras](https://github.com/Laster-dev/KTUI-Extras)** | **重型/专业扩展控件库** | 收录终端、停靠面板、十六进制查看器、高级取色器、日历等 22 个重型组件，避免膨胀核心框架体积。 |
| **[KerneTile-OverlayExt](https://github.com/Laster-dev/KerneTile-OverlayExt)** | **外部 DirectX 叠层扩展** | 专注 DX9 / DX11 / DX12 外部进程/游戏画面叠层绘制（Shared/External Overlay）及靶场测试，与标准桌面应用解耦。 |

---

## 目录说明

```text
KerneTile/
├── KTUI/                  # KTUI 声明式 UI 框架核心源码与平台抽象层 (PAL: Win32 / Linux / macOS / Android / Web)
├── examples/
│   └── ktui_gallery/      # 官方全控件展厅应用 (ktui_gallery)
├── tests/                 # KTUI 框架级单元测试 (弹簧物理、脏区渲染隔离、端到端交互)
├── android/               # Android Gradle 工程封装
├── docs/                  # 移植指南与代码审计文档
├── scripts/               # WebAssembly 构建、打包与单文件发布辅助脚本
├── skills/                # AI 辅助编写 KTUI 界面的 Skill 规范
├── CMakeLists.txt         # 顶层构建配置 (自动 FetchContent 拉取 KerneTile-Core)
└── CMakePresets.json      # Visual Studio / VS Code 一键预设 (D3D12+CPU / Pure-GDI)
```

---

## 快速构建

### 方式一：IDE 图形化一键构建（推荐）
直接使用根目录的 [CMakePresets.json](CMakePresets.json)，在 Visual Studio 或 VS Code 中打开 `KerneTile` 目录：
- 选择 **`Windows D3D12 + CPU`**（默认 GPU + CPU 回退）或 **`Windows Pure-GDI (CPU)`**（纯 CPU + GDI 极简模式）
- 启动目标选择 `ktui_gallery` 即可运行。

### 方式二：命令行构建与测试
```powershell
# 配置并自动拉取 KerneTile-Core（默认锁定稳定 Tag）
cmake -S . -B build -DBUILD_TESTING=ON

# 编译 Gallery 与测试
cmake --build build --config Release -j 8

# 运行 KTUI 单元测试
ctest --test-dir build -C Release --output-on-failure
```

- **Pure-GDI 模式**：配置时追加 `-DKERNETILE_WINDOWS_PURE_GDI=ON`
- **本地内核联调**：将 `KerneTile-Core` 放在同级目录 `../KerneTile-Core` 下即可自动识别，或显式追加 `-DKERNETILE_CORE_LOCAL_DIR=D:/KTUI/KerneTile-Core`

---

## 协议

[MIT License](LICENSE)
