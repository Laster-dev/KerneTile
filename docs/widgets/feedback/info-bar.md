# InfoBar

<WidgetHeader category="弹窗与状态反馈" header="<ktui/widgets/info_bar/info_bar_logic.hpp>" render-node="RenderInfoBar" style-interface="IInfoBarStyle" since="v2.0 · v2.3 Pluggable" />

页面内嵌持久化状态提示横幅，支持 4 种语义级别、内置操作按钮与可关闭按钮。

## 何时使用

- **推荐使用**：版本更新提示、离线模式警示、表单提交校验错误汇总等需要驻留在页面顶部的消息。
- **替代方案**：几秒后自动消失的瞬时通知请使用 [Toast](/widgets/feedback/toast)。

## 基础示例

```cpp
ktui::State<bool> banner_open{true};

ktui::InfoBar("检测到新版 KerneTile v2.3.0 可用")
    .title("更新可用")
    .severity(ktui::InfoBarSeverity::Informational)
    .action_text("查看详情")
    .is_closable(true)
    .bind(&ktui::RenderInfoBar::set_is_open, banner_open)
    .on_close([banner_open]() mutable { banner_open.set(false); })
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_action(...)` | `Fn<void()>` | 点击操作按钮时触发的回调 |
| `.on_close(...)` | `Fn<void()>` | 点击关闭按钮时触发的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.title(...)` | `std::string` | `""` | 主标题文案 |
| `.message(...)` | `std::string` | `""` | 提示横幅或通知的主体消息内容 |
| `.severity(...)` | `InfoBarSeverity` | `InfoBarSeverity::Informational` | 语义严重程度级别（信息 / 成功 / 警告 / 错误） |
| `.is_open(...)` | `bool` | `true` | 当前是否处于打开/显示状态 |
| `.open(...)` | `bool` | `true` | 是否处于展开/打开状态 |
| `.is_closable(...)` | `bool` | `true` | 是否显示右侧关闭（×）按钮 |
| `.closable(...)` | `bool` | `true` | 是否允许关闭 |
| `.action_text(...)` | `std::string` | `""` | 内嵌操作按钮文本 |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `InfoBarSeverity` | `Informational` / `Success` / `Warning` / `Error` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IInfoBarStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IInfoBarStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IInfoBarStyle, MyCustomStyle>();
```

## 交互与注意事项

可通过 `IInfoBarStyle` 自定义横幅边框、圆角与语义色板。

<RelatedLinks :items="[
  { title: 'Toast 轻通知', description: '非阻塞瞬时弹窗通知', link: '/widgets/feedback/toast' },
  { title: 'InfoBadge', description: '紧凑数字/状态角标', link: '/widgets/feedback/info-badge' }
]" />
