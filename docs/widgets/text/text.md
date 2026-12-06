# Text

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/text/text_logic.hpp>" render-node="RenderText" style-interface="ITextStyle" since="v2.0 · v2.3 Pluggable" />

极致轻量的静态/高频动态文本显示控件，支持线性空间亚像素字体、彩色 Emoji、UAX #14 按词折行与等宽数字（`tabular_nums`）。

## 何时使用

- **推荐使用**：标题、表单标签、实时刷新的帧率/价格/计时器读数（开启 `.tabular_nums(true)` 防止数字抖动）。
- **替代方案**：需要用户鼠标拖拽选中文字或 `Ctrl+C` / 右键复制时，请使用 [TextBlock](/widgets/text/text-block)。

## 基础示例

```cpp
ktui::Text("120.0 FPS")
    .font_size(28.0f)
    .font_weight(ktui::FontWeight::Bold)
    .tabular_nums(true)
    .overflow(ktui::TextOverflow::Ellipsis)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.font_size(...)` | `float` | `13.0f` | 文本字号（逻辑像素） |
| `.color(...)` | `Color` | `0.0f, 0.0f, 0.0f, -1.0f` | 前景色 / 文本或分割线颜色 |
| `.font_weight(...)` | `FontWeight` | `FontWeight::Regular` | 字体粗细字重 |
| `.overflow(...)` | `TextOverflow` | `TextOverflow::Ellipsis` | 文本超出边界时的处理方式（Clip / Ellipsis / Wrap） |
| `.tabular_nums(...)` | `bool` | `false` | 是否启用等宽数字（防止实时刷新数字左右抖动） |
| `.font_family(...)` | `std::string` | `""` | 自定义字体族名称 |
| `.role(...)` | `TextRole` | `TextRole::Primary` | 文本语义排版角色（Title / Body / Caption 等） |
| `.max_lines(...)` | `uint32_t` | `0` | 文本最大显示行数（超出按 overflow 裁切） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `TextOverflow` | `Clip` / `Ellipsis` / `Wrap` |
| `TextRole` | `Primary` / `Secondary` / `Muted` / `Accent` / `Title` / `Subtitle` / `Caption` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ITextStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ITextStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ITextStyle, MyCustomStyle>();
```

## 交互与注意事项

中文自动支持避头尾标点排版，英文自动按 UAX #14 词边界折行。

<RelatedLinks :items="[
  { title: 'TextBlock 可选中文本', description: '支持选区、Ctrl+C 与右键复制菜单', link: '/widgets/text/text-block' },
  { title: 'Label 语义标签', description: '带药丸底色、图标与必填星号的标签', link: '/widgets/text/label' }
]" />
