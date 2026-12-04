# KTUI (KerneTile UI Framework)

**KTUI** 是面向现代硬件的超轻量跨平台 C++20 声明式 UI 框架（Fluent 2 / WinUI 3 风格），构建于 [KerneTile-Core](https://github.com/Laster-dev/KerneTile-Core) 2D 瓦片渲染底座之上。

---

## 核心特性

- **v2.0 SwiftUI / Flutter 风格 C++20 流式链式 DSL**：最核心内容传入构造函数，容器直接使用 `{ ... }` 写入子控件，其余属性与 `.bind(...)` / `.bind_two_way(...)` 全部无序链式调用，无需宏或外部代码生成器。
- **零包装按需数据绑定与高 DCE 亲和度**：`FluentMixin<Derived, RenderT>` 仅在调用 `.bind()` / `.bind_two_way()` 时惰性生成 `WidgetBindingStorage`，消除了旧版双层 `BoundWidget` 堆分配与虚函数转发；未用链式 setter 与未用控件在 Release + LTO (`/OPT:REF`) 下自动裁剪。
- **跨平台抽象层（PAL）**：支持 Windows（Win32 / D3D12 / Pure-GDI / UIA / IMM32）、Linux（Wayland + X11 自动回退）、macOS（Cocoa / Metal / CoreText）、Android（NDK / Vulkan / CPU）、Web（WebAssembly / WebGPU / Canvas 2D）以及无头测试后端（Headless）。
- **物理弹簧动画与脏瓦片局部更新**：二阶阻尼谐振子解析闭式解，打断时速度连续；外观变化绕过布局计算，仅更新 16×16 脏瓦片，静止时零 CPU 占用。
- **按需裁剪的模块化构建**：支持通过 CMake 选项独立开关 SVG（NanoSVG）、图像解码（`stb_image`）、原生文件对话框、Mica 壁纸采样、系统托盘、富文本剪贴板、F12 Debug UI 检查器等模块。

---

## 声明式语法示例

```cpp
#include <ktui/ktui.hpp>

using namespace ktui;

int main() {
    Application app;
    State<std::string> name{"KerneTile"};
    State<int> count{0};

    auto window = app.create_window({
        .title = "KTUI v2.0 Quick Start",
        .size = {480.0f, 320.0f}
    });

    window->set_content(
        VStack {
            Text("Hello, KTUI v2.0!")
                .font_size(24.0f)
                .font_weight(FontWeight::SemiBold),
            TextBox()
                .placeholder("输入名称...")
                .on_change([name](const std::string& v) { name.set(v); })
                .bind_two_way(name),
            Button("点击计数")
                .variant(ButtonVariant::Accent)
                .on_click([count]() mutable { count.set(count.get() + 1); })
        }
        .spacing(12.0f)
        .padding(24.0f)
    );

    window->show();
    return app.run();
}
```

---

## 目录结构

```text
KTUI/
├── include/ktui/          # 公共头文件（app / binding / animation / event / layout / pal / presentation / theme / tree / widgets）
├── src/
│   ├── app/               # Application / Window / DevTools 宿主实现
│   ├── pal/               # 各平台 PAL 后端（win32 / linux / wayland / macos / android / web / headless）
│   ├── presentation/      # 图像解码（stb_image）与矢量光栅化（NanoSVG）
│   └── widgets/           # 核心控件的非模板布局/绘制/交互实现（*.cpp）
├── third_party/           # 精简内嵌依赖（nanosvg / stb）
└── CMakeLists.txt         # KTUI 静态库（ktui_pal / KTUI::core）构建配置
```

---

## 可选编译开关 (`KTUI/CMakeLists.txt`)

| CMake 选项 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `KTUI_ENABLE_INSPECTOR` | `ON` | 仅在 `Debug` 配置下编入 F12 DevTools 与脏瓦片热力图（Release 自动零体积剥离） |
| `KTUI_ENABLE_SVG` | `ON` | 内置 NanoSVG 矢量图标光栅化 |
| `KTUI_ENABLE_IMAGE_DECODER` | `ON` | 内置 `stb_image`（PNG/JPG/BMP/GIF 解码） |
| `KTUI_ENABLE_FILE_DIALOG` | `ON` | 原生 OS 打开/保存/目录选择对话框 |
| `KTUI_ENABLE_MICA_WALLPAPER` | `ON` | 桌面 Mica 壁纸采样器 |
| `KTUI_ENABLE_SYSTEM_TRAY` | `OFF` | 可选原生系统托盘模块 |
| `KTUI_ENABLE_RICH_CLIPBOARD` | `OFF` | 可选剪贴板图像/文件格式模块 |
| `KTUI_ENABLE_DX_OVERLAY_HOST` | `OFF` | 可选 Windows DX 外部叠层宿主 |

---

## 构建与运行示例

在仓库根目录执行：

```powershell
# 使用预设构建（Windows Clang-CL 或 MSVC）
cmake --preset win-clangcl
cmake --build --preset win-clangcl-release --parallel 8

# 运行全套单元测试与 E2E 测试
ctest --preset win-clangcl-release --output-on-failure

# 启动官方展厅 (Windows Clang-CL)
.\build-clangcl\Release\ktui_gallery.exe
```

更多说明请参考根目录 [README.md](../README.md) 与 [跨平台移植指南](../docs/PORTING_GUIDE.md)。
