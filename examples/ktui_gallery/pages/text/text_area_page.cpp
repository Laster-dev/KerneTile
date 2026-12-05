#include "../gallery_pages.hpp"
#include <algorithm>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        TextBlock(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

size_t count_lines(const std::string& s) noexcept {
    if (s.empty()) return 1;
    return static_cast<size_t>(std::count(s.begin(), s.end(), '\n')) + 1;
}

} // namespace

// ==================== TextArea ====================
WidgetPtr build_text_area_page(GalleryApp& app) {
    State<bool> is_disabled{false};
    State<bool> smooth_caret{true};

    return app.make_scroll_page(VStack {
        page_header(app, "TextArea",
                    "WinUI 3 多行文本编辑器：支持 Enter 换行、UAX #14 自动折行、方向键跨行光标定位、撤销重做、剪贴板、中文 IME 与内置垂直滚动条。"),

        // 1. 交互式多行编辑、状态切换与快捷填充
        ControlExample {
            .title = "多行文本编辑、换行统计与状态切换",
            .content = TextArea()
                .placeholder("在此输入多行内容（按 Enter 换行）...")
                .header("文档备注")
                .height(148.0f)
                .on_change([&app](const std::string& v) {
                    app.textarea_status.set(
                        "输出：共 " + std::to_string(count_lines(v)) + " 逻辑行 | " +
                        std::to_string(v.size()) + " 字节");
                })
                .bind_two_way(app.textarea_val)
                .bind(&RenderTextArea::set_disabled, is_disabled)
                .bind(&RenderTextArea::set_smooth_caret, smooth_caret),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, app.textarea_status)
                .bind(&RenderTextBlock::set_color, app.accent_text),
            .options = VStack {
                ToggleSwitch().label("平滑光标动画 (smooth_caret)").bind_two_way(smooth_caret),
                ToggleSwitch().label("禁用编辑 (disabled)").bind_two_way(is_disabled),
                Wrap {
                    Button("填充长日志模板")
                        .on_click([&app]() {
                            static const std::string kSample =
                                "[2026-12-05] KerneTile Renderer Ready\n"
                                "Tile Grid: 16x16 dirty culling active\n"
                                "支持多行选区、Ctrl+Z 撤销与滚轮上下滚动浏览超长文本内容。\n"
                                "Line 4: UAX #14 CJK + ASCII mixed wrapping check.\n"
                                "Line 5: Smooth scrollbar auto-hide & thumb drag.\n"
                                "Line 6: End of log.";
                            app.textarea_val.set(kSample);
                            app.textarea_status.set(
                                "输出：共 " + std::to_string(count_lines(kSample)) + " 逻辑行 | " +
                                std::to_string(kSample.size()) + " 字节");
                        }),
                    Button("清空")
                        .on_click([&app]() {
                            app.textarea_val.set("");
                            app.textarea_status.set("输出：已清空 (1 逻辑行 | 0 字节)");
                        })
                }
                .spacing(8.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(10.0f),
            .source_code = R"ktui(State<bool> is_disabled{false};
State<bool> smooth_caret{true};

TextArea()
    .placeholder("在此输入多行内容（按 Enter 换行）...")
    .header("文档备注")
    .height(148.0f)
    .on_change([&](const std::string& v) {
        status.set("字节数: " + std::to_string(v.size()));
    })
    .bind_two_way(textarea_val)
    .bind(&RenderTextArea::set_disabled, is_disabled)
    .bind(&RenderTextArea::set_smooth_caret, smooth_caret);)ktui"
        },

        // 2. 禁用态与长文本滚动条展示
        ControlExample {
            .title = "配置预览与禁用态展示 (Scrollable & Disabled)",
            .content = TextArea(
                "{\n"
                "  \"renderer\": \"kernetile_tile_16x16\",\n"
                "  \"dithering\": true,\n"
                "  \"pixelSnapping\": true,\n"
                "  \"backdrop\": \"MicaAlt\",\n"
                "  \"note\": \"该多行编辑框处于 disabled=true 不可编辑状态，仍保留清晰对比度与圆角外框。\"\n"
                "}")
                .header("只读配置快照 (disabled = true)")
                .height(124.0f)
                .disabled(true),
            .source_code = R"ktui(TextArea(
    "{\n"
    "  \"renderer\": \"kernetile_tile_16x16\",\n"
    "  \"dithering\": true,\n"
    "  \"pixelSnapping\": true,\n"
    "  \"backdrop\": \"MicaAlt\"\n"
    "}")
    .header("只读配置快照 (disabled = true)")
    .height(124.0f)
    .disabled(true);)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
