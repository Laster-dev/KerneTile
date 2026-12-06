# F12 DevTools、日志与测试

KerneTile 内置 Debug 专属可视化调试工具、零 Release 开销日志宏与自动化测试套件。

## 1. F12 UI 检查器（Debug 专属，Release 0 字节）

在 Debug 构建中运行任意 KTUI 应用时支持以下热键：

| 快捷键 | 功能 |
| :--- | :--- |
| **`F12`** | 打开/关闭 **KTUI DevTools** 独立检查器窗口，实时查看渲染树、`BoxConstraints`、盒模型边界与控件属性 |
| **`Shift + F12`** | 开启/关闭 **16×16 脏瓦片热力图**，高亮显示每帧重绘的精确瓦片，用于排查多余的全屏重绘 |

也可通过代码主动启用：

```cpp
win->set_inspector_enabled(true);
win->set_inspector_dirty_tiles(true);
```

## 2. 零开销日志宏

```cpp
#include <kernetile/core/log.hpp>

KT_LOG_INFO("Viewport resized: %dx%d", w, h);
KT_LOG_WARN("Falling back to CPU rasterizer");
KT_LOG_ERR("Asset load failed: %s", path.c_str());
```

Release 模式下自动完全剔除；如需临时开启 Release 日志，追加 `-DKERNETILE_ENABLE_LOGS`。

## 3. 自动化测试（CTest）

| 测试目标 | 覆盖内容 |
| :--- | :--- |
| `test_ktui_widgets_unit` | 全部控件逻辑、布局约束、响应式绑定与 v2.3 全量 45 个 `I*Style` 可插拔样式注入 |
| `test_ktui_dirty_and_render` | 16×16 脏瓦片局部重绘隔离、弹簧物理与渲染指令正确性 |
| `test_ktui_e2e_app` | 端到端完整窗口交互（点击、焦点、键盘输入、触控滑动与溢出拖拽） |

```powershell
cmake -S . -B build-test -G Ninja -DCMAKE_BUILD_TYPE=Release `
    -DBUILD_TESTING=ON `
    -DKERNETILE_BUILD_EXAMPLES=OFF `
    -DKERNETILE_ENABLE_LTO=OFF

cmake --build build-test --target test_ktui_widgets_unit test_ktui_dirty_and_render test_ktui_e2e_app --parallel
ctest --test-dir build-test --output-on-failure
```
