# Theme & StyleRegistry API

头文件：`<ktui/theme/theme.hpp>`、`<ktui/theme/theme_scope.hpp>`、`<ktui/theme/design_tokens.hpp>`、`<ktui/theme/style_registry.hpp>`

## `Theme` & `ThemeScopeGuard`

- `Theme::dark()` / `Theme::light()`：内置 Fluent 2 深浅色主题预设
- `ThemeContext::current()`：获取当前渲染/布局上下文中的活动 `const Theme&`
- `ThemeScopeGuard(const Theme&)`：RAII 局部主题切换守卫，离开作用域自动恢复外层主题

## `StyleHost`（v2.3）

```cpp
class StyleHost {
public:
    virtual ~StyleHost() = default;
    virtual void request_paint() = 0;
    virtual void request_layout() = 0;
};
```

## `StyleRegistry` & 顶层快捷函数（v2.3）

零 RTTI、O(1) 查找的可插拔样式注册表（优先级：单控件 `.style(...)` > 局部 `StyleScopeGuard` > 全局 `StyleRegistry` > 内置 `Fluent*Style`）：

```cpp
// 全局注册无参样式类型
ktui::use_style<IStyle, ConcreteStyle>();

// 全局注册带参数配置原型（每次实例化拷贝构造）
ktui::use_style<IStyle>(ConcreteStyle{ ... });

// 恢复框架默认样式
ktui::reset_style<IStyle>();

// 底层工厂注册与按优先级解析
ktui::StyleRegistry::use_factory<IStyle>(factory);
auto inst = ktui::StyleRegistry::create<IStyle, DefaultStyle>();
```

## `StyleScopeGuard`（v2.3）

RAII 栈式局部样式作用域守卫（不可拷贝/移动，支持链式调用 `.use<...>()`）：

```cpp
ktui::StyleScopeGuard scope;
scope.use<ktui::IButtonStyle, MyButtonStyle>()
     .use<ktui::ISliderStyle>(MySliderStyle{ .track_height = 6.0f });
```

完整 45 个 `I*Style` 接口清单参见 [v2.3 三层解耦与可插拔样式指南](/guides/styling/pluggable-styles)。
