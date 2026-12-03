# KTUI (KerneTile UI Framework)

**KTUI** 是面向现代硬件的超轻量跨平台 C++20 声明式 UI 框架（Fluent 2 / WinUI 3 风格），构建于 [KerneTile-Core](https://github.com/Laster-dev/KerneTile-Core) 2D 瓦片渲染底座之上。

---

## 核心特性

- **C++20 指定初始化器声明式语法**：参数具名自解释，无需宏或外部代码生成器。
- **跨平台抽象层（PAL）**：支持 Windows（Win32 / D3D12 / Pure-GDI / UIA / IMM32）、Linux（Wayland + X11 自动回退）、macOS（Cocoa / Metal / CoreText）、Android（NDK / Vulkan / CPU）、Web（WebAssembly / WebGPU / Canvas 2D）以及无头测试后端（Headless）。
- **响应式数据绑定**：支持 `Property<T>` / `State<T>`、`.bind(...)` 单向绑定、`.bind_two_way(...)` 双向绑定（内置防环路与 `alive_token()` 生命周期守卫）。
- **物理弹簧动画与脏瓦片局部更新**：二阶阻尼谐振子解析闭式解，打断时速度连续；外观变化绕过布局计算，仅更新 16×16 脏瓦片，静止时零 CPU 占用。
- **按需裁剪的模块化构建**：支持通过 CMake 选项独立开关 SVG（NanoSVG）、图像解码（`stb_image`）、原生文件对话框、Mica 壁纸采样、系统托盘、富文本剪贴板、F12 DevTools 检查器等模块。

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
        .title = "KTUI Quick Start",
        .width = 480,
        .height = 320
    });

    window->set_content(
        VStack {
            .spacing = 12.0f,
            .padding = EdgeInsets{24.0f},
            .children = {
                Text {
                    .text = "Hello, KTUI!",
                    .font_size = 24.0f,
                    .role = TextRole::Title
                },
                TextBox {
                    .placeholder = "输入名称...",
                    .on_change = [name](const std::string& v) { name.set(v); }
                }.bind_two_way(name),
                Button {
                    .label = "点击计数",
                    .variant = ButtonVariant::Accent,
                    .on_click = [count]() mutable { count.set(count.get() + 1); }
                }
            }
        }
    );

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
│   └── widgets/           # 45 个核心控件的非模板布局/绘制/交互实现（*.cpp）
├── third_party/           # 精简内嵌依赖（nanosvg / stb）
└── CMakeLists.txt         # KTUI 静态库（ktui_pal / KTUI::core）构建配置
```

---

## 构建与运行示例

在仓库根目录执行：

```powershell
# 配置并构建官方全控件展厅 (ktui_gallery) 与单元测试
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release -j 8

# 运行单元测试
ctest --test-dir build -C Release --output-on-failure

# 启动官方展厅 (Windows)
.\build\Release\ktui_gallery.exe
```

更多说明请参考根目录 [README.md](../README.md) 与 [跨平台移植指南](../docs/PORTING_GUIDE.md)。
