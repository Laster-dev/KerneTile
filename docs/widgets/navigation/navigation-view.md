# NavigationView

<WidgetHeader category="导航与标签" header="<ktui/widgets/navigation_view/navigation_view_logic.hpp>" render-node="RenderNavigationView" style-interface="INavigationViewStyle" since="v2.0 · v2.3 Pluggable" />

WinUI 3 标准应用主导航容器，支持左侧/顶部导航、多级子菜单、内置搜索框、返回栈、`"__settings__"` 设置入口，并在窄屏（Android/小窗口）自动折叠为抽屉。

## 何时使用

- **推荐使用**：绝大多数多页面桌面、Web 与 Android 应用的顶层主框架。
- **替代方案**：页面内部的局部顶栏切换请使用 [Pivot](/widgets/navigation/pivot)；多文档可关闭标签请使用 [TabView](/widgets/navigation/tab-view)。

## 基础示例

```cpp
ktui::State<std::string> current_id{"home"};

ktui::NavigationView()
    .pane_title("KerneTile")
    .pane_display_mode(ktui::NavigationPaneDisplayMode::Auto)
    .is_back_button_visible(true)
    .is_settings_visible(true)
    .menu_items({
        ktui::NavigationViewItem("home", "主页", ktui::NavigationIcon::Home),
        ktui::NavigationViewItem::separator(),
        ktui::NavigationViewItem("controls", "控件", ktui::NavigationIcon::Controls)
    })
    .page_builder([](const std::string& id) -> ktui::WidgetPtr {
        return ktui::Center { ktui::Text("当前页面：" + id) };
    })
    .bind_two_way(current_id)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `NavigationView`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.page_builder(...)` | `Fn<WidgetPtr(const std::string&)>` | 根据当前导航菜单 ID 构建对应页面的回调 |
| `.on_change(...)` | `Fn<void(const std::string&)>` | 值或选中状态发生变化时触发的回调 |
| `.on_back_requested(...)` | `Fn<void()>` | 点击导航栏返回按钮时触发的回调 |
| `.on_pane_toggled(...)` | `Fn<void(bool)>` | 导航侧栏展开/收起时触发的回调 |

### `NavigationViewItem`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.icon_painter(...)` | `Fn<void(PaintContext&, Rect, Color)>` | 自定义矢量图标绘制回调 |

## 完整链式属性参考

### `NavigationView`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.menu_items(...)` | `std::vector<NavigationViewItem>` | — | 主导航菜单项列表 |
| `.footer_items(...)` | `std::vector<NavigationViewItem>` | — | 固定在导航栏底部的菜单项列表 |
| `.selected_id(...)` | `std::string` | `""` | 当前选中项的唯一字符串 ID |
| `.pane_title(...)` | `std::string` | `""` | 导航侧栏顶部标题 |
| `.header(...)` | `std::string` | `""` | 控件上方的标题文案或头部自定义控件 |
| `.pane_display_mode(...)` | `NavigationPaneDisplayMode` | `NavigationPaneDisplayMode::Auto` | 导航侧栏自适应/固定显示模式 |
| `.is_pane_open(...)` | `bool` | `true` | 导航侧栏当前是否展开 |
| `.is_pane_toggle_button_visible(...)` | `bool` | `true` | 是否显示汉堡菜单展开/折叠按钮 |
| `.is_back_button_visible(...)` | `bool` | `true` | 是否显示左上角导航返回按钮 |
| `.is_back_enabled(...)` | `bool` | `false` | 返回按钮当前是否可点击 |
| `.is_settings_visible(...)` | `bool` | `true` | 是否在导航栏底部显示内置「设置」入口（ID: __settings__） |
| `.is_search_box_visible(...)` | `bool` | `false` | 是否在导航栏顶部显示内置菜单搜索框 |
| `.search_placeholder(...)` | `std::string` | `FrameworkStrings::current().nav_s...` | 侧栏内置搜索框占位提示文本 |
| `.settings_label(...)` | `std::string` | `FrameworkStrings::current().nav_s...` | 内置「设置」导航项显示文案 |
| `.open_pane_length(...)` | `float` | `240.0f` | 导航侧栏完全展开时的宽度（逻辑像素） |
| `.compact_pane_length(...)` | `float` | `48.0f` | 紧凑折叠态下导航栏宽度 |
| `.compact_mode_threshold_width(...)` | `float` | `641.0f` | 自动切换为紧凑图标导航栏的窗口宽度阈值 |
| `.expanded_mode_threshold_width(...)` | `float` | `900.0f` | 自动展开完整侧边导航栏的窗口宽度阈值 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.popup_mode(...)` | `PopupPresentationMode` | `PopupPresentationMode::Auto` | 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口） |
| `.menu_items(std::initializer_list<NavigationViewItem> list)` | `std::initializer_list<NavigationViewItem> list` | — | 设置主导航菜单项列表 |
| `.footer_items(std::initializer_list<NavigationViewItem> list)` | `std::initializer_list<NavigationViewItem> list` | — | 设置导航栏底部固定菜单项列表 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

### `NavigationViewItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.id(...)` | `std::string` | — | 唯一字符串标识符 |
| `.label(...)` | `std::string` | — | 旁侧说明标签文本 |
| `.kind(...)` | `NavigationItemKind` | — | 导航项类型（普通项 / 分组标题 / 分割线） |
| `.icon(...)` | `NavigationIcon` | — | 图标字符或图标标识 |
| `.badge(...)` | `std::string` | — | 导航项右侧显示的数字或状态徽章 |
| `.disabled(...)` | `bool` | — | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.expanded(...)` | `bool` | — | 当前是否处于展开状态 |
| `.children(...)` | `std::vector<NavigationViewItem>` | — | 子控件或子节点集合 |
| `.children(std::initializer_list<NavigationViewItem> list)` | `std::initializer_list<NavigationViewItem> list` | — | 子控件或子节点集合 |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `NavigationPaneDisplayMode` | `Auto` / `Left` / `LeftCompact` / `LeftMinimal` / `Top` |
| `NavigationItemKind` | `Item` / `Header` / `Separator` |
| `NavigationIcon` | `None` / `Home` / `Controls` / `Inputs` / `Progress` / `ComboBox` / `Layout` / `Palette` / `Settings` / `Info` / `Star` / `Search` / `Folder` / `Code` / `Sparkles` / `BasicInput` / `Collections` / `DateTime` / `Dialogs` / `LayoutPanel` / `Media` / `MenusToolbars` / `Motion` / `Navigation` / `Scrolling` / `System` / `Text` / `Windowing` |
| `NavigationChromeButton` | `None` / `Back` / `Toggle` |
| `NavKbdTargetKind` | `ChromeBack` / `ChromeToggle` / `MainRow` / `FooterRow` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `INavigationViewStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::INavigationViewStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::INavigationViewStyle, MyCustomStyle>();
```

## 交互与注意事项

在 `RenderNavigationView` 上调用 `hit_test_sidebar_row(local_pos, &is_footer)`，可以用控件局部坐标查询侧栏行。返回值是主菜单或底部菜单展开后的行索引，`is_footer` 表示命中底部菜单。未命中或使用顶部导航时返回 `-1`，并将 `is_footer` 置为 `false`。只想在侧栏空白处弹出菜单时，可继续使用 `is_sidebar_blank_point(local_pos)`，它还会排除搜索框、导航按钮和内容区。

`v2.1.0` 起点击鼠标聚焦侧栏项不会把已滚动的导航菜单跳回顶部（仅键盘导航触发自动滚动至可视区）。

<RelatedLinks :items="[
  { title: '创建第一个完整应用', description: '查看带 __settings__ 页面的完整 NavigationView 模板', link: '/get-started/first-app' },
  { title: 'Pivot 无边框页签', description: '页面内部次级内容切换', link: '/widgets/navigation/pivot' }
]" />
