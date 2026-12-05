#include "../gallery_pages.hpp"
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        Text(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

std::string extract_filename(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    return (pos == std::string::npos) ? path : path.substr(pos + 1);
}

} // namespace

// ==================== 原生文件 / 文件夹对话框 (系统能力) ====================
WidgetPtr build_file_dialog_page(GalleryApp& app) {
    auto filter_idx  = std::make_shared<Property<int>>(0);
    auto open_status = std::make_shared<Property<std::string>>("输出：等待调用系统文件打开对话框");
    auto save_status = std::make_shared<Property<std::string>>("输出：演示导出默认文件名 kernetile_export.txt");

    auto owner_hwnd = [&app]() -> void* {
        if (app.window && app.window->platform_window()) {
            return app.window->platform_window()->get_native_handle();
        }
        return nullptr;
    };

    auto apply_result = [&app](const char* action_name,
                               const std::shared_ptr<Property<std::string>>& local_status,
                               const FileDialogResult& res) {
        if (!res.accepted || res.paths.empty()) {
            const std::string msg = std::string(action_name) + ": 用户已取消选择";
            app.file_dialog_status.set(msg);
            if (local_status) local_status->set("输出：" + msg);
            return;
        }
        const std::string msg = std::string(action_name) + ": 已确认选择 " +
                                std::to_string(res.paths.size()) + " 项";
        app.file_dialog_status.set(msg);
        if (local_status) {
            local_status->set("输出：已选 " + std::to_string(res.paths.size()) +
                              " 项 (" + extract_filename(res.first_path()) + ")");
        }
        std::string list;
        for (size_t i = 0; i < res.paths.size(); ++i) {
            if (i > 0) list += "\n";
            list += std::to_string(i + 1) + ". " + res.paths[i];
        }
        app.file_dialog_result.set(list);
        Toast("已选中 " + std::to_string(res.paths.size()) + " 项: " + extract_filename(res.first_path()))
            .title(action_name)
            .severity(ToastSeverity::Success)
            .show();
    };

    auto build_open_filters = [filter_idx]() -> std::vector<FileFilter> {
        if (filter_idx->get() == 1) {
            return {
                {"图像文件", "*.bmp;*.png;*.jpg;*.gif;*.svg"},
                {"所有文件", "*.*"}
            };
        }
        return {
            {"图像文件", "*.bmp;*.png;*.jpg;*.svg"},
            {"C++ 源代码", "*.cpp;*.hpp;*.h;*.cmake"},
            {"所有文件", "*.*"}
        };
    };

    return app.make_scroll_page(VStack {
        page_header(app, "原生文件对话框 (FileDialog)",
                    "跨平台操作系统原生文件与目录选择器（Win32 COM IFileOpenDialog / IFileSaveDialog，按需延迟加载 shell32.dll；Linux zenity / kdialog；macOS NSOpenPanel；Web <input type=\"file\">；Headless Mock 可测）。"),

        ControlExample {
            .title = "打开文件对话框（单选 / 多选与扩展名筛选）",
            .content = HStack {
                Button("打开单个文件...")
                    .variant(ButtonVariant::Accent)
                    .on_click([owner_hwnd, apply_result, build_open_filters, open_status]() {
                        FileDialogOptions opt;
                        opt.kind = FileDialogKind::OpenFile;
                        opt.title = "选择单个文件";
                        opt.owner_window_handle = owner_hwnd();
                        opt.filters = build_open_filters();
                        FileDialog::open_file(opt, [apply_result, open_status](const FileDialogResult& res) {
                            apply_result("打开单个文件", open_status, res);
                        });
                    }),
                Button("多选文件...")
                    .on_click([owner_hwnd, apply_result, build_open_filters, open_status]() {
                        FileDialogOptions opt;
                        opt.kind = FileDialogKind::OpenMultipleFiles;
                        opt.title = "选择一个或多个文件";
                        opt.owner_window_handle = owner_hwnd();
                        opt.filters = build_open_filters();
                        FileDialog::open_file(opt, [apply_result, open_status](const FileDialogResult& res) {
                            apply_result("多选文件", open_status, res);
                        });
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(10.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, open_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {
                SegmentedItem("常用全部类型"),
                SegmentedItem("仅图像资源")
            }
            .selected_index(0)
            .bind_two_way(filter_idx),
            .source_code = R"(HStack {
    Button("打开单个文件...")
        .variant(ButtonVariant::Accent)
        .on_click([owner_hwnd, apply_result, build_open_filters, open_status]() {
            FileDialogOptions opt;
            opt.kind = FileDialogKind::OpenFile;
            opt.title = "选择单个文件";
            opt.owner_window_handle = owner_hwnd();
            opt.filters = build_open_filters();
            FileDialog::open_file(opt, [apply_result, open_status](const FileDialogResult& res) {
                apply_result("打开单个文件", open_status, res);
            });
        }),
    Button("多选文件...")
        .on_click([owner_hwnd, apply_result, build_open_filters, open_status]() {
            FileDialogOptions opt;
            opt.kind = FileDialogKind::OpenMultipleFiles;
            opt.title = "选择一个或多个文件";
            opt.owner_window_handle = owner_hwnd();
            opt.filters = build_open_filters();
            FileDialog::open_file(opt, [apply_result, open_status](const FileDialogResult& res) {
                apply_result("多选文件", open_status, res);
            });
        })
}
.align_items(AlignItems::Center)
.spacing(10.0f))"
        },

        ControlExample {
            .title = "保存文件对话框（带默认文件名与导出数据）",
            .content = Button("保存文件...")
                .on_click([owner_hwnd, apply_result, save_status]() {
                    FileDialogOptions opt;
                    opt.kind = FileDialogKind::SaveFile;
                    opt.title = "选择保存位置（演示模式不会覆盖磁盘）";
                    opt.default_name = "kernetile_export.txt";
                    opt.owner_window_handle = owner_hwnd();
                    opt.filters = {
                        {"文本文档", "*.txt"},
                        {"JSON 数据", "*.json"},
                        {"所有文件", "*.*"}
                    };
                    const std::string demo_content = "Exported from KerneTile KTUI Gallery\n";
                    opt.save_bytes.assign(demo_content.begin(), demo_content.end());
                    FileDialog::save_file(opt, [apply_result, save_status](const FileDialogResult& res) {
                        apply_result("保存文件", save_status, res);
                    });
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, save_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(Button("保存文件...")
    .on_click([owner_hwnd, apply_result, save_status]() {
        FileDialogOptions opt;
        opt.kind = FileDialogKind::SaveFile;
        opt.title = "选择保存位置（演示模式不会覆盖磁盘）";
        opt.default_name = "kernetile_export.txt";
        opt.owner_window_handle = owner_hwnd();
        opt.filters = {
            {"文本文档", "*.txt"},
            {"JSON 数据", "*.json"},
            {"所有文件", "*.*"}
        };
        const std::string demo_content = "Exported from KerneTile KTUI Gallery\n";
        opt.save_bytes.assign(demo_content.begin(), demo_content.end());
        FileDialog::save_file(opt, [apply_result, save_status](const FileDialogResult& res) {
            apply_result("保存文件", save_status, res);
        });
    }))"
        },

        ControlExample {
            .title = "选择文件夹与返回路径记录",
            .content = VStack {
                HStack {
                    Button("选择文件夹...")
                        .on_click([owner_hwnd, apply_result]() {
                            FileDialogOptions opt;
                            opt.kind = FileDialogKind::SelectFolder;
                            opt.title = "选择目标目录";
                            opt.owner_window_handle = owner_hwnd();
                            FileDialog::select_folder(opt, [apply_result](const FileDialogResult& res) {
                                apply_result("选择文件夹", nullptr, res);
                            });
                        }),
                    Text("最近返回路径列表：")
                        .font_size(12.5f)
                        .bind(&RenderText::set_color, app.muted_text)
                }
                .align_items(AlignItems::Center)
                .spacing(12.0f),
                Box {
                    Text()
                        .font_size(12.0f)
                        .overflow(TextOverflow::Wrap)
                        .bind(&RenderText::set_text, app.file_dialog_result)
                        .bind(&RenderText::set_color, app.muted_text)
                }
                .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
                .border(Color{1.0f, 1.0f, 1.0f, 0.08f}, 1.0f)
                .corner_radius(6.0f)
                .padding(10.0f, 12.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.file_dialog_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Button("复制结果")
                    .size(ButtonSize::Compact)
                    .on_click([&app]() {
                        Clipboard::set_text(app.file_dialog_result.get());
                        Toast("路径结果已复制").title("已复制到剪贴板").severity(ToastSeverity::Success).show();
                    }),
                Button("清空")
                    .size(ButtonSize::Compact)
                    .on_click([&app]() {
                        app.file_dialog_status.set("已清空选择记录");
                        app.file_dialog_result.set("尚未选择任何文件或目录");
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"(VStack {
    HStack {
        Button("选择文件夹...")
            .on_click([owner_hwnd, apply_result]() {
                FileDialogOptions opt;
                opt.kind = FileDialogKind::SelectFolder;
                opt.title = "选择目标目录";
                opt.owner_window_handle = owner_hwnd();
                FileDialog::select_folder(opt, [apply_result](const FileDialogResult& res) {
                    apply_result("选择文件夹", nullptr, res);
                });
            }),
        Text("最近返回路径列表：")
            .font_size(12.5f)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Center)
    .spacing(12.0f),
    Box {
        Text()
            .font_size(12.0f)
            .overflow(TextOverflow::Wrap)
            .bind(&RenderText::set_text, app.file_dialog_result)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
    .border(Color{1.0f, 1.0f, 1.0f, 0.08f}, 1.0f)
    .corner_radius(6.0f)
    .padding(10.0f, 12.0f)
}
.align_items(AlignItems::Stretch)
.spacing(10.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
