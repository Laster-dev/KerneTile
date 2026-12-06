# BreadcrumbBar

<WidgetHeader category="导航与标签" header="<ktui/widgets/breadcrumb_bar/breadcrumb_bar_logic.hpp>" render-node="RenderBreadcrumbBar" style-interface="IBreadcrumbBarStyle" since="v2.0 · v2.3 Pluggable" />

层级路径面包屑导航控件，支持点击任意父节点快速回跳，并支持在节点分隔符处弹出同级目录（`siblings`）下拉菜单。

## 何时使用

- **推荐使用**：文件浏览器、深层设置分组、多级资源目录的路径定位与回溯。
- **替代方案**：平级多页面切换请使用 [NavigationView](/widgets/navigation/navigation-view) 或 [Pivot](/widgets/navigation/pivot)。

## 基础示例

```cpp
ktui::BreadcrumbBar {
    ktui::BreadcrumbItem("工作区").id("root"),
    ktui::BreadcrumbItem("KTUI").id("ktui").siblings({"KTUI", "KerneTile-Core", "tests"}),
    ktui::BreadcrumbItem("widgets").id("widgets")
}
.on_item_clicked([](int idx, const std::string& id) { /* 跳回目录 */ })
.on_sibling_selected([](int idx, const std::string& sibling) { /* 切换同级目录 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `BreadcrumbBar`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_item_clicked(...)` | `Fn<void(size_t, const BreadcrumbItem&)>` | 点击路径节点或列表项时触发的回调 |
| `.on_sibling_selected(...)` | `Fn<void(size_t, const std::string&)>` | 从面包屑下拉选择同级目录时触发的回调 |

## 完整链式属性参考

### `BreadcrumbBar`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.items(...)` | `std::vector<BreadcrumbItem>` | `{}` | 下拉选项、菜单项或子卡片集合 |
| `.font_size(...)` | `float` | `14.0f` | 文本字号（逻辑像素） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.items(std::initializer_list<BreadcrumbItem> list)` | `std::initializer_list<BreadcrumbItem> list` | — | 设置子项/下拉选项/菜单项列表 |

### `BreadcrumbItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.id(...)` | `std::string` | — | 唯一字符串标识符 |
| `.label(...)` | `std::string` | — | 旁侧说明标签文本 |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.svg(...)` | `std::string` | — | SVG 矢量图标路径或数据（svg_path 的简写） |
| `.siblings(...)` | `std::vector<std::string>` | — | 同级兄弟路径节点列表（用于面包屑下拉切换） |
| `.siblings(std::initializer_list<std::string> list)` | `std::initializer_list<std::string> list` | — | 同级兄弟路径节点列表（用于面包屑下拉切换） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IBreadcrumbBarStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IBreadcrumbBarStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IBreadcrumbBarStyle, MyCustomStyle>();
```

## 交互与注意事项

可通过 `IBreadcrumbBarStyle` 自定义分隔箭头与路径高亮态。

<RelatedLinks :items="[
  { title: 'TreeView', description: '树形层级目录控件', link: '/widgets/collections/tree-view' },
  { title: 'NavigationView', description: '应用顶层主导航', link: '/widgets/navigation/navigation-view' }
]" />
