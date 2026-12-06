# DataGrid

<WidgetHeader category="集合与设置" header="<ktui/widgets/data_grid/data_grid_logic.hpp>" render-node="RenderDataGrid" style-interface="IDataGridStyle" since="v2.0 · v2.3 Pluggable" />

多列可排序数据表格，内置列宽控制、表头点击升降序、数值列右对齐、`tabular_nums` 等宽数字与虚拟化行渲染。

## 何时使用

- **推荐使用**：任务管理器进程表、财务账单、监控指标明细、数据库查询结果表。
- **替代方案**：单列自定义复杂卡片列表请使用 [VirtualList](/widgets/collections/virtual-list)。
- **替代方案**：需要多级父子折叠层级时请使用 [TreeView](/widgets/collections/tree-view)。

## 基础示例

```cpp
ktui::DataGrid(
    {
        ktui::DataGridColumn("进程名").width(180.0f).sortable(true),
        ktui::DataGridColumn("CPU %").width(90.0f).sortable(true).numeric(true),
        ktui::DataGridColumn("内存 (MB)").width(110.0f).sortable(true).numeric(true)
    },
    {
        {"ktui_gallery.exe", "0.0", "8.2"},
        {"clang-cl.exe", "18.4", "142.0"}
    }
)
.height(260.0f)
.tabular_nums(true)
.on_row_selected([](int row) { /* 选中行 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `DataGrid`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_row_selected(...)` | `Fn<void(size_t)>` | 选中表格行时触发的回调 |

## 完整链式属性参考

### `DataGrid`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.columns(...)` | `std::vector<DataGridColumn>` | — | 固定列数或表格列定义集合 |
| `.rows(...)` | `std::vector<std::vector<std::string>>` | — | 数据表格二维行数据集合 |
| `.row_height(...)` | `float` | `34.0f` | 数据表格单行高度（逻辑像素） |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `320.0f` | 显式高度（逻辑像素） |
| `.cell_overflow(...)` | `DataGridCellOverflow` | `DataGridCellOverflow::Ellipsis` | 表格单元格文本溢出处理策略 |
| `.rubber_band_overscroll(...)` | `bool` | `true` | 滚动越界时是否启用物理橡皮筋回弹 |
| `.edge_feather(...)` | `bool` | `true` | 是否在滚动视口边缘启用柔和渐隐羽化 |
| `.feather_size(...)` | `float` | `20.0f` | 滚动边缘羽化区域高度/宽度（逻辑像素） |
| `.tabular_nums(...)` | `bool` | `false` | 是否启用等宽数字（防止实时刷新数字左右抖动） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.columns(std::initializer_list<DataGridColumn> cols)` | `std::initializer_list<DataGridColumn> cols` | — | 设置网格列数或表格列定义 |
| `.rows(std::initializer_list<std::vector<std::string>> list)` | `std::initializer_list<std::vector<std::string>> list` | — | 设置数据表格行数据集合 |
| `.rubber_band(bool enabled)` | `bool enabled` | — | 开启/关闭滚动越界橡皮筋回弹 |
| `.feather(bool enabled, float size = 20.0f)` | `bool enabled, float size = 20.0f` | — | 开启/关闭滚动边缘羽化效果及尺寸 |

### `DataGridColumn`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.title(...)` | `std::string` | — | 主标题文案 |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.sortable(...)` | `bool` | — | 是否允许点击列头排序 |
| `.numeric(...)` | `bool` | — | 是否为数值列（启用右对齐与数值排序） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `DataGridSortDirection` | `None` / `Ascending` / `Descending` |
| `DataGridCellOverflow` | `Ellipsis` / `Clip` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IDataGridStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IDataGridStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IDataGridStyle, MyCustomStyle>();
```

## 交互与注意事项

点击带 `.sortable(true)` 的列头即可在升序/降序间即时切换。

<RelatedLinks :items="[
  { title: 'VirtualList', description: '自定义行布局的虚拟化列表', link: '/widgets/collections/virtual-list' },
  { title: 'TreeView', description: '支持附加子列的树形大纲视图', link: '/widgets/collections/tree-view' }
]" />
