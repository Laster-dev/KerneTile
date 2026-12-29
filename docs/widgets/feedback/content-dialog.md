# ContentDialog

<WidgetHeader category="弹窗与状态反馈" header="<ktui/widgets/content_dialog/content_dialog_logic.hpp>" render-node="RenderContentDialog" style-interface="IContentDialogStyle" since="v2.0 · v2.3 Pluggable" />

WinUI 3 模态确认与表单对话框，支持主/次/关闭三路异步按钮结果回调、柔和背景遮罩与高斯模糊。

## 何时使用

- **推荐使用**：不可逆高危确认（删除、覆盖）、阻塞式登录/配置表单弹窗。
- **替代方案**：非阻塞的轻量操作结果提示请使用 [Toast](/widgets/feedback/toast) 或 [InfoBar](/widgets/feedback/info-bar)。

## 基础示例

```cpp
ktui::ContentDialog("保存未提交的更改？")
    .content("关闭前是否将当前修改写入磁盘？")
    .primary_button("保存")
    .secondary_button("不保存")
    .close_button("取消")
    .dismiss_on_outside_click(true)
    .width(420.0f)
    .on_result([](ktui::ContentDialogResult res) {
        if (res == ktui::ContentDialogResult::Primary) { /* 保存 */ }
    })
    .show();
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

| 回调方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `.on_result(...)` | `Fn<void(ContentDialogResult)>` | 模态对话框点击主/次/取消按钮返回结果的回调 |

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.title(...)` | `std::string` | — | 主标题文案 |
| `.content(...)` | `std::string` | — | 主体文本内容或自定义内容 |
| `.content_widget(...)` | `WidgetPtr` | `nullptr` | 内嵌自定义子控件树 |
| `.child(...)` | `WidgetPtr` | `nullptr` | 内嵌自定义子控件树（别名） |
| `.primary_button_text(...)` | `std::string` | — | 主确认按钮文案 |
| `.primary_button(...)` | `std::string` | — | 主确认按钮文案 |
| `.secondary_button_text(...)` | `std::string` | — | 次要操作按钮文案 |
| `.secondary_button(...)` | `std::string` | — | 次要操作按钮文案 |
| `.close_button_text(...)` | `std::string` | `FrameworkStrings::current().cancel` | 关闭/取消按钮文案 |
| `.close_button(...)` | `std::string` | `FrameworkStrings::current().cancel` | 关闭/取消按钮文案 |
| `.width(...)` | `float` | `420.0f` | 显式宽度（逻辑像素） |
| `.directional_rim(...)` | `bool` | `false` | 是否开启光源方向性高光边框 |
| `.acrylic_grain(...)` | `bool` | `false` | 是否启用亚克力微颗粒噪点质感 |
| `.dismiss_on_outside_click(...)` | `bool` | `false` | 点击遮罩时关闭对话框并返回 None |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(ConcreteStyle&& prototype)` | `ConcreteStyle&& prototype` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `ContentDialogResult` | `None` / `Primary` / `Secondary` / `Close` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IContentDialogStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IContentDialogStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IContentDialogStyle, MyCustomStyle>();
```

## 交互与注意事项

弹出期间自动拦截底层输入，按 `Esc` 会返回 `ContentDialogResult::None`。

默认点击遮罩会保留对话框。使用 `.dismiss_on_outside_click(true)` 或设置 `ContentDialogDesc::dismiss_on_outside_click = true` 后，点击遮罩会触发一次 `ContentDialogResult::None` 并播放退场动画。点击对话框内部空白处不会关闭。

<RelatedLinks :items="[
  { title: 'FileDialog 文件对话框', description: '调用系统原生打开/保存/选目录框', link: '/widgets/feedback/file-dialog' },
  { title: 'Toast 轻通知', description: '右上角非阻塞消息通知', link: '/widgets/feedback/toast' }
]" />
