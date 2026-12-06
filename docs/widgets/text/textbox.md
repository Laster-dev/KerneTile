# TextBox

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/textbox/textbox_logic.hpp>" render-node="RenderTextBox" style-interface="ITextBoxStyle" since="v2.0 · v2.3 Pluggable" />

单行文本输入框，内置 Fluent 2 聚焦底线、弹簧平滑光标（`smooth_caret`）、多平台 IME 组合输入、点击防乱跳与触控水滴选区手柄。

## 何时使用

- **推荐使用**：用户名、搜索关键词、文件路径、标题等单行文本编辑场景。
- **替代方案**：专用密码输入请优先使用 [PasswordBox](/widgets/text/password-box)。
- **替代方案**：多行长文本编辑请使用 [TextArea](/widgets/text/text-area)；纯数值请使用 [NumberBox](/widgets/text/number-box)。

## 基础示例

```cpp
ktui::State<std::string> server_url{"https://api.example.com"};

ktui::TextBox()
    .placeholder("输入服务器地址")
    .smooth_caret(true)
    .bind_two_way(server_url)
    .on_submit([](const std::string& v) { /* 回车提交 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(const std::string&)>` | 值或选中状态发生变化时触发的回调 |
| `.on_submit(...)` | `Fn<void(const std::string&)>` | 按下回车键提交输入时触发的回调 |
| `.ghost_predictor(...)` | `Fn<std::string(const std::string&)>` | 根据当前输入返回幽灵补全建议的预测函数 |
| `.on_ghost_accepted(...)` | `Fn<void(const std::string&)>` | 按 Tab 采纳行内幽灵补全文本时的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.placeholder(...)` | `std::string` | `""` | 输入为空时显示的占位提示文本 |
| `.height(...)` | `float` | `0.0f` | 显式高度（逻辑像素） |
| `.corner_radius(...)` | `float` | `-1.0f` | 统一圆角半径（逻辑像素） |
| `.background_color(...)` | `Color` | — | 背景填充颜色 |
| `.border_color(...)` | `Color` | — | 边框颜色 |
| `.focused_border_color(...)` | `Color` | — | 获得键盘焦点时的边框高亮色 |
| `.text_color(...)` | `Color` | — | 文字前景色 |
| `.placeholder_color(...)` | `Color` | — | 占位提示文本颜色 |
| `.font_size(...)` | `float` | `0.0f` | 文本字号（逻辑像素） |
| `.is_password(...)` | `bool` | `false` | 是否以密码掩码圆点隐藏输入字符 |
| `.is_read_only(...)` | `bool` | `false` | 是否设为只读（禁止编辑但可选中复制） |
| `.read_only(...)` | `bool` | `false` | 是否设为只读状态 |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.show_reveal_button(...)` | `bool` | `false` | 密码模式下是否显示查看明文按钮 |
| `.smooth_caret(...)` | `bool` | `true` | 是否启用二阶弹簧平滑移动输入光标 |
| `.inset_shadow(...)` | `bool` | `false` | 是否启用凹槽内阴影质感 |
| `.ghost_suggestions(...)` | `std::vector<std::string>` | `{}` | 预设的行内幽灵补全候选词列表 |
| `.padding(EdgeInsets pad)` | `EdgeInsets pad` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float all)` | `float all` | — | 设置内边距（支持单值、双值及四边） |
| `.padding(float v, float h)` | `float v, float h` | — | 设置内边距（支持单值、双值及四边） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ITextBoxStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ITextBoxStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ITextBoxStyle, MyCustomStyle>();
```

## 交互与注意事项

支持全平台中文/日文/韩文 IME 输入与标准剪贴板快捷键（`Ctrl+C/V/X/A`）。

<RelatedLinks :items="[
  { title: 'PasswordBox', description: '带 Peek/Hidden/Visible 模式的专用密码框', link: '/widgets/text/password-box' },
  { title: 'AutoSuggestBox', description: '带下拉候选过滤的搜索输入框', link: '/widgets/text/auto-suggest-box' }
]" />
