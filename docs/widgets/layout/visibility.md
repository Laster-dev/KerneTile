# Visibility

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderVisibility" since="v2.0" />

控制子控件可见性，并可通过 `.maintain_size(true)` 在隐藏时保留原有布局占位空间。

## 基础示例

```cpp
ktui::State<bool> show_tip{true};

ktui::Visibility {
    ktui::Text("仅在提示开启时显示")
}
.maintain_size(false)
.bind(&ktui::RenderVisibility::set_visible, show_tip)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.visible(...)` | `bool` | `true` | 当前是否可见 |
| `.maintain_size(...)` | `bool` | `false` | 隐藏控件时是否保留原有布局占位空间 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: '单向与双向绑定', description: '通过 State 驱动组件显隐', link: '/guides/state/bindings' }
]" />
