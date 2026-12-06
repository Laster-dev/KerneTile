# SegmentedControl

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/segmented_control/segmented_control_logic.hpp>" render-node="RenderSegmentedControl" style-interface="ISegmentedControlStyle" since="v2.0 · v2.3 Pluggable" />

紧凑型互斥分段选择器，采用凹槽背景 + 弹簧滑动高亮卡片，适合 2~4 个短枚举切换。

## 何时使用

- **推荐使用**：表单或卡片内部 2~4 项紧凑互斥切换（如 `浅色 | 深色`、`列表 | 网格`、`日 | 周 | 月`）。
- **替代方案**：局部面板顶栏切页（如 `[ 历史记录 | 内存 ]`）请使用无边框下划线的 [Pivot](/widgets/navigation/pivot)。

## 基础示例

```cpp
ktui::State<int> layout_mode{0};

ktui::SegmentedControl {
    ktui::SegmentedItem("列表"),
    ktui::SegmentedItem("网格"),
    ktui::SegmentedItem("时间线")
}
.bind_two_way(layout_mode)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `SegmentedControl`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(int)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

### `SegmentedControl`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.items(...)` | `std::vector<SegmentedItem>` | — | 下拉选项、菜单项或子卡片集合 |
| `.selected_index(...)` | `int` | `0` | 当前选中项的索引（从 0 开始） |
| `.width(...)` | `float` | `0.0f` | 显式宽度（逻辑像素） |
| `.inset_shadow(...)` | `bool` | `false` | 是否启用凹槽内阴影质感 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.items(std::initializer_list<SegmentedItem> list)` | `std::initializer_list<SegmentedItem> list` | — | 设置子项/下拉选项/菜单项列表 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

### `SegmentedItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.label(...)` | `std::string` | — | 旁侧说明标签文本 |
| `.svg_path(...)` | `std::string` | — | SVG 路径 data 字符串或内置图标标识 |
| `.svg(...)` | `std::string` | — | SVG 矢量图标路径或数据（svg_path 的简写） |
| `.icon(...)` | `std::string` | — | 图标字符或图标标识 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ISegmentedControlStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ISegmentedControlStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ISegmentedControlStyle, MyCustomStyle>();
```

## 交互与注意事项

滑块切换内置二阶物理弹簧动画。

<RelatedLinks :items="[
  { title: 'Pivot 无边框页签', description: '局部内容区域顶栏切页首选', link: '/widgets/navigation/pivot' },
  { title: 'RadioGroup', description: '多选项平铺单选组', link: '/widgets/input/radio' }
]" />
