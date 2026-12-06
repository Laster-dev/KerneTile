# ZStack / Positioned

<WidgetHeader category="布局与容器" header="<ktui/widgets/zstack/zstack_logic.hpp>" render-node="RenderZStack" since="v2.0" />

图层叠加容器，按声明顺序从底向上绘制子控件；配合 `Positioned` 可实现四边精确定位。

## 何时使用

- **推荐使用**：图片/头像右上角叠加状态角标（`InfoBadge`）。
- **推荐使用**：画布上方叠加半透明悬浮工具栏或加载遮罩。
- **替代方案**：需要弹出覆盖整个窗口的模态弹窗或右键菜单时，请使用 [ContentDialog](/widgets/feedback/content-dialog) 或 [Overlay 浮层](/guides/app/overlays-and-popups)。

## 基础示例

```cpp
ktui::ZStack {
    ktui::Box { ktui::Text("底层预览内容") }
        .theme_card(true)
        .size(280.0f, 140.0f)
        .alignment(ktui::Alignment::Center),
    ktui::Positioned {
        ktui::InfoBadge("NEW").severity(ktui::InfoBadgeSeverity::Success)
    }
    .top(10.0f)
    .right(10.0f)
}
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

### `ZStack`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.alignment(...)` | `Alignment` | `Alignment::top_left()` | 内部子内容对齐方式 |
| `.align(...)` | `Alignment` | `Alignment::top_left()` | 交叉轴对齐方式（align_items 的简写） |
| `.fit(...)` | `StackFit` | `StackFit::Loose` | 弹性或叠层容器的尺寸适配策略（Loose / Tight / Expand） |
| `.width(...)` | `float` | `-1.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `-1.0f` | 显式高度（逻辑像素） |
| `.children(...)` | `std::vector<WidgetPtr>` | `{}` | 子控件或子节点集合 |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float vertical, float horizontal)` | `float vertical, float horizontal` | — | 设置内边距（支持单值、双值及四边） |
| `.add(WidgetPtr child)` | `WidgetPtr child` | — | 追加子控件 |

### `Positioned`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.left(...)` | `std::optional<float>` | `std::nullopt` | 相对左边的绝对偏移距离（逻辑像素） |
| `.top(...)` | `std::optional<float>` | `std::nullopt` | 相对顶边的绝对偏移距离（逻辑像素） |
| `.right(...)` | `std::optional<float>` | `std::nullopt` | 相对右边的绝对偏移距离（逻辑像素） |
| `.bottom(...)` | `std::optional<float>` | `std::nullopt` | 相对底边的绝对偏移距离（逻辑像素） |
| `.width(...)` | `std::optional<float>` | `-1.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `std::optional<float>` | `-1.0f` | 显式高度（逻辑像素） |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |

<!-- @ktui-auto-api-end -->

## 交互与注意事项

`v2.1.0` 起已修正 `StackFit::Loose` 行为，仅按最大非定位子项紧凑包裹，不会误扩展到父级最大边界。

<RelatedLinks :items="[
  { title: 'InfoBadge 状态角标', description: '常与 ZStack 搭配做未读数与状态徽章', link: '/widgets/feedback/info-badge' },
  { title: '浮层与独立弹窗', description: '窗口级顶层 Overlay 与 OS Popup', link: '/guides/app/overlays-and-popups' }
]" />
