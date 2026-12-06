# SettingsCard / SettingsExpander

<WidgetHeader category="集合与设置" header="<ktui/widgets/settings_card/settings_card_logic.hpp>" render-node="RenderSettingsCard / RenderSettingsExpander" style-interface="ISettingsCardStyle / ISettingsExpanderStyle" since="v2.0 · v2.3 Pluggable" />

原生 Windows 11 设置页标准条目卡片与可折叠分组卡片，内置窄屏自动双行堆叠防挤压机制。

## 何时使用

- **推荐使用**：`"__settings__"` 设置页面、偏好配置面板与带二级明细的「关于本应用」信息区。
- **替代方案**：普通非设置场景的通用折叠区请使用 [Expander](/widgets/collections/expander)。

## 基础示例

```cpp
ktui::SettingsExpander("外观与个性化")
    .description("主题、背景材质与字号缩放")
    .expanded(true)
    .items({
        ktui::SettingsCard("深色模式")
            .description("立即切换深浅色主题")
            .is_nested(true)
            .child(ktui::ToggleSwitch().checked(true))
    })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_click(...)` | `Fn<void()>` | 点击或键盘激活（Space/Enter）时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.header(...)` | `std::string` | — | 控件上方的标题文案或头部自定义控件 |
| `.description(...)` | `std::string` | — | 标题下方的辅助说明描述文本 |
| `.header_icon_svg(...)` | `std::string` | — | 头部左侧 SVG 矢量图标路径 |
| `.header_icon(...)` | `std::string` | — | 头部左侧图标 |
| `.action_icon_svg(...)` | `std::string` | — | 右侧动作指示 SVG 图标路径或名称 |
| `.action_icon(...)` | `std::string` | — | 右侧动作指示图标 |
| `.is_click_enabled(...)` | `bool` | `false` | 是否启用整卡点击交互 |
| `.click_enabled(...)` | `bool` | `false` | 是否允许整卡响应点击交互 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.is_nested(...)` | `bool` | `false` | 是否作为 SettingsExpander 内部嵌套子卡片渲染 |
| `.nested(...)` | `bool` | `false` | 是否为嵌套子卡片样式 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.content(...)` | `WidgetPtr` | `nullptr` | 主体文本内容或自定义内容 |
| `.directional_rim(...)` | `bool` | `false` | 是否开启光源方向性高光边框 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ISettingsCardStyle / ISettingsExpanderStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ISettingsCardStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ISettingsCardStyle, MyCustomStyle>();
```

## 交互与注意事项

在移动端或窄桌面窗口下自动将右侧 `.child(...)` 折至标题下方，避免文字被挤成单字竖排。

<RelatedLinks :items="[
  { title: 'Expander 折叠面板', description: '通用可折叠内容容器', link: '/widgets/collections/expander' },
  { title: '创建第一个完整应用', description: '查看标准 __settings__ 页面示例', link: '/get-started/first-app' }
]" />
