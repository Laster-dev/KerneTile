# PasswordBox

<WidgetHeader category="文本与数值输入" header="<ktui/widgets/password_box/password_box_logic.hpp>" render-node="RenderPasswordBox" style-interface="IPasswordBoxStyle" since="v2.0 · v2.3 Pluggable" />

专用密码输入框，原生支持按住偷窥（`Peek`）、始终隐藏（`Hidden`）与明文可见（`Visible`）三种揭示模式及最大长度限制。

## 何时使用

- **推荐使用**：登录密码、API Token、加密密钥等敏感单行输入。
- **替代方案**：普通明文输入请使用 [TextBox](/widgets/text/textbox)。

## 基础示例

```cpp
ktui::State<std::string> secret{""};

ktui::PasswordBox()
    .header("访问密钥")
    .placeholder("请输入 16 位密钥")
    .reveal_mode(ktui::PasswordRevealMode::Peek)
    .max_length(64)
    .width(280.0f)
    .bind_two_way(secret)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_change(...)` | `Fn<void(const std::string&)>` | 值或选中状态发生变化时触发的回调 |
| `.on_submit(...)` | `Fn<void(const std::string&)>` | 按下回车键提交输入时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.password(...)` | `std::string` | `""` | 当前密码字符串 |
| `.placeholder(...)` | `std::string` | `FrameworkStrings::current().enter...` | 输入为空时显示的占位提示文本 |
| `.header(...)` | `std::string` | `""` | 控件上方的标题文案或头部自定义控件 |
| `.reveal_mode(...)` | `PasswordRevealMode` | `PasswordRevealMode::Peek` | 密码明文揭示按钮交互模式（Peek / Hidden / Visible） |
| `.max_length(...)` | `size_t` | `0` | 允许输入的最大字符数 |
| `.width(...)` | `float` | `240.0f` | 显式宽度（逻辑像素） |
| `.disabled(...)` | `bool` | `false` | 是否禁用控件（禁用后不响应输入并降低对比度） |
| `.smooth_caret(...)` | `bool` | `true` | 是否启用二阶弹簧平滑移动输入光标 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `PasswordRevealMode` | `Peek` / `Hidden` / `Visible` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IPasswordBoxStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IPasswordBoxStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IPasswordBoxStyle, MyCustomStyle>();
```

## 交互与注意事项

掩码状态下禁止复制明文以保障安全。

<RelatedLinks :items="[
  { title: 'TextBox', description: '常规单行文本输入框', link: '/widgets/text/textbox' }
]" />
