# Flexible

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderFlexible" since="v2.0" />

通用弹性包装器，可独立配置 `flex_grow`、`flex_shrink` 与 `FlexFit::Loose / Tight`。

## 基础示例

```cpp
ktui::HStack {
    ktui::Flexible {
        ktui::Text("长文件名可能会被适度压缩显示")
            .overflow(ktui::TextOverflow::Ellipsis)
    }.flex_shrink(1.0f).fit(ktui::FlexFit::Loose),
    ktui::Button("打开")
}
.spacing(8.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.flex_grow(...)` | `float` | `0.0f` | 主轴存在剩余空间时的放大权重 |
| `.flex(...)` | `float` | `0.0f` | 在主轴上分配剩余空间的弹性权重 |
| `.flex_shrink(...)` | `float` | `1.0f` | 主轴空间不足时的收缩权重 |
| `.fit(...)` | `FlexFit` | `FlexFit::Loose` | 弹性或叠层容器的尺寸适配策略（Loose / Tight / Expand） |
| `.align_self(...)` | `std::optional<AlignItems>` | `std::nullopt` | 覆盖父容器对齐设置，单独指定自身在交叉轴的对齐方式 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'Expanded', description: '强制占满剩余空间的快捷包装器', link: '/widgets/layout/expanded' },
  { title: 'Spacer', description: '纯空白弹性占位器', link: '/widgets/layout/spacer' }
]" />
