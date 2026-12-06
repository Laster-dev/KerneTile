# RadioCard / RadioCardGroup

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/radio/radio_logic.hpp>" render-node="RenderRadioCard" style-interface="IRadioCardStyle" since="v2.0 · v2.3 Pluggable" />

视觉图卡形态的互斥单选控件，支持大图标文字、自定义 `icon_painter` 矢量绘制与统一卡片尺寸。

## 何时使用

- **推荐使用**：主题模式选择、布局方向选择等需要图标辅助直观理解的互斥选项。

## 基础示例

```cpp
ktui::State<int> layout{0};

ktui::RadioCardGroup({
    ktui::RadioOption("紧凑视图", 0),
    ktui::RadioOption("舒适视图", 1)
})
.tile_size(140.0f, 92.0f)
.bind_two_way(layout)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `RadioCard`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.icon_painter(...)` | `Fn<void(PaintContext&, Rect, Color)>` | 自定义矢量图标绘制回调 |
| `.on_change(...)` | `Fn<void(int)>` | 值或选中状态发生变化时触发的回调 |

### `RadioCardGroup`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(int)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

### `RadioCard`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.selected_value(...)` | `int` | `0` | 当前选中的整数选项值 |
| `.value(...)` | `int` | `0` | 当前数值或单选项对应的整数值 |
| `.label(...)` | `std::string` | `""` | 旁侧说明标签文本 |
| `.icon_text(...)` | `std::string` | `""` | 显示在控件或图卡内的文字图标 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.tile_width(...)` | `float` | `84.0f` | 视觉单选图卡宽度 |
| `.tile_height(...)` | `float` | `68.0f` | 视觉单选图卡高度 |
| `.corner_radius(...)` | `float` | `8.0f` | 统一圆角半径（逻辑像素） |
| `.font_size(...)` | `float` | `13.0f` | 文本字号（逻辑像素） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.tile_size(float w, float h)` | `float w, float h` | — | 同时设置视觉单选图卡的宽度与高度 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

### `RadioCardGroup`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.selected_value(...)` | `int` | — | 当前选中的整数选项值 |
| `.options(...)` | `std::vector<RadioCardOption>` | — | 单选选项列表 |
| `.spacing(...)` | `float` | — | 相邻子控件间距（逻辑像素） |
| `.tile_width(...)` | `float` | — | 视觉单选图卡宽度 |
| `.tile_height(...)` | `float` | — | 视觉单选图卡高度 |
| `.corner_radius(...)` | `float` | — | 统一圆角半径（逻辑像素） |
| `.font_size(...)` | `float` | — | 文本字号（逻辑像素） |
| `.tile_size(float w, float h)` | `float w, float h` | — | 同时设置视觉单选图卡的宽度与高度 |
| `.options(std::initializer_list<RadioCardOption> opts)` | `std::initializer_list<RadioCardOption> opts` | — | 设置单选选项集合 |
| `.bind_two_way(Property<int>& prop)` | `Property<int>& prop` | — | 与 State&lt;T&gt; / Property&lt;T&gt; 建立双向数据绑定 |
| `.bind_two_way(std::shared_ptr<Property<int>> prop)` | `std::shared_ptr<Property<int>> prop` | — | 与 State&lt;T&gt; / Property&lt;T&gt; 建立双向数据绑定 |
| `.bind_two_way(const State<int>& state)` | `const State<int>& state` | — | 与 State&lt;T&gt; / Property&lt;T&gt; 建立双向数据绑定 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'RadioButton / RadioGroup', description: '标准单选圆点控件', link: '/widgets/input/radio-button' }
]" />
