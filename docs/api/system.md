# System & Logging API

头文件：`<ktui/pal/file_dialog.hpp>`、`<ktui/pal/clipboard.hpp>`、`<kernetile/core/log.hpp>`

## `FileDialog`

```cpp
struct FileDialogOptions {
    std::string title;
    std::string default_name;
    std::vector<std::pair<std::string, std::string>> filters;
};

FileDialog::open_file(opt, [](bool ok, const std::string& path) {});
FileDialog::save_file(opt, [](bool ok, const std::string& path) {});
FileDialog::select_folder(opt, [](bool ok, const std::string& dir) {});
```

## `Clipboard`

- `Clipboard::set_text(const std::string& text)`
- `Clipboard::get_text() -> std::string`
- 开启 `-DKTUI_ENABLE_RICH_CLIPBOARD=1` 后额外启用 `set_image(...)` 与 `get_files()`

## 零开销日志宏（`<kernetile/core/log.hpp>`）

```cpp
KT_LOG_INFO("Loaded %zu items", count);
KT_LOG_WARN("GPU fallback active");
KT_LOG_ERR("Failed to open: %s", path.c_str());
```

Release 构建默认完全编译剔除（0 字节开销）；若需在 Release 下临时打开诊断输出，定义 `-DKERNETILE_ENABLE_LOGS` 即可。
