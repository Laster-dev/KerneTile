# 原生文件框、剪贴板与无障碍

KTUI 通过平台抽象层（PAL）桥接各操作系统原生交互能力，同时保持极简默认体积——重量级系统模块均采用编译期按需开启策略。

## 1. OS 原生文件对话框（`FileDialog`）

直接调用 Win32 `IFileDialog` / Linux Portal & GTK / macOS `NSOpenPanel`，支持异步回调：

```cpp
ktui::FileDialogOptions opt;
opt.title = "打开项目文件";
opt.filters = {{"项目文件", "*.ktproj"}, {"所有文件", "*.*"}};

ktui::FileDialog::open_file(opt, [](bool ok, const std::string& path) {
    if (ok) open_project(path);
});
```

提供三个静态方法：`FileDialog::open_file`、`FileDialog::save_file`、`FileDialog::select_folder`。详见 [FileDialog 控件页](/widgets/feedback/file-dialog)。

## 2. 剪贴板（`Clipboard`）

```cpp
ktui::Clipboard::set_text("KerneTile v2.3.0");
std::string content = ktui::Clipboard::get_text();
```

::: tip 可选系统扩展开关（默认 OFF）
为维持默认单文件 ~500–700 KB 的极简体积，以下两个模块默认不编入二进制；按需定义宏即可开启：
- `-DKTUI_ENABLE_RICH_CLIPBOARD=1`：开启 `Clipboard::set_image` 与 `Clipboard::get_files`
- `-DKTUI_ENABLE_SYSTEM_TRAY=1`：开启系统托盘图标与菜单（`SystemTray`）
:::

## 3. 无障碍语义（`a11y`）

KTUI 在 `KTUI/include/ktui/a11y/` 提供跨平台无障碍语义节点抽象，全部核心控件均已上报角色（Role）、名称（Name）、值（Value）与禁用/选中状态，并支持纯键盘 `Tab` / `Space` / `Enter` / 方向键全流程操作。

<RelatedLinks :items="[
  { title: 'FileDialog 对话框参考', description: '查阅 FileDialogOptions 完整字段', link: '/widgets/feedback/file-dialog' },
  { title: 'System & Logging API', description: '查阅 Clipboard 与日志宏参考', link: '/api/system' }
]" />
