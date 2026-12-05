#include "../gallery_pages.hpp"
#include <memory>
#include <string>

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

std::string dialog_result_label(ContentDialogResult res) {
    switch (res) {
        case ContentDialogResult::Primary:   return "Primary (确认)";
        case ContentDialogResult::Secondary: return "Secondary (不保存)";
        case ContentDialogResult::Close:     return "Close (取消)";
        default:                             return "None (Esc 关闭)";
    }
}

} // namespace

// ==================== ContentDialog ====================
WidgetPtr build_content_dialog_page(GalleryApp& app) {
    auto with_secondary = std::make_shared<Property<bool>>(true);
    auto use_rim        = std::make_shared<Property<bool>>(true);
    auto confirm_status = std::make_shared<Property<std::string>>(
        app.dialog_status.get().empty() ? "输出：点击按钮打开三按钮确认框" : "输出：" + app.dialog_status.get());

    auto info_status = std::make_shared<Property<std::string>>("输出：等待点击信息提示框");

    auto width_idx    = std::make_shared<Property<int>>(1);
    auto width_status = std::make_shared<Property<std::string>>("输出：当前宽度 430 px（标准）");

    return app.make_scroll_page(VStack {
        page_header(app, "模态对话框 (ContentDialog)",
                    "WinUI 3 模态对话框，具备 1.05x -> 1.00x 缩放弹出动效、高斯软阴影、平滑 Smoke 遮罩与焦点作用域托管，支持 Primary / Secondary / Close 三按钮与 Esc 关闭。"),

        ControlExample {
            .title = "三按钮模态确认框",
            .content = Button("弹出保存确认框...")
                .variant(ButtonVariant::Accent)
                .on_click([&app, with_secondary, use_rim, confirm_status]() {
                    ContentDialog dlg("保存更改?");
                    dlg.content("您对当前 KTUI Gallery 配置进行了修改，是否在离开前保存更改？按 Esc 或点击取消可关闭弹窗。")
                        .primary_button("保存")
                        .close_button("取消")
                        .width(430.0f)
                        .directional_rim(use_rim->get())
                        .on_result([&app, confirm_status](ContentDialogResult res) {
                            const std::string text = "对话框返回: " + dialog_result_label(res);
                            app.dialog_status.set(text);
                            confirm_status->set("输出：" + text);
                        });
                    if (with_secondary->get()) {
                        dlg.secondary_button("不保存");
                    }
                    dlg.show();
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, confirm_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                Checkbox("包含 Secondary 按钮 (不保存)").bind_two_way(with_secondary),
                Checkbox("启用方向性高光边框").bind_two_way(use_rim)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(8.0f),
            .source_code = R"ktui(Button("弹出保存确认框...")
    .variant(ButtonVariant::Accent)
    .on_click([&app, with_secondary, use_rim, confirm_status]() {
        ContentDialog dlg("保存更改?");
        dlg.content("您对当前 KTUI Gallery 配置进行了修改，是否在离开前保存更改？按 Esc 或点击取消可关闭弹窗。")
            .primary_button("保存")
            .close_button("取消")
            .width(430.0f)
            .directional_rim(use_rim->get())
            .on_result([&app, confirm_status](ContentDialogResult res) {
                const std::string text = "对话框返回: " + dialog_result_label(res);
                app.dialog_status.set(text);
                confirm_status->set("输出：" + text);
            });
        if (with_secondary->get()) {
            dlg.secondary_button("不保存");
        }
        dlg.show();
    }))ktui"
        },

        ControlExample {
            .title = "单按钮信息提示框",
            .content = Button("弹出信息提示框...")
                .variant(ButtonVariant::Standard)
                .on_click([&app, info_status]() {
                    ContentDialog("渲染引擎就绪")
                        .content("KerneTile 16x16 瓦片计算着色器、NanoSVG 矢量管线与跨平台触控手势已全部启用。")
                        .primary_button("知道了")
                        .width(390.0f)
                        .on_result([&app, info_status](ContentDialogResult res) {
                            app.dialog_status.set("信息对话框已关闭 (" + dialog_result_label(res) + ")");
                            info_status->set("输出：已确认关闭 (" + dialog_result_label(res) + ")");
                        })
                        .show();
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, info_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"ktui(Button("弹出信息提示框...")
    .variant(ButtonVariant::Standard)
    .on_click([&app, info_status]() {
        ContentDialog("渲染引擎就绪")
            .content("KerneTile 16x16 瓦片计算着色器、NanoSVG 矢量管线与跨平台触控手势已全部启用。")
            .primary_button("知道了")
            .width(390.0f)
            .on_result([&app, info_status](ContentDialogResult res) {
                app.dialog_status.set("信息对话框已关闭 (" + dialog_result_label(res) + ")");
                info_status->set("输出：已确认关闭 (" + dialog_result_label(res) + ")");
            })
            .show();
    }))ktui"
        },

        ControlExample {
            .title = "自定义对话框宽度",
            .content = Button("按所选宽度弹出...")
                .on_click([&app, width_idx, width_status]() {
                    static constexpr float kWidths[] = {340.0f, 430.0f, 540.0f};
                    static constexpr const char* kNames[] = {"紧凑 340px", "标准 430px", "宽幅 540px"};
                    const int idx = std::clamp(width_idx->get(), 0, 2);
                    ContentDialog(std::string("宽度预设 - ") + kNames[idx])
                        .content("ContentDialog 支持通过 .width(...) 指定对话框宽度，并在窗口尺寸缩小时自动安全收缩留白。")
                        .primary_button("确定")
                        .close_button("关闭")
                        .width(kWidths[idx])
                        .on_result([&app, width_status, idx](ContentDialogResult res) {
                            const std::string s = std::string(kNames[idx]) + " 返回: " + dialog_result_label(res);
                            app.dialog_status.set(s);
                            width_status->set("输出：" + s);
                        })
                        .show();
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, width_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {
                SegmentedItem("340px"),
                SegmentedItem("430px"),
                SegmentedItem("540px")
            }
            .selected_index(1)
            .on_change([width_status](int idx) {
                static constexpr const char* kLabels[] = {"340 px（紧凑）", "430 px（标准）", "540 px（宽幅）"};
                if (idx >= 0 && idx < 3) {
                    width_status->set(std::string("输出：当前宽度 ") + kLabels[idx]);
                }
            })
            .bind_two_way(width_idx),
            .source_code = R"(Button("按所选宽度弹出...")
    .on_click([&app, width_idx, width_status]() {
        static constexpr float kWidths[] = {340.0f, 430.0f, 540.0f};
        static constexpr const char* kNames[] = {"紧凑 340px", "标准 430px", "宽幅 540px"};
        const int idx = std::clamp(width_idx->get(), 0, 2);
        ContentDialog(std::string("宽度预设 - ") + kNames[idx])
            .content("ContentDialog 支持通过 .width(...) 指定对话框宽度，并在窗口尺寸缩小时自动安全收缩留白。")
            .primary_button("确定")
            .close_button("关闭")
            .width(kWidths[idx])
            .on_result([&app, width_status, idx](ContentDialogResult res) {
                const std::string s = std::string(kNames[idx]) + " 返回: " + dialog_result_label(res);
                app.dialog_status.set(s);
                width_status->set("输出：" + s);
            })
            .show();
    }))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
