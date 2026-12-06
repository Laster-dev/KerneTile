# TreeView

<WidgetHeader category="集合与设置" header="<ktui/widgets/tree_view/tree_view_logic.hpp>" render-node="RenderTreeView" style-interface="ITreeViewStyle" since="v2.0 · v2.3 Pluggable" />

层级树形目录与多列大纲控件，支持单选、多选勾选框、自定义节点 SVG 图标与展开/折叠状态控制。

## 何时使用

- **推荐使用**：项目文件资源管理器、UI 渲染树检查器、组织架构与多级分类大纲。
- **替代方案**：扁平多列数据表请使用 [DataGrid](/widgets/collections/data-grid)。

## 基础示例

```cpp
ktui::TreeView({
    ktui::TreeViewNode("KTUI").id("ktui").is_expanded(true).children({
        ktui::TreeViewNode("include").id("inc"),
        ktui::TreeViewNode("src").id("src")
    })
})
.selection_mode(ktui::TreeSelectionMode::Single)
.height(260.0f)
.on_selection_changed([](const std::string& id) { /* 选中节点 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `TreeView`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(const std::string&, const std::string&)>` | 值或选中状态发生变化时触发的回调 |
| `.on_checked_changed(...)` | `Fn<void(const std::vector<std::string>&)>` | 节点勾选状态变化时触发的回调 |

## 完整链式属性参考

### `TreeView`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.nodes(...)` | `std::vector<TreeViewNode>` | — | 树形目录根节点列表 |
| `.selection_mode(...)` | `TreeViewSelectionMode` | `TreeViewSelectionMode::Single` | 树形视图选择模式（单选 / 多选 / 禁用） |
| `.selected_id(...)` | `std::string` | — | 当前选中项的唯一字符串 ID |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `0.0f` | 显式高度（逻辑像素） |
| `.columns(...)` | `std::vector<TreeListColumn>` | `{}` | 固定列数或表格列定义集合 |
| `.rubber_band_overscroll(...)` | `bool` | `true` | 滚动越界时是否启用物理橡皮筋回弹 |
| `.edge_feather(...)` | `bool` | `true` | 是否在滚动视口边缘启用柔和渐隐羽化 |
| `.feather_size(...)` | `float` | `20.0f` | 滚动边缘羽化区域高度/宽度（逻辑像素） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.nodes(std::initializer_list<TreeViewNode> list)` | `std::initializer_list<TreeViewNode> list` | — | 设置树形目录节点集合 |
| `.columns(std::initializer_list<TreeListColumn> cols)` | `std::initializer_list<TreeListColumn> cols` | — | 设置网格列数或表格列定义 |

### `TreeViewNode`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.id(...)` | `std::string` | — | 唯一字符串标识符 |
| `.label(...)` | `std::string` | — | 旁侧说明标签文本 |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.svg(...)` | `std::string` | — | SVG 矢量图标路径或数据（svg_path 的简写） |
| `.is_expanded(...)` | `bool` | — | 当前是否处于展开状态 |
| `.expanded(...)` | `bool` | — | 当前是否处于展开状态 |
| `.is_checked(...)` | `bool` | — | 节点或项当前是否处于勾选状态 |
| `.checked(...)` | `bool` | — | 当前是否处于勾选/选中状态 |
| `.children(...)` | `std::vector<TreeViewNode>` | — | 子控件或子节点集合 |
| `.sub_columns(...)` | `std::vector<std::string>` | — | 树节点附加子列文本列表 |
| `.children(std::initializer_list<TreeViewNode> list)` | `std::initializer_list<TreeViewNode> list` | — | 子控件或子节点集合 |
| `.sub_columns(std::initializer_list<std::string> list)` | `std::initializer_list<std::string> list` | — | 树节点附加子列文本列表 |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `TreeViewSelectionMode` | `Single` / `Multiple` / `None` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ITreeViewStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ITreeViewStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ITreeViewStyle, MyCustomStyle>();
```

## 交互与注意事项

支持键盘方向键展开/收起节点与上下移动焦点。

<RelatedLinks :items="[
  { title: 'BreadcrumbBar', description: '常与 TreeView 联动的路径面包屑', link: '/widgets/navigation/breadcrumb-bar' },
  { title: 'SplitView', description: '常用于承载左侧 TreeView + 右侧详情页', link: '/widgets/layout/split-view' }
]" />
