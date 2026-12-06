# ResponsiveGrid

<WidgetHeader category="布局与容器" header="<ktui/widgets/grid/grid_logic.hpp>" render-node="RenderGrid" since="v2.0" />

自适应列数网格容器，根据可用宽度与 `.min_item_width(...)` 自动计算每行列数，配合 `GridItem` 支持跨列排布。

## 何时使用

- **推荐使用**：窗口拉宽自动变多列、变窄自动变单列的仪表盘 KPI 卡片墙或图库网格。
- **替代方案**：列数固定不变时请使用 [Grid](/widgets/layout/grid)。

## 基础示例

```cpp
ktui::ResponsiveGrid {
    ktui::GridItem { ktui::Box { ktui::Text("CPU 12%") }.theme_card(true).padding(16.0f) },
    ktui::GridItem { ktui::Box { ktui::Text("内存 8.2 MB") }.theme_card(true).padding(16.0f) },
    ktui::GridItem { ktui::Box { ktui::Text("FPS 120") }.theme_card(true).padding(16.0f) }
}
.min_item_width(220.0f)
.column_spacing(12.0f)
.row_spacing(12.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

### `ResponsiveGrid`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.max_item_width(...)` | `float` | `0.0f` | 自适应网格单列最大宽度 |
| `.min_columns(...)` | `uint32_t` | `1` | 响应式网格允许的最小列数 |
| `.max_columns(...)` | `uint32_t` | `0` | 响应式网格允许的最大列数 |
| `.column_spacing(...)` | `float` | `8.0f` | 网格列间距（逻辑像素） |
| `.row_spacing(...)` | `float` | `8.0f` | 网格行间距（逻辑像素） |
| `.cell_height(...)` | `float` | `-1.0f` | 网格单元格固定高度（0 表示自适应） |
| `.children(...)` | `std::vector<WidgetPtr>` | `{}` | 子控件或子节点集合 |
| `.spacing(float all)` | `float all` | — | 同时设置水平与垂直间距 |
| `.spacing(float col, float row)` | `float col, float row` | — | 同时设置水平与垂直间距 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float v, float h)` | `float v, float h` | — | 设置内边距（支持单值、双值及四边） |
| `.add(WidgetPtr child)` | `WidgetPtr child` | — | 追加子控件 |

### `GridItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.column_span(...)` | `uint32_t` | `1` | 当前网格项横向跨越的列数 |
| `.span(...)` | `uint32_t` | `1` | 网格项跨列数 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'Grid', description: '固定列数与列权重的二维网格', link: '/widgets/layout/grid' },
  { title: 'Wrap', description: '不等宽子项自动折行容器', link: '/widgets/layout/wrap' }
]" />
