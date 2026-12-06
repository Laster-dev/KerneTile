# 应用生命周期与多窗口

`ktui::Application` 是整个进程的事件循环、主题分发与窗口注册中心；每个顶层窗口由 `ktui::Window` 表示。

## 最小应用生命周期

```cpp
#include <ktui/ktui.hpp>

int main() {
    ktui::Application app;

    ktui::WindowDesc desc;
    desc.title = "Main Window";
    desc.size = {960.0f, 640.0f};
    desc.min_size = {480.0f, 360.0f};

    auto win = app.create_window(desc);
    if (!win) return 1;

    win->set_content(ktui::Center { ktui::Text("Hello KTUI") });
    win->show();

    return app.run(); // 阻塞直至最后一个窗口关闭或调用 app.quit()
}
```

## 常用生命周期 API

| 所属类 | 方法 | 说明 |
| :--- | :--- | :--- |
| `Application` | `create_window(const WindowDesc&)` | 创建并注册一个新窗口，返回 `std::shared_ptr<Window>` |
| `Application` | `close_window(uint32_t id)` | 按 ID 关闭指定窗口 |
| `Application` | `main_window()` / `windows()` | 获取主窗口或当前所有存活窗口列表 |
| `Application` | `run()` / `quit(int code = 0)` | 启动事件循环 / 主动请求退出进程 |
| `Window` | `show()` / `hide()` / `close()` | 显示、隐藏或关闭窗口 |
| `Window` | `set_content(WidgetPtr)` | 挂载或替换根 Widget 树 |
| `Window` | `set_size(Vec2)` / `size()` / `center_on_screen()` | 设置/读取逻辑尺寸（DPI 缩放后）或居中显示 |
| `Window` | `on_resize(fn)` / `on_close(fn)` | 监听尺寸变化或拦截关闭请求（返回 `false` 可取消关闭） |

## 多窗口协作

可在任意时刻调用 `app.create_window(...)` 创建工具窗、模态窗或辅助独立窗口：

```cpp
ktui::WindowDesc tool_desc;
tool_desc.title = "属性面板";
tool_desc.size = {360.0f, 520.0f};
tool_desc.type = ktui::WindowType::ToolWindow;
tool_desc.always_on_top = true;

auto tool_win = app.create_window(tool_desc);
if (tool_win) {
    tool_win->set_content(build_inspector_ui());
    tool_win->show();
}
```

::: tip 静止零 CPU 占用
`app.run()` 底层基于平台原生事件阻塞等待（Win32 `GetMessage` / Linux `poll` / macOS `NSApp` / Android `ALooper` / Web `rAF`），当没有输入事件或动画推进时，进程完全休眠，CPU 占用为 **0%**。
:::

<RelatedLinks :items="[
  { title: '自定义标题栏与云母材质', description: '配置 WinUI 3 标题栏图标与 Mica/MicaAlt 材质', link: '/guides/app/titlebar-and-backdrop' },
  { title: '浮层与独立弹窗', description: '了解 InWindow 与 OsWindow 浮层呈现模式', link: '/guides/app/overlays-and-popups' },
  { title: 'App & Window API 参考', description: '查阅 WindowDesc 完整字段与方法签名', link: '/api/app' }
]" />
