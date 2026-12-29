# 自定义标题栏与云母材质

KTUI 在桌面端默认启用符合 WinUI 3 视觉标准的自定义无边框标题栏（`WindowDesc::custom_titlebar = true`）与 Windows 11 Mica 云母材质。

macOS 默认在左上角使用 AppKit 原生红绿灯。标题图标、文字和居中控件会为它们留出空间，右侧仍可添加置顶、主题和自定义操作。下表中的关闭、最小化和最大化显隐设置分别控制原生关闭、最小化和缩放按钮。`set_show_titlebar(false)` 会一起隐藏自定义标题栏和红绿灯。`decorated = true` 时由系统管理整个标题栏。

## 标题栏设计规范（Titlebar Cleanliness）

默认自定义标题栏应保持简洁克制：**图标 + 标题 + 最小化 + 最大化 + 关闭**。

```cpp
win->titlebar().set_icon_text("❖");
win->set_title("KerneTile Studio");
```

::: warning 不要在默认标题栏堆砌开关按钮
遵循 Windows 11 / WinUI 3 规范，`set_pin_button_visible(true)` 与 `set_theme_button_visible(true)` 默认关闭。建议将「主题切换」与「窗口置顶」放入 `"__settings__"` 设置页中，仅在用户主动勾选「在标题栏显示快捷按钮」时开启。
:::

### `WindowTitlebar` 常用接口

| 方法 | 说明 |
| :--- | :--- |
| `set_icon_text(str)` | 设置标题栏左侧矢量字符图标 |
| `add_action(glyph, tooltip, on_click)` | 在右侧控制按钮旁追加自定义快捷动作 |
| `set_pin_button_visible(bool)` | 显示/隐藏窗口置顶快捷按钮（默认 `false`） |
| `set_theme_button_visible(bool)` | 显示/隐藏深浅色切换快捷按钮（默认 `false`） |
| `set_minimize_button_visible(bool)` | 控制最小化按钮显隐 |
| `set_maximize_button_visible(bool)` | 控制最大化/还原按钮显隐 |
| `set_close_button_visible(bool)` | 控制关闭按钮显隐 |

## 窗口背景材质（`WindowBackdrop`）

在 Windows 11（D3D12 模式）下自动调用 DWM 系统云母材质；在旧版系统、Pure-GDI 或 Linux/Web/Android 上自动平滑回退为对应主题纯色底板。

| 枚举值 | 视觉表现 | 推荐场景 |
| :--- | :--- | :--- |
| `WindowBackdrop::Mica`（默认） | 柔和透明质感，微微透出桌面壁纸色调 | 常规桌面工具与设置类应用 |
| `WindowBackdrop::MicaAlt` | 更深沉的层次感，增强顶部标签栏对比度 | 多标签文档、浏览器、IDE 风格应用 |
| `WindowBackdrop::None` | 纯色不透明背景 | 高对比度或自定义纯色背景界面 |

```cpp
win->set_backdrop(ktui::WindowBackdrop::MicaAlt);
win->set_always_on_top(true);
```

::: tip 移动端与 Web 端自动适配
在 WebAssembly 与 Android 端运行同一份代码时，将 `desc.custom_titlebar = false` 即可隐藏桌面标题栏，让内容自然铺满浏览器或手机屏幕。
:::

<RelatedLinks :items="[
  { title: '主题系统与 Design Tokens', description: '了解深浅色波纹切换与 ThemeScopeGuard', link: '/guides/styling/themes-and-tokens' },
  { title: '高工艺渲染与表面材质', description: '探索 G2 圆角、IGN 抖动与亚克力微颗粒', link: '/guides/styling/materials-and-polish' }
]" />
