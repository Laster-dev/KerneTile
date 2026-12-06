# ComboBox

<WidgetHeader category="基础输入与选择" header="<ktui/widgets/combobox/combobox_logic.hpp>" render-node="RenderComboBox" style-interface="IComboBoxStyle" since="v2.0 · v2.3 Pluggable" />

下拉单选框，弹出列表内置重度高斯背景模糊、长列表滚动与触控惯性打断，支持 `InWindow` 与 `OsWindow` 独立浮窗模式。

## 何时使用

- **推荐使用**：从 5~30 个预设枚举项中单选一项，同时保持表单纵向空间紧凑。
- **替代方案**：仅有 2~3 个极短选项时优先使用 [SegmentedControl](/widgets/input/segmented-control) 或 [RadioButton / RadioGroup](/widgets/input/radio-button)。
- **替代方案**：需要输入关键词实时过滤大列表时，请使用 [AutoSuggestBox](/widgets/text/auto-suggest-box)。

## 基础示例

```cpp
ktui::State<int> backend_idx{0};

ktui::ComboBox {
    ktui::ComboBoxItem("D3D12 GPU Compute"),
    ktui::ComboBoxItem("Pure-GDI CPU 光栅器"),
    ktui::ComboBoxItem("Vulkan Compute")
}
.width(220.0f)
.placeholder("选择渲染后端")
.bind_two_way(backend_idx)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

### `ComboBox`

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(int, const std::string&)>` | 值或选中状态发生变化时触发的回调 |

## 完整链式属性参考

### `ComboBox`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.items(...)` | `std::vector<ComboBoxItem>` | — | 下拉选项、菜单项或子卡片集合 |
| `.selected_index(...)` | `int` | `-1` | 当前选中项的索引（从 0 开始） |
| `.placeholder(...)` | `std::string` | `FrameworkStrings::current().selec...` | 输入为空时显示的占位提示文本 |
| `.width(...)` | `float` | `180.0f` | 显式宽度（逻辑像素） |
| `.height(...)` | `float` | `32.0f` | 显式高度（逻辑像素） |
| `.item_height(...)` | `float` | `32.0f` | 单行或单个下拉选项的固定高度（逻辑像素） |
| `.font_size(...)` | `float` | `13.0f` | 文本字号（逻辑像素） |
| `.max_visible_items(...)` | `int` | `8` | 下拉列表一次最多可见的选项行数 |
| `.max_dropdown_height(...)` | `float` | `280.0f` | 下拉弹出列表最大高度（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.popup_mode(...)` | `PopupPresentationMode` | `PopupPresentationMode::Auto` | 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.items(std::initializer_list<ComboBoxItem> list)` | `std::initializer_list<ComboBoxItem> list` | — | 设置子项/下拉选项/菜单项列表 |
| `.pointer_reveal(bool enabled)` | `bool enabled` | — | 开启/关闭鼠标光晕跟随效果（Pointer Reveal） |

### `ComboBoxItem`

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.label(...)` | `std::string` | — | 旁侧说明标签文本 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IComboBoxStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IComboBoxStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IComboBoxStyle, MyCustomStyle>();
```

## 交互与注意事项

支持键盘上下方向键、回车确认与 `Esc` 关闭。

<RelatedLinks :items="[
  { title: '浮层与独立弹窗', description: '了解 InWindow 与 OsWindow 差异', link: '/guides/app/overlays-and-popups' },
  { title: 'AutoSuggestBox', description: '带实时输入过滤的搜索建议框', link: '/widgets/text/auto-suggest-box' }
]" />
