# Expanded

<WidgetHeader category="布局与容器" header="<ktui/widgets/layout_primitives/layout_primitives_logic.hpp>" render-node="RenderFlexible" since="v2.0" />

强制子控件按权重占满 `VStack` / `HStack` 主轴剩余空间的紧约束弹性包装器（等价于 `Flexible` 且 `fit = FlexFit::Tight`）。

## 何时使用

- **推荐使用**：让搜索框、编辑区或主内容面板自动撑满父容器剩余宽高。
- **替代方案**：不强制撑满、仅允许按需缩放时请使用 [Flexible](/widgets/layout/flexible)。

## 基础示例

```cpp
ktui::HStack {
    ktui::Text("路径："),
    ktui::Expanded {
        ktui::TextBox().placeholder("输入文件路径...")
    }.flex(1.0f),
    ktui::Button("浏览")
}
.align_items(ktui::AlignItems::Center)
.spacing(8.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.flex(...)` | `float` | — | 在主轴上分配剩余空间的弹性权重 |
| `.align_self(...)` | `std::optional<AlignItems>` | — | 覆盖父容器对齐设置，单独指定自身在交叉轴的对齐方式 |
| `.child(...)` | `WidgetPtr` | — | 嵌套的单个子控件 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'Flexible', description: '支持 Loose/Tight 与 shrink 的弹性容器', link: '/widgets/layout/flexible' },
  { title: 'Spacer', description: '纯空白弹性占位器', link: '/widgets/layout/spacer' }
]" />
