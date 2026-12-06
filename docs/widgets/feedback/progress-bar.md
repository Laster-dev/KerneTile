# ProgressBar

<WidgetHeader category="弹窗与状态反馈" header="<ktui/widgets/progress_bar/progress_bar_logic.hpp>" render-node="RenderProgressBar" style-interface="IProgressBarStyle" since="v2.0 · v2.3 Pluggable" />

水平线性进度指示器，支持确定百分比进度（`0.0` ~ `1.0`）、不确定脉冲加载动画以及暂停/错误状态着色。

## 何时使用

- **推荐使用**：文件下载/编译构建进度、表单顶部加载细条。
- **替代方案**：紧凑按钮旁或居中圆形加载请使用 [ProgressRing](/widgets/feedback/progress-ring)。

## 基础示例

```cpp
ktui::State<float> ratio{0.68f};

ktui::ProgressBar(0.68f)
    .width(300.0f)
    .track_height(4.0f)
    .bind(&ktui::RenderProgressBar::set_value, ratio)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.value(...)` | `float` | `0.0f` | 当前数值或单选项对应的整数值 |
| `.indeterminate(...)` | `bool` | `false` | 是否开启不确定加载脉冲/旋转动画 |
| `.state(...)` | `ProgressBarState` | `ProgressBarState::Normal` | 当前状态枚举（如三态复选框或进度条状态） |
| `.track_height(...)` | `float` | `3.0f` | 滑动条或进度条轨道高度 |
| `.width(...)` | `float` | `180.0f` | 显式宽度（逻辑像素） |
| `.corner_radius(...)` | `float` | `-1.0f` | 统一圆角半径（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.inset_shadow(...)` | `bool` | `false` | 是否启用凹槽内阴影质感 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `ProgressBarState` | `Normal` / `Paused` / `Error` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IProgressBarStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IProgressBarStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IProgressBarStyle, MyCustomStyle>();
```

## 交互与注意事项

当 `.disabled(true)` 时立即停止不确定脉冲动画，避免无意义的后台帧重绘。

<RelatedLinks :items="[
  { title: 'ProgressRing', description: '解析 SDF 圆形加载指示器', link: '/widgets/feedback/progress-ring' }
]" />
