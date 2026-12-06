# Slider

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/slider/slider_logic.hpp>" render-node="RenderSlider" style-interface="ISliderStyle" since="v2.0 · v2.3 Pluggable" />

连续或步进数值滑动条，支持水平/垂直方向、刻度线显示以及双滑块区间选择模式（`range_mode`）。

## 何时使用

- **推荐使用**：音量、缩放比例、透明度、阈值区间等需要直观拖拽调整且即时反馈的连续数值。
- **替代方案**：需要输入精确小数或四则表达式时，请使用 [NumberBox](/widgets/text/number-box)。

## 基础示例

```cpp
ktui::State<float> opacity{0.85f};

ktui::Slider(0.85f)
    .min(0.0f)
    .max(1.0f)
    .step(0.05f)
    .width(240.0f)
    .show_ticks(true)
    .tick_frequency(0.25f)
    .bind_two_way(opacity)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(float)>` | 值或选中状态发生变化时触发的回调 |
| `.on_change_end(...)` | `Fn<void(float)>` | 拖拽或交互结束释放时触发的回调 |
| `.on_range_changed(...)` | `Fn<void(float, float)>` | 双滑块区间起止值变化时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.value(...)` | `float` | `0.0f` | 当前数值或单选项对应的整数值 |
| `.min_value(...)` | `float` | `0.0f` | 允许滑动的最小数值 |
| `.max_value(...)` | `float` | `100.0f` | 数值上限或角标溢出显示阈值（如 99+） |
| `.step(...)` | `float` | `0.0f` | 数值量化步长（0 表示连续无极调节） |
| `.track_height(...)` | `float` | `4.0f` | 滑动条或进度条轨道高度 |
| `.thumb_radius(...)` | `float` | `10.0f` | 滑动条拖拽圆钮半径 |
| `.width(...)` | `float` | `180.0f` | 显式宽度（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.orientation(...)` | `SliderOrientation` | `SliderOrientation::Horizontal` | 控件排列或滑动条方向（水平 / 垂直） |
| `.height(...)` | `float` | `32.0f` | 显式高度（逻辑像素） |
| `.tick_frequency(...)` | `float` | `0.0f` | 刻度线绘制间隔步长 |
| `.show_ticks(...)` | `bool` | `false` | 滑动条是否显示刻度线 |
| `.range_mode(...)` | `bool` | `false` | 是否启用双滑块区间选择模式 |
| `.range_start(...)` | `float` | `20.0f` | 双滑块区间模式的起始值 |
| `.range_end(...)` | `float` | `80.0f` | 双滑块区间模式的结束值 |
| `.inset_shadow(...)` | `bool` | `false` | 是否启用凹槽内阴影质感 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.range(float min_val, float max_val)` | `float min_val, float max_val` | — | 同时设置最小值、最大值与步长 |
| `.range_values(float start_val, float end_val)` | `float start_val, float end_val` | — | 同时设置双滑块区间的起止值 |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `SliderOrientation` | `Horizontal` / `Vertical` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ISliderStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ISliderStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ISliderStyle, MyCustomStyle>();
```

## 交互与注意事项

若使用单向 `.bind(...)` 绑定 `set_value(float, bool animate = true)`，请注意其含默认参数，应使用 Lambda Applier 或直接用 `.bind_two_way(state)`。

<RelatedLinks :items="[
  { title: 'NumberBox', description: '支持精确微调与表达式求值的数值框', link: '/widgets/text/number-box' },
  { title: '单向与双向绑定', description: '了解带默认参数 Setter 的绑定方式', link: '/guides/state/bindings' }
]" />
