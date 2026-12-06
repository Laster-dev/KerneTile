# ContextMenuArea

<WidgetHeader category="菜单与工具栏" header="<ktui/widgets/menu_flyout/menu_flyout_logic.hpp>" render-node="RenderContextMenuArea" style-interface="IMenuFlyoutStyle" since="v2.0 · v2.3 Pluggable" />

为任意子控件或区域附加右键上下文菜单的包裹器；在触控屏或 Android 上自动响应 480ms 长按手势，并支持 `InWindow` 与 `OsWindow` 独立浮窗。

## 基础示例

```cpp
ktui::ContextMenuArea {
    ktui::Box { ktui::Text("在此区域右键或长按") }
        .theme_card(true)
        .padding(24.0f)
}
.items({
    ktui::MenuFlyoutItem("复制").shortcut("Ctrl+C").on_click([]() {}),
    ktui::MenuFlyoutItem("粘贴").shortcut("Ctrl+V").on_click([]() {})
})
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.items_builder(...)` | `Fn<std::vector<MenuFlyoutItem>()>` | 弹出时动态生成菜单项列表的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.items(...)` | `std::vector<MenuFlyoutItem>` | — | 下拉选项、菜单项或子卡片集合 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.popup_mode(...)` | `PopupPresentationMode` | `PopupPresentationMode::Auto` | 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口） |
| `.items(std::initializer_list<MenuFlyoutItem> list)` | `std::initializer_list<MenuFlyoutItem> list` | — | 设置子项/下拉选项/菜单项列表 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'MenuFlyout', description: '弹出菜单项、快捷键与级联子菜单详解', link: '/widgets/menus/menu-flyout' }
]" />
