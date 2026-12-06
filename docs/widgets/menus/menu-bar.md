# MenuBar

<WidgetHeader category="菜单与工具栏" header="<ktui/widgets/menu_bar/menu_bar_logic.hpp>" render-node="RenderMenuBar" style-interface="IMenuBarStyle" since="v2.0 · v2.3 Pluggable" />

经典桌面应用顶部菜单栏（文件 / 编辑 / 视图 / 帮助），支持鼠标掠过自动切换展开菜单与级联子菜单。

## 何时使用

- **推荐使用**：编辑器、IDE、专业创作工具等命令数量多、需要按菜单树分类组织的桌面应用。
- **替代方案**：只需展示少量高频图标按钮时，请使用 [CommandBar](/widgets/menus/command-bar)。

## 基础示例

```cpp
ktui::MenuBar {
    ktui::MenuBarItem("文件").items({
        ktui::MenuFlyoutItem("新建").shortcut("Ctrl+N").on_click([]() {}),
        ktui::MenuFlyoutItem("打开...").shortcut("Ctrl+O").on_click([]() {}),
        ktui::MenuFlyoutItem::separator(),
        ktui::MenuFlyoutItem("退出").shortcut("Alt+F4").on_click([]() {})
    }),
    ktui::MenuBarItem("视图").items({
        ktui::MenuFlyoutItem("显示侧边栏").is_checkable(true).checked(true)
    })
}
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `MenuBarItem`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.items_builder(...)` | `Fn<std::vector<MenuFlyoutItem>()>` | 弹出时动态生成菜单项列表的回调 |

## 完整链式属性参考

### `MenuBar`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.items(...)` | `std::vector<MenuBarItem>` | `{}` | 下拉选项、菜单项或子卡片集合 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.items(std::initializer_list<MenuBarItem> list)` | `std::initializer_list<MenuBarItem> list` | — | 设置子项/下拉选项/菜单项列表 |

### `MenuBarItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.title(...)` | `std::string` | — | 主标题文案 |
| `.items(...)` | `std::vector<MenuFlyoutItem>` | `{}` | 下拉选项、菜单项或子卡片集合 |
| `.disabled(...)` | `bool` | — | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.items(std::initializer_list<MenuFlyoutItem> list)` | `std::initializer_list<MenuFlyoutItem> list` | — | 设置子项/下拉选项/菜单项列表 |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IMenuBarStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IMenuBarStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IMenuBarStyle, MyCustomStyle>();
```

## 交互与注意事项

每个 `MenuBarItem` 的下拉列表均复用 `MenuFlyoutItem`，支持快捷键提示、复选/单选与多级子菜单。

<RelatedLinks :items="[
  { title: 'MenuFlyout / ContextMenuArea', description: '右键与下拉弹出菜单', link: '/widgets/menus/menu-flyout' },
  { title: 'CommandBar', description: '自适应溢出操作工具栏', link: '/widgets/menus/command-bar' }
]" />
