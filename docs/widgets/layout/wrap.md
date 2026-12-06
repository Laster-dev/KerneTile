# Wrap

<WidgetHeader category="布局与容器" header="<ktui/widgets/wrap/wrap_logic.hpp>" render-node="RenderWrap" since="v2.0" />

流式自动换行容器，当主轴剩余宽度不足以容纳下一个子控件时自动折至下一行（或下一列）。

## 何时使用

- **推荐使用**：标签云（Tag / Pill 列表）、多选筛选芯片组、窄屏自适应按钮组。
- **替代方案**：需要严格按列对齐成矩阵时，请使用 [Grid / ResponsiveGrid](/widgets/layout/grid)。

## 基础示例

```cpp
ktui::Wrap {
    ktui::Label("C++20").pill(true),
    ktui::Label("Fluent 2").pill(true),
    ktui::Label("WebGPU").pill(true),
    ktui::Label("Pure-GDI").pill(true),
    ktui::Label("Pluggable Styles").pill(true)
}
.spacing(8.0f)
.run_spacing(8.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.direction(...)` | `FlexDirection` | `FlexDirection::Row` | 流式布局排布方向（水平或垂直） |
| `.spacing(...)` | `float` | `6.0f` | 相邻子控件间距（逻辑像素） |
| `.run_spacing(...)` | `float` | `6.0f` | 流式换行后行与行之间的间距（逻辑像素） |
| `.alignment(...)` | `JustifyContent` | `JustifyContent::FlexStart` | 内部子内容对齐方式 |
| `.align(...)` | `JustifyContent` | `JustifyContent::FlexStart` | 交叉轴对齐方式（align_items 的简写） |
| `.cross_alignment(...)` | `AlignItems` | `AlignItems::Center` | 换行后交叉轴方向的对齐方式 |
| `.children(...)` | `std::vector<WidgetPtr>` | `{}` | 子控件或子节点集合 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float vertical, float horizontal)` | `float vertical, float horizontal` | — | 设置内边距（支持单值、双值及四边） |
| `.add(WidgetPtr child)` | `WidgetPtr child` | — | 追加子控件 |

<!-- @ktui-auto-api-end -->

## 交互与注意事项

非常适合用于工具栏或详情页中数量不固定的标签集合。

<RelatedLinks :items="[
  { title: 'Label 标签徽标', description: '配合 Wrap 构建药丸形标签云', link: '/widgets/text/label' },
  { title: 'Grid / ResponsiveGrid', description: '固定列宽或等分网格布局', link: '/widgets/layout/grid' }
]" />
