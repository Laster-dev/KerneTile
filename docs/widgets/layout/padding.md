# Padding

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderPadding" since="v2.0" />

纯内边距留白容器，无任何背景或边框绘制开销。

## 基础示例

```cpp
ktui::Padding {
    ktui::Text("四周留白 16px")
}.padding(16.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.insets(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置四边内边距（padding 的别名） |
| `.insets(float all)` | `float all` | — | 设置四边内边距（padding 的别名） |
| `.insets(float v, float h)` | `float v, float h` | — | 设置四边内边距（padding 的别名） |
| `.insets(float t, float r, float b, float l)` | `float t, float r, float b, float l` | — | 设置四边内边距（padding 的别名） |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'Box', description: '需要背景色、圆角或边框时的视觉容器', link: '/widgets/layout/box' }
]" />
