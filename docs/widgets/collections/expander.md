# Expander

<WidgetHeader category="集合与设置" header="<ktui/widgets/expander/expander_logic.hpp>" render-node="RenderExpander" style-interface="IExpanderStyle" since="v2.0 · v2.3 Pluggable" />

通用可折叠/展开内容面板，内置平滑展开过渡与旋转箭头图标。

## 何时使用

- **推荐使用**：高级选项折叠区、FAQ 问答手风琴、表单次要参数分组。
- **替代方案**：Windows 11 风格设置页分组请优先使用 [SettingsExpander](/widgets/collections/settings-card)。

## 基础示例

```cpp
ktui::Expander("高级编译参数")
    .subtitle("LTO、Hybrid CRT 与死代码裁剪")
    .is_expanded(false)
    .child(ktui::Text("此处放置高级配置表单项"))
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_expanded_changed(...)` | `Fn<void(bool)>` | 展开/折叠状态变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.header(...)` | `std::string` | `""` | 控件上方的标题文案或头部自定义控件 |
| `.subtitle(...)` | `std::string` | `""` | 主标题下方的副标题文本 |
| `.svg_path(...)` | `std::string` | `""` | SVG 路径 data 字符串或内置图标标识 |
| `.is_expanded(...)` | `bool` | `false` | 当前是否处于展开状态 |
| `.expanded(...)` | `bool` | `false` | 当前是否处于展开状态 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.compact(...)` | `bool` | `false` | 是否启用紧凑尺寸模式 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.content(...)` | `WidgetPtr` | `nullptr` | 主体文本内容或自定义内容 |
| `.corner_radii(...)` | `std::optional<std::array<float, 4>>` | `std::nullopt` | 四角独立圆角半径（左上、右上、右下、左下） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.content_padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置展开后内容区域的内边距 |
| `.content_padding(float all)` | `float all` | — | 设置展开后内容区域的内边距 |
| `.content_padding(float v, float h)` | `float v, float h` | — | 设置展开后内容区域的内边距 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IExpanderStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IExpanderStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IExpanderStyle, MyCustomStyle>();
```

## 交互与注意事项

支持 `IExpanderStyle` 自定义头部与内容区视觉样式。

<RelatedLinks :items="[
  { title: 'SettingsCard / SettingsExpander', description: 'WinUI 3 设置页专用折叠卡片', link: '/widgets/collections/settings-card' }
]" />
