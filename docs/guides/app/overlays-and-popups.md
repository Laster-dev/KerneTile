# 浮层与独立弹窗（Overlay & Popup）

下拉菜单（`ComboBox`）、右键菜单（`MenuFlyout`）、工具提示（`Tooltip`）、模态对话框（`ContentDialog`）与轻通知（`Toast`）均由窗口的 `OverlayManager` 统一调度。

## 两种弹窗呈现模式（`PopupPresentationMode`）

| 模式 | 渲染位置 | 优势与适用场景 |
| :--- | :--- | :--- |
| `PopupPresentationMode::InWindow`（默认） | 当前窗口最顶层 Overlay 渲染层，内置重度高斯背景模糊 | 五端完全一致（含 Web / Android），零操作系统窗口创建开销 |
| `PopupPresentationMode::OsWindow` | 创建独立的非激活操作系统浮窗（OS Popup） | 桌面端小尺寸窗口中，右键菜单或下拉列表可突破宿主窗口边界不被裁切 |

在 `ComboBox`、`ContextMenuArea`、`Tooltip` 中可通过 `.popup_mode(...)` 切换：

```cpp
ktui::ComboBox {
    ktui::ComboBoxItem("选项 A"),
    ktui::ComboBoxItem("选项 B")
}
.popup_mode(ktui::PopupPresentationMode::OsWindow)
```

OS 独立浮窗内置完整的生命周期守护：点击外部区域、宿主窗口失焦、按下 `Esc` 键或拖动宿主窗口时均会自动安全关闭。

## 自定义 `OverlayEntry`

除了使用内置弹窗控件，也可直接构造 `OverlayEntry` 挂载自定义悬浮卡片或非模态面板：

```cpp
ktui::OverlayEntry entry;
entry.id = "inspector_popover";
entry.content = build_popover_card();
entry.global_pos = {260.0f, 140.0f};
entry.dismiss_on_outside_click = true;
entry.is_modal = false;
entry.allow_hit_passthrough = false;
entry.on_dismiss = []() {
    // 浮层关闭时的清理逻辑
};
```

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `id` | `std::string` | 唯一标识，用于防重复弹出或按 ID 主动关闭 |
| `content` | `WidgetPtr` | 浮层内部展示的 Widget 子树 |
| `global_pos` | `PointF` | 浮层左上角在窗口内的全局坐标 |
| `size` | `Vec2` | 可选显式尺寸（为 0 时按内容自适应测量） |
| `center_in_viewport` | `bool` | 是否在窗口视口内居中（模态对话框常用） |
| `is_modal` | `bool` | 是否拦截底层窗口输入并绘制半透明遮罩 |
| `barrier_color` | `Color` | 模态遮罩层背景色 |
| `dismiss_on_outside_click` | `bool` | 点击浮层外部是否自动关闭 |
| `allow_hit_passthrough` | `bool` | 是否允许指针事件穿透到下层窗口（如触控手柄覆盖层） |

<RelatedLinks :items="[
  { title: 'ContentDialog 模态对话框', description: '内置三按钮异步回调模态弹窗', link: '/widgets/feedback/content-dialog' },
  { title: 'MenuFlyout / ContextMenuArea', description: '右键上下文菜单与级联子菜单', link: '/widgets/menus/menu-flyout' },
  { title: 'Toast 轻通知', description: '右上角非阻塞消息提醒', link: '/widgets/feedback/toast' }
]" />
