# CommandBar

<WidgetHeader category="菜单与工具栏" header="<ktui/widgets/command_bar/command_bar_logic.hpp>" render-node="RenderCommandBar" style-interface="ICommandBarStyle" since="v2.0 · v2.3 Pluggable" />

WinUI 3 自适应图标操作工具栏，空间不足时自动将尾部主命令折叠进右侧 `...` 溢出菜单。

## 何时使用

- **推荐使用**：列表/表格/画布上方的紧凑操作栏（新建、刷新、排序、删除、分享等）。
- **替代方案**：完整传统多级菜单结构请使用 [MenuBar](/widgets/menus/menu-bar)。

## 基础示例

```cpp
ktui::CommandBar {
    ktui::CommandBarItem("新建").shortcut("Ctrl+N").on_click([]() {}),
    ktui::CommandBarItem("刷新").shortcut("F5").on_click([]() {}),
    ktui::CommandBarItem::separator(),
    ktui::CommandBarItem("自动换行").is_toggle(true).checked(true)
}
.secondary_commands({
    ktui::CommandBarItem("导出全部日志").on_click([]() {})
})
.label_position(ktui::CommandBarLabelPosition::Right)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `CommandBarItem`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_click(...)` | `Fn<void()>` | 点击或键盘激活（Space/Enter）时触发的回调 |
| `.on_toggle(...)` | `Fn<void(bool)>` | 切换开关/复选状态时触发的回调 |

## 完整链式属性参考

### `CommandBar`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.content(...)` | `std::string` | `""` | 主体文本内容或自定义内容 |
| `.primary_commands(...)` | `std::vector<CommandBarItem>` | — | 工具栏主操作命令列表 |
| `.secondary_commands(...)` | `std::vector<CommandBarItem>` | — | 收纳在溢出菜单（...）中的次要命令列表 |
| `.default_label_position(...)` | `CommandBarDefaultLabelPosition` | `CommandBarDefaultLabelPosition::R...` | 命令栏按钮默认标签显示位置 |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.primary_commands(std::initializer_list<CommandBarItem> list)` | `std::initializer_list<CommandBarItem> list` | — | 设置命令栏主操作按钮列表 |
| `.secondary_commands(std::initializer_list<CommandBarItem> list)` | `std::initializer_list<CommandBarItem> list` | — | 设置收纳在溢出菜单中的次要命令 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

### `CommandBarItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.label(...)` | `std::string` | — | 旁侧说明标签文本 |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.svg(...)` | `std::string` | — | SVG 矢量图标路径或数据（svg_path 的简写） |
| `.shortcut(...)` | `std::string` | — | 右侧显示的快捷键提示文本 |
| `.is_separator(...)` | `bool` | — | 是否渲染为水平分割线 |
| `.is_toggle(...)` | `bool` | — | 是否作为可切换选中状态的按钮 |
| `.toggle(...)` | `bool` | — | 是否作为可切换选中状态的按钮（is_toggle 的简写） |
| `.checked(...)` | `bool` | — | 当前是否处于勾选/选中状态 |
| `.disabled(...)` | `bool` | — | 是否禁用控件（禁用后不响应输入并降低对比度） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `CommandBarDefaultLabelPosition` | `Right` / `Bottom` / `Collapsed` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ICommandBarStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ICommandBarStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ICommandBarStyle, MyCustomStyle>();
```

## 交互与注意事项

窗口缩窄时自动隐藏超出宽度的主命令并无缝移入溢出菜单，无需手动编写响应式断点。

<RelatedLinks :items="[
  { title: 'MenuBar', description: '传统顶部下拉菜单栏', link: '/widgets/menus/menu-bar' },
  { title: 'Button / ToggleButton', description: '独立操作按钮', link: '/widgets/input/button' }
]" />
