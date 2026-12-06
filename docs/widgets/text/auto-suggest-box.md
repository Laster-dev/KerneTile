# AutoSuggestBox / GhostTextBox

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/auto_suggest_box/auto_suggest_box_logic.hpp>" render-node="RenderAutoSuggestBox / RenderGhostTextBox" style-interface="IAutoSuggestBoxStyle" since="v2.0 · v2.3 Pluggable" />

`AutoSuggestBox` 提供带实时下拉候选过滤的搜索框；`GhostTextBox` 提供类似终端/AI 的行内灰色幽灵补全（按 `Tab` 采纳）。

## 何时使用

- **推荐使用**：带搜索图标与下拉联想列表的全局搜索栏（`AutoSuggestBox`）。
- **推荐使用**：命令输入框、路径预测或参数自动补全（`GhostTextBox`）。
- **替代方案**：固定少量选项不可自由输入时，请使用 [ComboBox](/widgets/input/combobox)。

## 基础示例

```cpp
ktui::AutoSuggestBox()
    .placeholder("搜索控件名称...")
    .items({"Button", "BreadcrumbBar", "Box", "ComboBox", "ContentDialog"})
    .width(280.0f)
    .on_suggestion_chosen([](const std::string& item) { /* 选中建议项 */ })
    .on_query_submitted([](const std::string& query) { /* 回车搜索 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(const std::string&)>` | 值或选中状态发生变化时触发的回调 |
| `.on_suggestion_chosen(...)` | `Fn<void(const std::string&)>` | 从下拉候选列表中选中某一项时触发的回调 |
| `.on_query_submitted(...)` | `Fn<void(const std::string&)>` | 用户按回车提交搜索查询时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | — | 显示或编辑的文本内容 |
| `.placeholder(...)` | `std::string` | `FrameworkStrings::current().searc...` | 输入为空时显示的占位提示文本 |
| `.header(...)` | `std::string` | — | 控件上方的标题文案或头部自定义控件 |
| `.items(...)` | `std::vector<std::string>` | — | 下拉选项、菜单项或子卡片集合 |
| `.width(...)` | `float` | `280.0f` | 显式宽度（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.smooth_caret(...)` | `bool` | `true` | 是否启用二阶弹簧平滑移动输入光标 |
| `.popup_mode(...)` | `PopupPresentationMode` | `PopupPresentationMode::Auto` | 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口） |
| `.items(std::initializer_list<std::string> list)` | `std::initializer_list<std::string> list` | — | 设置子项/下拉选项/菜单项列表 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IAutoSuggestBoxStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IAutoSuggestBoxStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IAutoSuggestBoxStyle, MyCustomStyle>();
```

## 交互与注意事项

`AutoSuggestBox` 支持上下方向键高亮建议项并按回车直接选中。

<RelatedLinks :items="[
  { title: 'ComboBox', description: '固定枚举下拉单选框', link: '/widgets/input/combobox' },
  { title: 'TextBox', description: '标准单行输入框', link: '/widgets/text/textbox' }
]" />
