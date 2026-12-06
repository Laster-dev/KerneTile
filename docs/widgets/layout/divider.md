# Divider

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderDivider" since="v2.0" />

水平或垂直细分割线，支持自定义缩进（`indent` / `end_indent`）、粗细与颜色。

## 基础示例

```cpp
ktui::VStack {
    ktui::Text("上方分组"),
    ktui::Divider().indent(8.0f).end_indent(8.0f),
    ktui::Text("下方分组")
}.spacing(10.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.vertical(...)` | `bool` | `false` | 是否切换为垂直方向布局 |
| `.thickness(...)` | `float` | `1.0f` | 分割线线条粗细（逻辑像素） |
| `.length(...)` | `float` | `-1.0f` | 分割线长度或最小占位长度 |
| `.indent(...)` | `float` | `0.0f` | 分割线起始端缩进距离（逻辑像素） |
| `.end_indent(...)` | `float` | `0.0f` | 分割线末端缩进距离（逻辑像素） |
| `.color(...)` | `std::optional<Color>` | `std::nullopt` | 前景色 / 文本或分割线颜色 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'VStack', description: '垂直线性容器', link: '/widgets/layout/vstack' }
]" />
