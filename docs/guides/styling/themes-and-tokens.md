# 主题系统与 Design Tokens

KTUI 内置完整的 Fluent 2 深浅色主题系统与语义化 `DesignTokens`，支持平滑波纹全局换肤与 RAII 局部主题隔离。

## 1. 全局主题切换（带平滑波纹过渡）

```cpp
// 使用内置深色 / 浅色 Fluent 2 主题
app.set_theme(ktui::Theme::dark());
app.set_theme(ktui::Theme::light());

// 从指定屏幕坐标（如主题按钮点击位置）向外扩散波纹换肤
app.set_theme_with_ripple(ktui::Theme::light(), click_global_pos);
```

也可以直接监听 `app.theme`（`Property<Theme>`）响应全局主题变化，或在自定义绘制代码中读取当前上下文主题：

```cpp
const ktui::Theme& t = ktui::ThemeContext::current();
ktui::Color primary_text   = t.colors.text_primary;
ktui::Color secondary_text = t.colors.text_secondary;
ktui::Color accent_color   = t.colors.accent;
```

## 2. 局部主题作用域：`ThemeScopeGuard`

利用 RAII 守卫，可以在深色应用窗口中局部嵌入一块浅色预览区域（或反之），离开作用域自动恢复外层主题：

```cpp
ktui::WidgetPtr build_light_preview() {
    ktui::ThemeScopeGuard guard(ktui::Theme::light());
    return ktui::Box {
        ktui::VStack {
            ktui::Text("浅色局部预览卡片").font_weight(ktui::FontWeight::SemiBold),
            ktui::Button("操作按钮").variant(ktui::ButtonVariant::Accent)
        }
        .spacing(10.0f)
    }
    .theme_card(true)
    .padding(16.0f);
}
```

## 3. Theme vs Pluggable Style 的边界

| 定制需求 | 推荐方案 |
| :--- | :--- |
| 调整深浅色、强调色、边框/文字语义颜色、基础圆角与字体 | 修改 `Theme` / `DesignTokens` 或使用 `ThemeScopeGuard` |
| 彻底改变控件几何结构、动画模型，或切换到 Material 3 / macOS / 自定义风格 | 使用 v2.3 的 **`I*Style` 可插拔样式系统** |

<RelatedLinks :items="[
  { title: 'v2.3 三层解耦与可插拔样式', description: '了解如何零 RTTI 替换控件外观实现', link: '/guides/styling/pluggable-styles' },
  { title: 'Theme & StyleRegistry API', description: '查阅 Theme、DesignTokens 与 StyleRegistry 类参考', link: '/api/theme-and-style' }
]" />
