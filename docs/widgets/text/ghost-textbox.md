# GhostTextBox

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/textbox/textbox_logic.hpp>" render-node="RenderGhostTextBox" style-interface="ITextBoxStyle" since="v2.0 · v2.3 Pluggable" />

支持行内灰色幽灵补全提示（Inline Ghost Completion）的输入框，按 `Tab` 键直接采纳建议文本，适合终端命令与参数预测输入。

## 基础示例

```cpp
ktui::GhostTextBox()
    .placeholder("输入命令（按 Tab 自动补全）...")
    .suggestions({"cmake --preset win-clangcl", "ctest --output-on-failure"})
    .on_accepted([](const std::string& cmd) { /* 执行命令 */ })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.predictor(...)` | `Fn<std::string(const std::string&)>` | 根据当前输入前缀动态预测补全文本的回调 |
| `.on_change(...)` | `Fn<void(const std::string&)>` | 值或选中状态发生变化时触发的回调 |
| `.on_accepted(...)` | `Fn<void(const std::string&)>` | 用户按 Tab 采纳幽灵补全建议时的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.placeholder(...)` | `std::string` | `""` | 输入为空时显示的占位提示文本 |
| `.suggestions(...)` | `std::vector<std::string>` | `{}` | 自动补全候选词列表 |
| `.suggestions(std::initializer_list<std::string> list)` | `std::initializer_list<std::string> list` | — | 设置自动补全建议词列表 |

<!-- @ktui-auto-api-end -->

<RelatedLinks :items="[
  { title: 'TextBox', description: '标准单行文本输入框', link: '/widgets/text/textbox' },
  { title: 'AutoSuggestBox', description: '带下拉候选列表的搜索框', link: '/widgets/text/auto-suggest-box' }
]" />
