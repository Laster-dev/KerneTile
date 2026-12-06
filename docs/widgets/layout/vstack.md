# VStack

<WidgetHeader category="布局与容器" header="<ktui/widgets/vstack/vstack_logic.hpp>" render-node="RenderVStack" since="v2.0" />

垂直弹性线性布局容器，沿从上到下（或 `.reverse(true)` 反转）的主轴依次排布子控件。

## 何时使用

- **推荐使用**：表单分组、页面纵向流、卡片内部垂直堆叠。
- **替代方案**：水平排布请使用 [HStack](/widgets/layout/hstack)；二维网格请使用 [Grid](/widgets/layout/grid)。

## 基础示例

```cpp
ktui::VStack {
    ktui::Text("账户信息").font_size(18.0f).font_weight(ktui::FontWeight::SemiBold),
    ktui::TextBox().placeholder("用户名"),
    ktui::PasswordBox().placeholder("密码")
}
.spacing(12.0f)
.padding(20.0f)
.align_items(ktui::AlignItems::Stretch)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.justify(...)` | `JustifyContent` | `JustifyContent::FlexStart` | 主轴方向子控件的分布对齐方式 |
| `.align(...)` | `AlignItems` | `AlignItems::Stretch` | 交叉轴对齐方式（align_items 的简写） |
| `.align_items(...)` | `AlignItems` | `AlignItems::Stretch` | 子控件在交叉轴上的对齐方式 |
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
  { title: 'HStack', description: '水平弹性线性布局容器', link: '/widgets/layout/hstack' },
  { title: 'Expanded', description: '占满主轴剩余空间', link: '/widgets/layout/expanded' },
  { title: '约束传递布局协议', description: '理解 BoxConstraints 测量模型', link: '/guides/layout/constraints' }
]" />
