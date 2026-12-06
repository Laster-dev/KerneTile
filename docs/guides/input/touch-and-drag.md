# 触控人体工学与拖拽

KTUI 针对触屏笔记本、平板与 Android 手机深度内置了全套触控人体工学机制，并同时支持 **OS 外部文件拖入** 与 **窗内元素拖拽（In-Window Drag & Drop）**。

## 1. 内置触控人体工学（开箱即用）

- **热区自动扩展**：触控输入自动将交互控件命中判定扩展至 `>= 44×44 px`（`hit_test_touch`）。
- **长按右键菜单**：手指静止长按 `480ms` 自动合成 Secondary Click，触发 `ContextMenuArea` / `TextBlock` 复制菜单。
- **惯性滑动随时打断**：`ScrollView`、`VirtualList`、`DataGrid`、`TreeView`、`ComboBox`、`TextArea` 均支持高速惯性滑动中途按下立即定格并无缝续滑，滚动条触控拖拽宽度自动扩展至 `24px`。
- **文本防乱跳与水滴手柄**：`TextBox` / `TextArea` 内置 3.5px 拖拽容差与距离校验多击判定，触控选中文字时在顶层透传浮层渲染水滴形选区/光标拖拽手柄。

## 2. OS 外部文件拖入窗口

通过 `Window::on_files_dropped` 监听操作系统资源管理器拖入的文件路径列表：

```cpp
win->on_files_dropped([&](const std::vector<std::string>& files, ktui::PointF pos) {
    for (const auto& path : files) {
        import_asset(path, pos);
    }
});
```

## 3. 窗内元素拖拽（In-Window Drag & Drop）

在 `RenderBox` 上可直接配置拖拽源与放置目标：

- **拖拽源**：设置 `is_draggable = true`，在 `on_drag_start` 中写入 `ev.payload.mime_type` / 数据并置 `ev.accepted = true`；在 `on_drag_end` 中执行清理或列表重排。
- **放置目标**：设置 `is_drop_target = true`，响应 `on_drag_enter`、`on_drag_over`（置 `ev.accepted = true`）、`on_drag_leave` 与 `on_drop`。

<RelatedLinks :items="[
  { title: 'ScrollView 滚动容器', description: '查阅橡皮筋越界与边缘羽化参数', link: '/widgets/layout/scroll-view' },
  { title: 'Android 平台指南', description: '了解 Android NDK 触控与响应式外壳适配', link: '/platforms/android' }
]" />
