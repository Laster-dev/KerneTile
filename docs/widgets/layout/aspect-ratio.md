# AspectRatio

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderAspectRatio" since="v2.0" />

强制子控件保持固定宽高比（`width / height`）的布局包装器，常用于视频封面、画布预览与 16:9 容器。

## 基础示例

```cpp
ktui::AspectRatio {
    ktui::Box { ktui::Center { ktui::Text("16:9 预览区") } }.theme_card(true)
}.ratio(16.0f / 9.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.ratio(...)` | `float` | `16.0f / 9.0f` | 分屏比例或固定宽高比（width / height） |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'Image', description: '原生位图与动图控件', link: '/widgets/media/image' }
]" />
