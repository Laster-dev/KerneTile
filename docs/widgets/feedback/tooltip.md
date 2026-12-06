# Tooltip

<WidgetHeader category="弹窗与状态反馈" header="<ktui/widgets/tooltip/tooltip_logic.hpp>" render-node="RenderTooltip" style-interface="ITooltipStyle" since="v2.0 · v2.3 Pluggable" />

悬停提示气泡包裹器，鼠标静止悬停超过延迟时间后自动弹出简短功能说明与快捷键提示。

## 何时使用

- **推荐使用**：纯图标按钮、缩写指标或工具栏操作项的简短悬停解释。
- **替代方案**：需要包含交互按钮或引导步骤的气泡，请使用 `KTUI-Extras` 中的 `TeachingTip`。

## 基础示例

```cpp
ktui::Tooltip {
    ktui::Button("同步").variant(ktui::ButtonVariant::Subtle)
}
.text("拉取最新远端变更 (Ctrl+Shift+S)")
.delay_sec(0.45f)
```

<!-- @ktui-auto-api-start -->
## 事件回调参考

本控件无独立交互事件回调。

## 完整链式属性参考

| 属性方法 | 参数类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `.text(...)` | `std::string` | `""` | 显示或编辑的文本内容 |
| `.delay_sec(...)` | `float` | `0.40f` | 悬停弹出提示的延迟时间（秒） |
| `.child(...)` | `WidgetPtr` | `nullptr` | 嵌套的单个子控件 |
| `.popup_mode(...)` | `PopupPresentationMode` | `PopupPresentationMode::Auto` | 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口） |
| `.style<T>()` | `template <ConcreteStyle>` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |
| `.style(StyleT&& proto)` | `StyleT&& proto` | — | 为当前单控件注入自定义 I*Style 样式实现（最高优先级） |

<!-- @ktui-auto-api-end -->

## 可插拔样式（v2.3）

本控件支持通过 `ITooltipStyle` 完全替换测量、绘制与动效实现：

```cpp
// 全局替换默认 Fluent 外观
ktui::use_style<ktui::ITooltipStyle, MyCustomStyle>();

// 或通过 StyleScopeGuard 仅在当前页面/卡片局部生效
ktui::StyleScopeGuard scope;
scope.use<ktui::ITooltipStyle, MyCustomStyle>();
```

## 交互与注意事项

长文本会自动折行并避开窗口边缘防裁切。

<RelatedLinks :items="[
  { title: '浮层与独立弹窗', description: '了解 Tooltip 的 Overlay 呈现机制', link: '/guides/app/overlays-and-popups' }
]" />
