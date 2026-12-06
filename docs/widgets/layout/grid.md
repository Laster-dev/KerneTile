# Grid / ResponsiveGrid

<WidgetHeader category="布局与容器" header="<ktui/widgets/grid/grid_logic.hpp>" render-node="RenderGrid" since="v2.0" />

二维网格与自适应列数网格容器，配合 `GridItem` 支持跨列（`column_span`）与跨行（`row_span`）。

## 何时使用

- **推荐使用**：计算器按键矩阵、图标选择器、仪表盘多列 KPI 卡片墙。
- **推荐使用**：窗口拉宽时自动增加列数、变窄时自动减少列数的响应式面板（`ResponsiveGrid`）。
- **替代方案**：单行或单列简单排布请使用 [VStack](/widgets/layout/vstack) 或 [HStack](/widgets/layout/hstack)。
- **替代方案**：子项宽度不固定且希望自然流式换行时，请使用 [Wrap](/widgets/layout/wrap)。

## 基础示例

```cpp
ktui::ResponsiveGrid {
    ktui::GridItem { ktui::Box { ktui::Text("卡片 1") }.theme_card(true).padding(16.0f) },
    ktui::GridItem { ktui::Box { ktui::Text("卡片 2") }.theme_card(true).padding(16.0f) },
    ktui::GridItem { ktui::Box { ktui::Text("宽幅卡片（跨 2 列）") }.theme_card(true).padding(16.0f) }
        .column_span(2)
}
.min_item_width(220.0f)
.column_spacing(12.0f)
.row_spacing(12.0f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

### `Grid`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.columns(...)` | `uint32_t` | `2` | 固定列数或表格列定义集合 |
| `.min_item_width(...)` | `float` | `0.0f` | 自适应网格单列最小宽度（用于自动计算列数） |
| `.column_weights(...)` | `std::vector<float>` | `{}` | 各列宽度分配比例权重列表 |
| `.column_spacing(...)` | `float` | `8.0f` | 网格列间距（逻辑像素） |
| `.row_spacing(...)` | `float` | `8.0f` | 网格行间距（逻辑像素） |
| `.cell_height(...)` | `float` | `-1.0f` | 网格单元格固定高度（0 表示自适应） |
| `.children(...)` | `std::vector<WidgetPtr>` | `{}` | 子控件或子节点集合 |
| `.max_item_width(...)` | `float` | `0.0f` | 自适应网格单列最大宽度 |
| `.min_columns(...)` | `uint32_t` | `1` | 响应式网格允许的最小列数 |
| `.max_columns(...)` | `uint32_t` | `0` | 响应式网格允许的最大列数 |
| `.spacing(float col_and_row)` | `float col_and_row` | — | 同时设置水平与垂直间距 |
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

## 交互与注意事项

配合 `column_weights({1.0f, 2.0f, 1.0f})` 可快速实现不等宽多列仪表盘。

<RelatedLinks :items="[
  { title: 'Wrap 流式换行', description: '不等宽子项自动折行布局', link: '/widgets/layout/wrap' },
  { title: 'VStack', description: '垂直线性弹性容器', link: '/widgets/layout/vstack' },
  { title: 'HStack', description: '水平线性弹性容器', link: '/widgets/layout/hstack' }
]" />
