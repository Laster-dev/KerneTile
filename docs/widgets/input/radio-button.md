# RadioButton / RadioGroup

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/radio/radio_logic.hpp>" render-node="RenderRadioButton" style-interface="IRadioButtonStyle" since="v2.0 · v2.3 Pluggable" />

标准单选圆点控件（`RadioButton`）及其互斥组容器（`RadioGroup`），支持垂直与水平排布及双向整数值绑定。

## 何时使用

- **推荐使用**：2~5 个需要平铺展示的互斥选项。
- **替代方案**：选项超过 5 个请使用 [ComboBox](/widgets/input/combobox)；需要图卡对比请使用 [RadioCard](/widgets/input/radio-card)。

## 基础示例

```cpp
ktui::State<int> align_mode{0};

ktui::RadioGroup({
    ktui::RadioOption("左对齐", 0),
    ktui::RadioOption("居中", 1),
    ktui::RadioOption("右对齐", 2)
})
.horizontal(true)
.spacing(16.0f)
.bind_two_way(align_mode)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `RadioButton`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(int)>` | 值或选中状态发生变化时触发的回调 |

### `RadioGroup`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(int)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

### `RadioButton`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.selected_value(...)` | `int` | `0` | 当前选中的整数选项值 |
| `.value(...)` | `int` | `0` | 当前数值或单选项对应的整数值 |
| `.label(...)` | `std::string` | `""` | 旁侧说明标签文本 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.font_size(...)` | `float` | `13.0f` | 文本字号（逻辑像素） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

### `RadioGroup`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.selected_value(...)` | `int` | — | 当前选中的整数选项值 |
| `.options(...)` | `std::vector<RadioOption>` | — | 单选选项列表 |
| `.horizontal(...)` | `bool` | — | 是否采用水平方向排布 |
| `.spacing(...)` | `float` | — | 相邻子控件间距（逻辑像素） |
| `.font_size(...)` | `float` | — | 文本字号（逻辑像素） |
| `.options(std::initializer_list<RadioOption> opts)` | `std::initializer_list<RadioOption> opts` | — | 设置单选选项集合 |
| `.bind_two_way(Property<int>& prop)` | `Property<int>& prop` | — | 与 State&lt;T&gt; / Property&lt;T&gt; 建立双向数据绑定 |
| `.bind_two_way(std::shared_ptr<Property<int>> prop)` | `std::shared_ptr<Property<int>> prop` | — | 与 State&lt;T&gt; / Property&lt;T&gt; 建立双向数据绑定 |
| `.bind_two_way(const State<int>& state)` | `const State<int>& state` | — | 与 State&lt;T&gt; / Property&lt;T&gt; 建立双向数据绑定 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'RadioCard', description: '带图标/自定义绘制的视觉图卡单选', link: '/widgets/input/radio-card' },
  { title: 'SegmentedControl', description: '紧凑分段互斥选择器', link: '/widgets/input/segmented-control' }
]" />
