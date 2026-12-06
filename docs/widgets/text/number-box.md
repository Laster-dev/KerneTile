# NumberBox

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/number_box/number_box_logic.hpp>" render-node="RenderNumberBox" style-interface="INumberBoxStyle" since="v2.0 · v2.3 Pluggable" />

专业数值输入框，支持上下微调按钮、精度控制、取值钳制以及内置四则运算表达式求值（如输入 `(16 + 8) * 2` 自动计算为 `48`）。

## 何时使用

- **推荐使用**：尺寸、坐标、端口号、百分比、财务金额等需要精确键入或步进微调的数值场景。
- **替代方案**：更强调快速直观拖拽连续变化而非精确键入时，请使用 [Slider](/widgets/input/slider)。

## 基础示例

```cpp
ktui::State<double> font_size{14.0};

ktui::NumberBox(14.0)
    .header("正文字号 (px)")
    .minimum(8.0)
    .maximum(72.0)
    .small_change(0.5)
    .precision(1)
    .accepts_expression(true)
    .spin_button_placement(ktui::NumberBoxSpinButtonPlacement::Inline)
    .bind_two_way(font_size)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(double)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.value(...)` | `double` | `0.0` | 当前数值或单选项对应的整数值 |
| `.minimum(...)` | `double` | `-1e9` | 允许输入的最小数值 |
| `.maximum(...)` | `double` | `1e9` | 允许输入或滑动的最大数值 |
| `.small_change(...)` | `double` | `1.0` | 点击微调按钮或方向键的步进增量 |
| `.large_change(...)` | `double` | `10.0` | 翻页键（PageUp/PageDown）触发的大步进增量 |
| `.precision(...)` | `int` | `0` | 数值显示保留的小数位数 |
| `.accepts_expression(...)` | `bool` | `true` | 是否允许输入四则运算表达式并在确认时自动求值 |
| `.spin_button_placement(...)` | `NumberBoxSpinButtonPlacementMode` | `NumberBoxSpinButtonPlacementMode:...` | 数值输入框上下微调按钮布局模式 |
| `.placeholder(...)` | `std::string` | `FrameworkStrings::current().enter...` | 输入为空时显示的占位提示文本 |
| `.header(...)` | `std::string` | `""` | 控件上方的标题文案或头部自定义控件 |
| `.width(...)` | `float` | `180.0f` | 显式宽度（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.smooth_caret(...)` | `bool` | `true` | 是否启用二阶弹簧平滑移动输入光标 |
| `.range(double min_val, double max_val)` | `double min_val, double max_val` | — | 同时设置最小值、最大值与步长 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `NumberBoxSpinButtonPlacementMode` | `Inline` / `Compact` / `Hidden` |
| `NumberBoxSpinPart` | `None` / `Up` / `Down` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `INumberBoxStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::INumberBoxStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::INumberBoxStyle, MyCustomStyle>();
```

## 交互与注意事项

聚焦状态下支持键盘上下方向键与鼠标滚轮快速增减数值。

<RelatedLinks :items="[
  { title: 'Slider', description: '连续数值滑动条', link: '/widgets/input/slider' },
  { title: 'TextBox', description: '常规文本输入框', link: '/widgets/text/textbox' }
]" />
