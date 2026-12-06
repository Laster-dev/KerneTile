# Pivot

<WidgetHeader category="导航与标签" header="<ktui/widgets/pivot/pivot_logic.hpp>" render-node="RenderPivot" style-interface="IPivotStyle" since="v2.0 · v2.3 Pluggable" />

WinUI 3 无边框下划线页签切换控件，带主题色弹簧滑动指示条，可独立作为头部切换器或配合 `.content_builder` 托管子页内容。

## 何时使用

- **推荐使用**：侧边栏或局部卡片头部切换（如计算器 `[ 历史记录 | 内存 ]`、详情页 `[ 概览 | 指标 | 日志 ]`）。
- **替代方案**：需要用户自由新建 `+` 或关闭 `×` 标签页时，请使用 [TabView](/widgets/navigation/tab-view)。
- **替代方案**：紧凑表单内的 2~4 项参数枚举切换请使用 [SegmentedControl](/widgets/input/segmented-control)。

## 基础示例

```cpp
ktui::State<int> tab_idx{0};

ktui::Pivot {
    ktui::PivotItem("概览"),
    ktui::PivotItem("性能指标"),
    ktui::PivotItem("事件日志")
}
.show_divider(true)
.bind_two_way(tab_idx)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `Pivot`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.content_builder(...)` | `Fn<WidgetPtr(int)>` | 按选中索引动态构建页签/内容视图的回调 |
| `.on_change(...)` | `Fn<void(int)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

### `Pivot`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.items(...)` | `std::vector<PivotItem>` | — | 下拉选项、菜单项或子卡片集合 |
| `.selected_index(...)` | `int` | `0` | 当前选中项的索引（从 0 开始） |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `0.0f` | 显式高度（逻辑像素） |
| `.font_size(...)` | `float` | `14.0f` | 文本字号（逻辑像素） |
| `.item_spacing(...)` | `float` | `6.0f` | 子项之间的间距（逻辑像素） |
| `.equal_width(...)` | `bool` | `false` | 各页签是否采用等宽分布 |
| `.show_divider(...)` | `bool` | `false` | 是否在页签栏底部显示细分割线 |
| `.items(std::initializer_list<PivotItem> list)` | `std::initializer_list<PivotItem> list` | — | 设置子项/下拉选项/菜单项列表 |
| `.size(float w, float h)` | `float w, float h` | — | 同时设置控件宽高或预设尺寸规格 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

### `PivotItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.header(...)` | `std::string` | — | 控件上方的标题文案或头部自定义控件 |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.svg(...)` | `std::string` | — | SVG 矢量图标路径或数据（svg_path 的简写） |
| `.id(...)` | `std::string` | — | 唯一字符串标识符 |
| `.disabled(...)` | `bool` | — | 是否禁用控件（禁用后不响应输入并降低对比度） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IPivotStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IPivotStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IPivotStyle, MyCustomStyle>();
```

## 交互与注意事项

下划线指示条宽度自动贴合文字宽度，切换时采用物理弹簧平滑插值。

<RelatedLinks :items="[
  { title: 'TabView', description: '可关闭与可新建的多文档标签页', link: '/widgets/navigation/tab-view' },
  { title: 'SegmentedControl', description: '紧凑型表单分段开关', link: '/widgets/input/segmented-control' }
]" />
