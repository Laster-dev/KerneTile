# 指针、键盘与焦点路由

KTUI 的事件派发管线全程零堆分配，在栈上完成命中路径回溯、焦点转移与快捷键分发。

## 1. 指针事件流

当鼠标、触控笔或手指与窗口交互时：
1. 优先命中顶层 `OverlayManager` 浮层（如弹出菜单或模态对话框）；
2. 若未命中浮层，从主渲染树自顶向下执行命中测试（`hit_test` / `hit_test_touch`）；
3. 支持指针捕获（Pointer Capture）：拖动 `Slider`、滚动条或文本选区时，即便指针移出控件边界甚至移出窗口，事件仍持续路由至原控件直至释放。

## 2. 键盘焦点与 `keyboard_initiated` 标志

KTUI 的 `FocusEvent` 携带 `bool keyboard_initiated` 标记，实现媲美原生系统的焦点环体验：
- **键盘导航（`Tab` / `Shift+Tab` / 方向键）**：`keyboard_initiated == true`，控件绘制高对比度焦点环，并通知外层滚动容器自动将焦点项滚动至可视区。
- **鼠标或触控点击**：`keyboard_initiated == false`，控件获得逻辑焦点以接收键盘输入，但不会突兀地弹出焦点外框，也不会强行把已滚动的 `NavigationView` 列表跳回顶部。

## 3. 事件回调中修改树的安全规范

::: warning 严禁在事件链中直接销毁当前节点
切勿在 `RenderBox` 自身的 `on_click` 或 `on_drop` 回调内直接替换/销毁正在派发事件的节点（若后续还需触发 `on_drag_end` 等收尾钩子，会引发悬空访问）。
请通过更新 `State<T>` 驱动属性绑定，或在 `on_drag_end` / `app.dispatcher().post(...)` 中安全重建子树。
:::

<RelatedLinks :items="[
  { title: '触控人体工学与拖拽', description: '了解 44px 触控扩展、长按右键与拖拽 API', link: '/guides/input/touch-and-drag' },
  { title: '原生文件框、剪贴板与无障碍', description: '查阅系统级交互能力集成', link: '/guides/input/os-integration' }
]" />
