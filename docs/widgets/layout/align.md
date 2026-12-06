# Align / Center

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderAlign" since="v2.0" />

单子项对齐容器；`Center` 是 `Align` 默认居中对齐的语义化简写。仅在父级 Tight 约束下扩展，不会撑爆有限列宽。

## 基础示例

```cpp
ktui::Center {
    ktui::ProgressRing().indeterminate(true)
}
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

### `Align`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.alignment(...)` | `Alignment` | `Alignment::center()` | 内部子内容对齐方式 |
| `.align(...)` | `Alignment` | `Alignment::center()` | 交叉轴对齐方式（align_items 的简写） |
| `.width_factor(...)` | `float` | `-1.0f` | 相对子控件宽度的缩放系数 |
| `.height_factor(...)` | `float` | `-1.0f` | 相对子控件高度的缩放系数 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |

### `Center`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.width_factor(...)` | `float` | — | 相对子控件宽度的缩放系数 |
| `.height_factor(...)` | `float` | — | 相对子控件高度的缩放系数 |
| `.child(...)` | `WidgetPtr` | — | 嵌套的单个子控件 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'ZStack / Positioned', description: '多图层叠加与绝对定位', link: '/widgets/layout/zstack' }
]" />
