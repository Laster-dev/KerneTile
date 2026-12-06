# HStack

<WidgetHeader category="布局与容器" header="<ktui/widgets/hstack/hstack_logic.hpp>" render-node="RenderHStack" since="v2.0" />

水平弹性线性布局容器，沿从左到右（或 `.reverse(true)` 反转）的主轴依次排布子控件。

## 何时使用

- **推荐使用**：标题栏、工具栏按钮组、表单左右对照行。
- **替代方案**：超出宽度需要自动折行时，请使用 [Wrap](/widgets/layout/wrap)。

## 基础示例

```cpp
ktui::HStack {
    ktui::Text("状态").font_weight(ktui::FontWeight::SemiBold),
    ktui::Spacer(),
    ktui::Button("取消").variant(ktui::ButtonVariant::Standard),
    ktui::Button("确定").variant(ktui::ButtonVariant::Accent)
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
| `.justify(...)` | `JustifyContent` | `JustifyContent::FlexStart` | 主轴方向子控件的分布对齐方式 |
| `.align(...)` | `AlignItems` | `AlignItems::Center` | 交叉轴对齐方式（align_items 的简写） |
| `.align_items(...)` | `AlignItems` | `AlignItems::Center` | 子控件在交叉轴上的对齐方式 |
| `.spacing(...)` | `float` | `6.0f` | 相邻子控件间距（逻辑像素） |
| `.reverse(...)` | `bool` | `false` | 是否反转线性容器内子控件的排列顺序 |
| `.children(...)` | `std::vector<WidgetPtr>` | `{}` | 子控件或子节点集合 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float vertical, float horizontal)` | `float vertical, float horizontal` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float top, float right, float bottom, float left)` | `float top, float right, float bottom, float left` | — | 设置内边距（支持单值、双值及四边） |
| `.add(WidgetPtr child)` | `WidgetPtr child` | — | 追加子控件 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'VStack', description: '垂直弹性线性布局容器', link: '/widgets/layout/vstack' },
  { title: 'Spacer', description: '弹性空白占位器', link: '/widgets/layout/spacer' }
]" />
