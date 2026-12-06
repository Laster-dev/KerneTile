# Chart

<WidgetHeader category="媒体与图表" header="<ktui/widgets/chart/chart_logic.hpp>" render-node="RenderChart" style-interface="IChartStyle" since="v1.6 · v2.3 Pluggable" />

内置 5 种可视化模式的数据图表控件：折线图（`Line`）、柱状图（`Bar`）、饼图（`Pie`）、环形图（`Donut`）与实时波形图（`Waveform`）。

## 何时使用

- **推荐使用**：性能监控曲线、统计报表柱状图、占比环形图与高频实时采样示波器。
- **替代方案**：非标准图表或完全自由交互绘图请使用 [Canvas](/widgets/media/canvas)。

## 基础示例

```cpp
ktui::Chart()
    .type(ktui::ChartType::Donut)
    .title("内存分布")
    .slices({
        {"字形图集", 3.2f, ktui::Color{0.0f, 0.55f, 0.95f, 1.0f}},
        {"渲染缓冲", 2.8f, ktui::Color{0.18f, 0.80f, 0.45f, 1.0f}},
        {"逻辑树",   2.2f, ktui::Color{0.95f, 0.65f, 0.15f, 1.0f}}
    })
    .width(340.0f)
    .height(220.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_tick(...)` | `std::function<void(RenderChart&, float)>` | 实时图表每帧采样更新回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.type(...)` | `ChartType` | `ChartType::Line` | 图表类型或控件子类型枚举 |
| `.title(...)` | `std::string` | `{}` | 主标题文案 |
| `.x_labels(...)` | `std::vector<std::string>` | `{}` | 图表 X 轴分类刻度标签列表 |
| `.series(...)` | `std::vector<ChartSeries>` | `{}` | 折线图/柱状图的数据序列集合 |
| `.slices(...)` | `std::vector<ChartSlice>` | `{}` | 饼图/环形图扇区数据列表 |
| `.width(...)` | `float` | `-1.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `240.0f` | 显式高度（逻辑像素） |
| `.show_grid(...)` | `bool` | `true` | 是否在图表背景绘制参考网格线 |
| `.show_legend(...)` | `bool` | `true` | 是否显示图表图例 |
| `.show_tooltip(...)` | `bool` | `true` | 鼠标悬停图表数据点时是否显示数值气泡 |
| `.show_points(...)` | `bool` | `false` | 折线图是否在数据点处绘制圆点标记 |
| `.y_min(...)` | `float` | `0.0f` | 图表 Y 轴手动下限 |
| `.y_max(...)` | `float` | `0.0f` | 图表 Y 轴手动上限 |
| `.donut_ratio(...)` | `float` | `0.56f` | 环形图内径镂空比例（0.0 ~ 1.0） |
| `.live(...)` | `bool` | `true` | 是否启用实时波形连续滚动刷新 |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.y_range(float min_val, float max_val)` | `float min_val, float max_val` | — | 设置图表 Y 轴显示上下限 |
| `.x_labels(std::initializer_list<std::string> list)` | `std::initializer_list<std::string> list` | — | 设置图表 X 轴刻度标签 |
| `.series(std::initializer_list<ChartSeries> list)` | `std::initializer_list<ChartSeries> list` | — | 设置图表数据序列集合 |
| `.slices(std::initializer_list<ChartSlice> list)` | `std::initializer_list<ChartSlice> list` | — | 设置饼图/环形图扇区数据 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `ChartType` | `Line` / `Waveform` / `Bar` / `Pie` / `Donut` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IChartStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IChartStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IChartStyle, MyCustomStyle>();
```

## 交互与注意事项

`v2.1.0` 起饼图/环形图全面升级为解析欧氏扇环 SDF 离屏合成 + 原地图集槽位更新，悬停弹出与形变零锯齿、零频闪。

<RelatedLinks :items="[
  { title: 'Canvas 自由画布', description: '高度定制化 2D 可视化绘图', link: '/widgets/media/canvas' }
]" />
