# Spacer

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderSpacer" since="v2.0" />

用于 `VStack` 或 `HStack` 中的纯空白弹性占位器，自动吸收主轴剩余空间。

## 基础示例

```cpp
ktui::HStack {
    ktui::Text("左侧标题"),
    ktui::Spacer(),
    ktui::Button("右侧按钮")
}
.align_items(ktui::AlignItems::Center)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.flex(...)` | `float` | `1.0f` | 在主轴上分配剩余空间的弹性权重 |
| `.min_length(...)` | `float` | `0.0f` | 空白占位器或分割线的最小长度 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'Expanded', description: '让子控件占满剩余空间', link: '/widgets/layout/expanded' }
]" />
