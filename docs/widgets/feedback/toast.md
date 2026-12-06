# Toast

<WidgetHeader category="弹窗与状态反馈" header="<ktui/widgets/toast/toast_logic.hpp>" render-node="RenderToast" style-interface="IToastStyle" since="v2.0 · v2.3 Pluggable" />

右上角非阻塞轻通知浮层，带语义色图标、自动堆叠与定时淡出。

## 何时使用

- **推荐使用**：保存成功、已复制到剪贴板、后台同步完成等瞬时非打断型反馈。
- **替代方案**：需要长期停留在页面内等待用户处理的告警，请使用 [InfoBar](/widgets/feedback/info-bar)。

## 基础示例

```cpp
ktui::Toast("所有配置已成功写入本地磁盘")
    .title("保存成功")
    .severity(ktui::ToastSeverity::Success)
    .show();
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
| `.title(...)` | `std::string` | — | 主标题文案 |
| `.message(...)` | `std::string` | — | 提示横幅或通知的主体消息内容 |
| `.severity(...)` | `ToastSeverity` | `ToastSeverity::Informational` | 语义严重程度级别（信息 / 成功 / 警告 / 错误） |
| `.placement(...)` | `ToastPlacement` | `ToastPlacement::BottomRight` | 弹出浮层或图标的放置方位 |
| `.duration_sec(...)` | `float` | `3.5f` | 通知或动画持续时间（秒） |
| `.width(...)` | `float` | `340.0f` | 显式宽度（逻辑像素） |
| `.directional_rim(...)` | `bool` | `false` | 是否开启光源方向性高光边框 |
| `.acrylic_grain(...)` | `bool` | `false` | 是否启用亚克力微颗粒噪点质感 |
| `.action_text(...)` | `std::string` | `""` | 内嵌操作按钮文本 |
| `.popup_mode(...)` | `PopupPresentationMode` | `PopupPresentationMode::Auto` | 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

## 关联枚举类型

| 枚举类型 | 可选取值 |
| :--- | :--- |
| `ToastSeverity` | `Informational` / `Success` / `Warning` / `Error` |
| `ToastPlacement` | `BottomRight` / `TopRight` / `BottomCenter` |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `IToastStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::IToastStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::IToastStyle, MyCustomStyle>();
```

## 交互与注意事项

多条 Toast 会自动垂直堆叠并按到达顺序平滑退场。

<RelatedLinks :items="[
  { title: 'InfoBar 状态横幅', description: '页面内嵌持久警示条', link: '/widgets/feedback/info-bar' },
  { title: 'ContentDialog', description: '需要用户明确确认的模态框', link: '/widgets/feedback/content-dialog' }
]" />
