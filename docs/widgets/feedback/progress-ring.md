# ProgressRing

<WidgetHeader category="弹窗与状态反馈" header="<ktui/widgets/progress_ring/progress_ring_logic.hpp>" render-node="RenderProgressRing" style-interface="IProgressRingStyle" since="v2.0 · v2.3 Pluggable" />

环形进度与加载指示器，基于精确解析圆形 `sdArc` SDF 同心离屏合成，在任何缩放倍率下边缘光滑无锯齿。

## 何时使用

- **推荐使用**：局部加载占位、紧凑状态栏同步指示、环形百分比仪表。
- **替代方案**：需要跨栏展示长条进度时请使用 [ProgressBar](/widgets/feedback/progress-bar)。

## 基础示例

```cpp
ktui::HStack {
    ktui::ProgressRing().indeterminate(true).size(32.0f),
    ktui::ProgressRing(0.72f).size(36.0f).stroke_width(3.5f).show_track(true)
}
.spacing(16.0f)
.align_items(ktui::AlignItems::Center)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.value(...)` | `float` | `0.0f` | 当前数值或单选项对应的整数值 |
| `.indeterminate(...)` | `bool` | `true` | 是否开启不确定加载脉冲/旋转动画 |
| `.size(...)` | `float` | `32.0f` | 预设尺寸规格或控件宽高 |
| `.stroke_width(...)` | `float` | `-1.0f` | SVG 路径或环形弧线描边宽度 |
| `.show_track(...)` | `bool` | `false` | 环形进度条是否显示底层背景圆轨 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IProgressRingStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IProgressRingStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IProgressRingStyle, MyCustomStyle>();
```

## 交互与注意事项

`v2.1.0` 起已彻底重构为解析 `sdArc` SDF 渲染，消除传统多边形分段圆环的锯齿与底轨径向错位。

<RelatedLinks :items="[
  { title: 'ProgressBar', description: '水平线性进度条', link: '/widgets/feedback/progress-bar' }
]" />
