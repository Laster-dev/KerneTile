# VirtualList

<WidgetHeader category="集合与设置" header="<ktui/widgets/virtual_list/virtual_list_logic.hpp>" render-node="RenderVirtualList" style-interface="IVirtualListStyle" since="v2.0 · v2.3 Pluggable" />

高性能虚拟化滚动列表，仅挂载与绘制当前可视区 + `overscan` 缓冲区行项，轻松承载十万至百万级数据流畅滚动。

## 何时使用

- **推荐使用**：聊天记录、日志流、超大文件列表、海量检索结果等超过 50 行的动态长列表。
- **替代方案**：需要多列对齐与点击列头排序时，请使用 [DataGrid](/widgets/collections/data-grid)。
- **替代方案**：少量异构表单卡片请直接使用 [ScrollView](/widgets/layout/scroll-view)。

## 基础示例

```cpp
ktui::VirtualList(100000)
    .item_height(36.0f)
    .height(340.0f)
    .overscan(4)
    .rubber_band(true)
    .item_builder([](size_t index) -> ktui::WidgetPtr {
        return ktui::HStack {
            ktui::Text("#" + std::to_string(index)).tabular_nums(true),
            ktui::Text("高性能虚拟化列表项")
        }
        .spacing(12.0f)
        .padding(0.0f, 12.0f)
        .align_items(ktui::AlignItems::Center);
    })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.item_builder(...)` | `Fn<WidgetPtr(size_t)>` | 按行索引按需构建虚拟化列表项的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.item_count(...)` | `size_t` | `0` | 虚拟化列表总数据行数 |
| `.item_height(...)` | `float` | `36.0f` | 单行或单个下拉选项的固定高度（逻辑像素） |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `300.0f` | 显式高度（逻辑像素） |
| `.overscan(...)` | `size_t` | `3` | 虚拟列表在可视区上下额外预挂载的缓冲行数 |
| `.rubber_band_overscroll(...)` | `bool` | `true` | 滚动越界时是否启用物理橡皮筋回弹 |
| `.edge_feather(...)` | `bool` | `true` | 是否在滚动视口边缘启用柔和渐隐羽化 |
| `.feather_size(...)` | `float` | `20.0f` | 滚动边缘羽化区域高度/宽度（逻辑像素） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.rubber_band(bool enabled)` | `bool enabled` | — | 开启/关闭滚动越界橡皮筋回弹 |
| `.feather(bool enabled, float size = 28.0f)` | `bool enabled, float size = 28.0f` | — | 开启/关闭滚动边缘羽化效果及尺寸 |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IVirtualListStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IVirtualListStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IVirtualListStyle, MyCustomStyle>();
```

## 交互与注意事项

内置触控惯性滑动随时打断与 24px 触控滚动条拖拽。

<RelatedLinks :items="[
  { title: 'DataGrid 排序表格', description: '多列结构化数据表', link: '/widgets/collections/data-grid' },
  { title: 'Derived 与 ObservableList', description: '动态列表数据源变更通知', link: '/guides/state/derived-and-lists' }
]" />
