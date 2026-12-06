# MenuFlyout / ContextMenuArea

<WidgetHeader category="菜单与工具栏" header="<ktui/widgets/menu_flyout/menu_flyout_logic.hpp>" render-node="RenderMenuFlyout / RenderContextMenuArea" style-interface="IMenuFlyoutStyle" since="v2.0 · v2.3 Pluggable" />

上下文弹出菜单与右键菜单包裹器，支持快捷键文本、复选/单选分组、级联子菜单、自定义嵌入式 Widget 以及 `OsWindow` 独立浮窗。

## 何时使用

- **推荐使用**：为任意区域或列表项附加右键上下文菜单（移动端自动响应 480ms 长按手势）。
- **替代方案**：需要阻断操作并填写复杂表单时，请使用 [ContentDialog](/widgets/feedback/content-dialog)。

## 基础示例

```cpp
ktui::ContextMenuArea {
    ktui::Box { ktui::Text("在此区域右键或长按打开菜单") }
        .theme_card(true)
        .padding(24.0f)
}
.items({
    ktui::MenuFlyoutItem("复制").shortcut("Ctrl+C").on_click([]() {}),
    ktui::MenuFlyoutItem("导出为").sub_items({
        ktui::MenuFlyoutItem("PNG 图片"),
        ktui::MenuFlyoutItem("SVG 矢量")
    }),
    ktui::MenuFlyoutItem::separator(),
    ktui::MenuFlyoutItem("显示网格").is_checkable(true).checked(true).keep_open_on_click(true)
})
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `MenuFlyoutItem`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_click(...)` | `Fn<void()>` | 点击或键盘激活（Space/Enter）时触发的回调 |
| `.on_toggle(...)` | `Fn<void(bool)>` | 切换开关/复选状态时触发的回调 |

## 完整链式属性参考

### `MenuFlyoutItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.label(...)` | `std::string` | — | 旁侧说明标签文本 |
| `.shortcut(...)` | `std::string` | — | 右侧显示的快捷键提示文本 |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.svg(...)` | `std::string` | — | SVG 矢量图标路径或数据（svg_path 的简写） |
| `.is_separator(...)` | `bool` | — | 是否渲染为水平分割线 |
| `.is_checkable(...)` | `bool` | — | 是否允许勾选状态切换 |
| `.checkable(...)` | `bool` | — | 是否允许勾选（is_checkable 的简写） |
| `.checked(...)` | `bool` | — | 当前是否处于勾选/选中状态 |
| `.disabled(...)` | `bool` | — | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.is_radio(...)` | `bool` | — | 是否作为互斥单选菜单项 |
| `.radio(...)` | `bool` | — | 是否作为互斥单选菜单项（is_radio 的简写） |
| `.keep_open_on_click(...)` | `bool` | — | 点击菜单项后是否保持弹出菜单不关闭 |
| `.keep_open(...)` | `bool` | — | 点击后是否保持弹出菜单不关闭（keep_open_on_click 的简写） |
| `.sub_items(...)` | `std::vector<MenuFlyoutItem>` | — | 级联子菜单项列表 |
| `.trailing_widget(...)` | `WidgetPtr` | — | 菜单项右侧附加自定义控件 |
| `.trailing(...)` | `WidgetPtr` | — | 右侧附加自定义控件（trailing_widget 的简写） |
| `.custom_widget(...)` | `WidgetPtr` | — | 整行替换菜单项的自定义控件 |
| `.custom_height(...)` | `float` | — | 自定义菜单项行的固定高度（逻辑像素） |
| `.sub_items(std::initializer_list<MenuFlyoutItem> list)` | `std::initializer_list<MenuFlyoutItem> list` | — | 级联子菜单项列表 |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IMenuFlyoutStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IMenuFlyoutStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IMenuFlyoutStyle, MyCustomStyle>();
```

## 交互与注意事项

在触控设备上长按 480ms 自动弹出 `ContextMenuArea` 菜单。

<RelatedLinks :items="[
  { title: '浮层与独立弹窗', description: '了解 OsWindow 浮窗生命周期与模糊效果', link: '/guides/app/overlays-and-popups' },
  { title: 'DropDownButton / SplitButton', description: '按钮触发的下拉菜单', link: '/widgets/input/dropdown-button' }
]" />
