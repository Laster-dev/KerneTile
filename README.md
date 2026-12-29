# KerneTile (KTUI)

**基于 C++20 的超轻量跨平台声明式 UI 框架与官方示例（Fluent 2 / WinUI 3 风格，v2.0 SwiftUI / Flutter 式流式链式 DSL）。**

> **核心优势**
> - **v2.0 流式链式 DSL**：最核心 1 个参数进构造函数，容器直接 `{ ... }` 装子控件，其余属性与 `.bind()` / `.bind_two_way()` 全部无序 `.prop(val)` 链式编写，零包装堆分配且保持控件级链接期自动裁剪（DCE）。
> - **v2.3 三层解耦与可插拔样式**：全部 45 个视觉控件彻底分离 **Data / Style / Logic** 三层，支持全局 `ktui::use_style<IStyle, MyStyle>()`、RAII 局部 `StyleScopeGuard` 与单控件 `.style<T>()` 零 RTTI 热替换。
> - **极致轻量**：单文件 Hybrid CRT 应用 ~627–710 KB，完整 52 页 `ktui_gallery` 应用 Clang-CL Release 仅 ~1.50 MiB（零第三方运行时 / VC++ Redist 依赖）。
> - **超低内存**：Windows Pure-GDI 模式下无需 `d3d12.dll`/`dxgi.dll`，极低私有工作集运行，静止时零 CPU 占用。
> - **双后端同源渲染**：内置 [core/](core/)，支持 **GPU Compute**（D3D11 / D3D12 / Vulkan / Metal / WebGPU）与 **多线程 SIMD CPU 瓦片光栅器**（Windows Pure-GDI / Linux / 嵌入式），内置 16×16 脏瓦片局部更新与高斯/背景模糊。
> - **开箱即用**：二阶物理弹簧微动效、2D `Canvas` 与 `Chart` 矢量图表、`TransformScope`/`OpacityScope` 变换与透明度、线性空间亚像素字体与彩色 Emoji、UAX #14 英文按词折行与中文避头尾标点、内存 `.ttf/.otf` 字体注册、OS 级独立非激活浮窗（Popup）、内置 PNG/JPG/BMP/GIF/SVG 解码、原生文件对话框、触控长按/惯性打断、IME 与跨平台无障碍支持。
> - 📚 **官方开发手册（VitePress）**：https://laster-dev.github.io/KerneTile/docs/
> - 🌐 **在线体验（WebAssembly 展厅）**：https://laster-dev.github.io/KerneTile/

---

## v2.0 声明式语法一览

```cpp
#include <ktui/ktui.hpp> // 或单文件 SDK：import kernetile; / #include "kernetile.hpp"
using namespace ktui;

WidgetPtr build_panel(State<bool>& is_disabled, Color muted_text) {
    return VStack {
        Button("标准按钮")
            .max_width(210.0f)
            .variant(ButtonVariant::Accent)
            .padding(8.0f, 14.0f)
            .on_click([]() { /* 点击事件 */ })
            .bind(&RenderButton::set_disabled, is_disabled),
        HStack {
            Checkbox("禁用开关")
                .bind_two_way(is_disabled),
            Text("提示信息")
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .color(muted_text)
        }
        .spacing(8.0f)
        .align(AlignItems::Center)
    }
    .spacing(16.0f)
    .padding(20.0f);
}
```

---

## 源码与扩展仓库

本仓库同时维护 KTUI 和底层绘制内核。两者使用同一份 Git 版本，扩展组件可单独接入。

| 仓库 | 定位 | 解决什么问题 |
| :--- | :--- | :--- |
| **[KerneTile](https://github.com/Laster-dev/KerneTile)**（本仓库） | **KTUI 声明式 UI 框架 + Gallery 示例** | 提供窗口生命周期、布局引擎、零包装响应式绑定、Fluent 2 基础控件库及 `ktui_gallery` 完整展厅。 |
| **[core/](core/)** | **底层 2D 绘制内核** | 负责图元分箱、脏瓦片追踪、文本字形图集、SDF/圆角/阴影/背景模糊光栅化与多端 GPU/CPU 后端。CMake 直接构建该目录。 |
| **[KTUI-Extras](https://github.com/Laster-dev/KTUI-Extras)** | **重型/专业扩展控件库** | 收录终端、停靠面板、十六进制查看器、高级取色器、日历等重型扩展组件，避免膨胀核心框架体积。 |
| **[KerneTile-OverlayExt](https://github.com/Laster-dev/KerneTile-OverlayExt)** | **外部 DirectX 叠层扩展** | 专注 DX9 / DX11 / DX12 外部进程与游戏画面叠层绘制，与标准桌面应用解耦。 |

---

## 目录说明

```text
KerneTile/
├── core/                  # 同版本的底层渲染内核及后端测试
├── KTUI/                  # KTUI 声明式 UI 框架核心源码与平台抽象层 (PAL: Win32 / Linux / macOS / Android / Web)
├── examples/
│   └── ktui_gallery/      # 官方全控件展厅应用 (ktui_gallery，涵盖 52 个演示页)
├── tests/                 # KTUI 框架级单元测试与端到端测试 (弹簧物理、脏区渲染隔离、控件单测、E2E)
├── android/               # Android Gradle 工程封装
├── docs/                  # 移植指南、路线图与代码审计文档
├── scripts/               # 单文件 SDK 合并 (amalgamate.py)、WebAssembly 打包脚本
├── skills/                # AI 辅助编写 KTUI 界面的 Skill 规范 (skills/ktui/SKILL.md)
├── CMakeLists.txt         # 顶层构建配置与可选安装导出
└── CMakePresets.json      # VS Code / Visual Studio 多编译器、多平台一键构建预设
```

---

## 快速构建

### 方式一：VS Code / Visual Studio 预设一键构建（推荐）

直接打开根目录，基于 [CMakePresets.json](CMakePresets.json) 在 IDE 中直接选择工具链与后端配置：

| 预设名称 | 编译器 / 工具链 | 说明 |
| :--- | :--- | :--- |
| `win-default` | Windows MSVC x64 | 默认 D3D11 GPU 合成 + CPU 回退 |
| `win-d3d12` | Windows MSVC x64 | D3D12 GPU 合成，启用测试时覆盖 WARP 一致性 |
| `win-clangcl` | Windows Clang-CL x64 | Clang-CL `-Oz` + Full LTO + Hybrid CRT（更小体积） |
| `win-pure-gdi` / `win-clangcl-gdi` | MSVC / Clang-CL | 纯 CPU + GDI 后端（无 D3D12/DXGI 依赖） |
| `win-ninja-clangcl` / `win-ninja-msvc` | Ninja Multi-Config | 高速并行增量编译，导出 `compile_commands.json` |
| `win-dev-pch` | Clang-CL + PCH | 开启预编译头与 Debug F12 UI 检查器，适合快速迭代 |
| `win-minimal-sdk` | Clang-CL + Pure-GDI | 关闭示例、测试与可选媒体解码器，输出极简静态库 |
| `linux-release` / `macos-release` / `web-release` | Clang / GCC / Zig / Emscripten | 跨平台桌面与 WebAssembly 构建预设 |

启动目标选择 `ktui_gallery` 即可运行官方展厅。

### 方式二：命令行构建与测试

```powershell
# 使用 CMake Preset 配置并构建（MSVC 或 Clang-CL）
cmake --preset win-clangcl
cmake --build --preset win-clangcl-release --parallel 8

# 运行全套 KTUI 单元测试与 E2E 测试
ctest --preset win-clangcl-release --output-on-failure
```

或手动指定参数构建：

```powershell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 8
ctest --test-dir build -C Release --output-on-failure
```

Windows 默认使用 D3D11。单独配置 D3D12 时传入 `-DKERNETILE_WINDOWS_D3D11=OFF`，Pure GDI 使用 `-DKERNETILE_WINDOWS_PURE_GDI=ON`。请为不同后端使用独立的构建目录。

外部应用通过 `KTUI::core` 链接，参见[源码接入与安装包使用](docs/get-started/installation.md)。

### 方式三：单文件 SDK 直接集成（免 CMake 子工程）

可从 [GitHub Releases](https://github.com/Laster-dev/KerneTile/releases) 下载单文件分发版，或本地执行 `python scripts/amalgamate.py` 生成：

- **C++20 模块版（`kernetile.ixx` + `import kernetile;`）**：
  ```powershell
  cl /nologo /std:c++20 /O2 /utf-8 /EHsc /bigobj /interface /c kernetile.ixx
  cl /nologo /std:c++20 /O2 /utf-8 /EHsc main.cpp kernetile.obj /Fe:app.exe
  ```
- **极致体积 Hybrid CRT 版（免 VC++ Redist，可省去 ~350–450 KB UCRT 静态体积）**：
  ```powershell
  cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 /interface /c kernetile.ixx
  cl /nologo /std:c++20 /O1 /Ob1 /GL /GF /Gy /Gw /GS- /Zc:inline /utf-8 /EHs-c- /GR- /D_HAS_EXCEPTIONS=0 /D_HAS_STATIC_RTTI=0 main.cpp kernetile.obj /Fe:app.exe /link /LTCG /OPT:REF /OPT:ICF=5 /INCREMENTAL:NO /NODEFAULTLIB:libucrt.lib ucrt.lib
  ```
- **传统双文件版**：将 `kernetile.hpp` 与 `kernetile.cpp` 加入任意 C++20 工程编译即可。

---

## 协议

[MIT License](LICENSE)
