# FileDialog

<WidgetHeader category="弹窗与状态反馈" header="<ktui/pal/file_dialog.hpp>" render-node="OS Native Dialog" since="v1.4" />

跨平台操作系统原生文件与目录选择器（Windows `IFileDialog` / Linux Portal & GTK / macOS `NSOpenPanel`）。

## 何时使用

- **推荐使用**：打开本地文件、另存为导出文件、选择工作区文件夹。
- **替代方案**：应用内自定义确认框或表单弹窗请使用 [ContentDialog](/widgets/feedback/content-dialog)。

## 基础示例

```cpp
ktui::FileDialogOptions opt;
opt.title = "选择要导入的配置文件";
opt.filters = {{"JSON 配置", "*.json"}, {"所有文件", "*.*"}};

ktui::FileDialog::open_file(opt, [](bool accepted, const std::string& path) {
    if (accepted) {
        // 加载 path
    }
});
```

## 属性与回调参考

| 方法 / 构造 | 类型 | 默认值 | 说明 |
| :--- | :--- | :--- | :--- |
| `FileDialog::open_file(opt, cb)` | 静态方法 | — | 弹出原生打开文件对话框 |
| `FileDialog::save_file(opt, cb)` | 静态方法 | — | 弹出原生保存文件对话框 |
| `FileDialog::select_folder(opt, cb)` | 静态方法 | — | 弹出原生目录选择对话框 |
| `FileDialogOptions::title` / `default_name` / `filters` | 配置结构体 | 空 | 对话框标题、默认文件名与扩展名过滤器列表 |

## 交互与注意事项

`FileDialogOptions` 为常规配置结构体，保持聚合初始化风格。

<RelatedLinks :items="[
  { title: '原生文件框与剪贴板指南', description: '了解全部 PAL 系统集成能力', link: '/guides/input/os-integration' }
]" />
