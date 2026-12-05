#include "../gallery_pages.hpp"
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

// Fluent UI 24x24 SVG Path 图标
constexpr const char* kPinSvg =
    "M21.06 9.61 14.39 2.94a1.5 1.5 0 0 0-2.12 0L9.92 5.29a2.25 2.25 0 0 1-1.91.64l-2.34-.3a1.5 1.5 0 0 0-1.25.43l-.67.67a1.5 1.5 0 0 0 0 2.12l4.47 4.47-4.97 4.97a.75.75 0 1 0 1.06 1.06l4.97-4.97 4.47 4.47a1.5 1.5 0 0 0 2.12 0l.67-.67a1.5 1.5 0 0 0 .43-1.25l-.3-2.34a2.25 2.25 0 0 1 .64-1.91l2.35-2.35a1.5 1.5 0 0 0 0-2.12Zm-4.81 2.01a3.75 3.75 0 0 0-1.06 3.19l.3 2.34-8.64-8.64 2.34.3a3.75 3.75 0 0 0 3.19-1.06L13.33 4l5.67 5.67-2.75 1.95Z";

constexpr const char* kHeartSvg =
    "M12.82 5.58a4.75 4.75 0 0 1 6.72 6.72l-6.66 6.66a1.25 1.25 0 0 1-1.76 0l-6.66-6.66a4.75 4.75 0 0 1 6.72-6.72l.82.82.82-.82Zm5.66 1.06a3.25 3.25 0 0 0-4.6 0l-1.35 1.35a.75.75 0 0 1-1.06 0l-1.35-1.35a3.25 3.25 0 1 0-4.6 4.6L12 17.72l6.48-6.48a3.25 3.25 0 0 0 0-4.6Z";

constexpr const char* kBoldSvg =
    "M7 4.75A.75.75 0 0 1 7.75 4h5.03a4.22 4.22 0 0 1 2.66 7.5A4.47 4.47 0 0 1 13.75 20h-6a.75.75 0 0 1-.75-.75V4.75Zm2.5 1.75v4.25h3.15a1.75 1.75 0 0 0 0-3.5l-3.15-.75Zm0 6.5v4.5h4.1a2 2 0 1 0 0-4h-4.1Z";

constexpr const char* kItalicSvg =
    "M10.75 4a.75.75 0 0 0 0 1.5h2.42l-3.9 13H6.75a.75.75 0 0 0 0 1.5h6.5a.75.75 0 0 0 0-1.5h-2.42l3.9-13h2.52a.75.75 0 0 0 0-1.5h-6.5Z";

constexpr const char* kUnderlineSvg =
    "M6.75 4a.75.75 0 0 1 .75.75v6.5a4.5 4.5 0 0 0 9 0v-6.5a.75.75 0 0 1 1.5 0v6.5a6 6 0 0 1-12 0v-6.5A.75.75 0 0 1 6.75 4ZM5.75 19a.75.75 0 0 0 0 1.5h12.5a.75.75 0 0 0 0-1.5H5.75Z";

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

} // namespace

// ==================== ToggleButton ====================
WidgetPtr build_toggle_button_page(GalleryApp& app) {
    auto simple_checked = std::make_shared<Property<bool>>(false);
    auto simple_disabled = std::make_shared<Property<bool>>(false);
    auto simple_status = std::make_shared<Property<std::string>>("输出：关闭");

    auto pin_checked = std::make_shared<Property<bool>>(true);
    auto pin_status = std::make_shared<Property<std::string>>("输出：已固定");

    auto fav_checked = std::make_shared<Property<bool>>(false);
    auto fav_status = std::make_shared<Property<std::string>>("输出：未收藏");

    auto refresh_fmt = [&app]() {
        std::string s;
        if (app.tb_bold.get()) s += "粗体";
        if (app.tb_italic.get()) {
            if (!s.empty()) s += "、";
            s += "斜体";
        }
        if (app.tb_underline.get()) {
            if (!s.empty()) s += "、";
            s += "下划线";
        }
        app.tb_status.set("输出：" + (s.empty() ? "无" : s));
    };
    refresh_fmt();

    return app.make_scroll_page(VStack {
        page_header(app, "切换按钮 (ToggleButton)",
                    "具有选中/未选中双状态的切换按钮，选中时自动切换为主题色高亮态，支持纯文本、图标图形、图文混排与双向绑定。"),

        ControlExample {
            .title = "标准文本切换按钮",
            .content = ToggleButton("切换按钮")
                .on_change([simple_status](bool checked) {
                    simple_status->set(checked ? "输出：开启" : "输出：关闭");
                })
                .bind_two_way(simple_checked)
                .bind(&RenderButton::set_disabled, simple_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, simple_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("禁用按钮").bind_two_way(simple_disabled),
            .source_code = R"(ToggleButton("切换按钮")
    .on_change([simple_status](bool checked) {
        simple_status->set(checked ? "输出：开启" : "输出：关闭");
    })
    .bind_two_way(simple_checked)
    .bind(&RenderButton::set_disabled, simple_disabled))"
        },

        ControlExample {
            .title = "图标与文字切换按钮",
            .content = ToggleButton("固定到任务栏")
                .svg_path(kPinSvg)
                .on_change([pin_status](bool checked) {
                    pin_status->set(checked ? "输出：已固定" : "输出：已取消固定");
                })
                .bind_two_way(pin_checked),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, pin_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(ToggleButton("固定到任务栏")
    .svg_path(kPinSvg)
    .on_change([pin_status](bool checked) {
        pin_status->set(checked ? "输出：已固定" : "输出：已取消固定");
    })
    .bind_two_way(pin_checked))"
        },

        ControlExample {
            .title = "纯图标切换按钮",
            .content = ToggleButton()
                .svg_path(kHeartSvg)
                .image_size(18.0f)
                .on_change([fav_status](bool checked) {
                    fav_status->set(checked ? "输出：已收藏" : "输出：未收藏");
                })
                .bind_two_way(fav_checked),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, fav_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(ToggleButton()
    .svg_path(kHeartSvg)
    .image_size(18.0f)
    .on_change([fav_status](bool checked) {
        fav_status->set(checked ? "输出：已收藏" : "输出：未收藏");
    })
    .bind_two_way(fav_checked))"
        },

        ControlExample {
            .title = "富文本格式切换工具栏",
            .content = HStack {
                ToggleButton()
                    .svg_path(kBoldSvg)
                    .image_size(16.0f)
                    .on_change([refresh_fmt](bool) { refresh_fmt(); })
                    .bind_two_way(app.tb_bold),
                ToggleButton()
                    .svg_path(kItalicSvg)
                    .image_size(16.0f)
                    .on_change([refresh_fmt](bool) { refresh_fmt(); })
                    .bind_two_way(app.tb_italic),
                ToggleButton()
                    .svg_path(kUnderlineSvg)
                    .image_size(16.0f)
                    .on_change([refresh_fmt](bool) { refresh_fmt(); })
                    .bind_two_way(app.tb_underline)
            }
            .align_items(AlignItems::Center)
            .spacing(6.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.tb_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(HStack {
    ToggleButton()
        .svg_path(kBoldSvg)
        .image_size(16.0f)
        .on_change([refresh_fmt](bool) { refresh_fmt(); })
        .bind_two_way(app.tb_bold),
    ToggleButton()
        .svg_path(kItalicSvg)
        .image_size(16.0f)
        .on_change([refresh_fmt](bool) { refresh_fmt(); })
        .bind_two_way(app.tb_italic),
    ToggleButton()
        .svg_path(kUnderlineSvg)
        .image_size(16.0f)
        .on_change([refresh_fmt](bool) { refresh_fmt(); })
        .bind_two_way(app.tb_underline)
}
.align_items(AlignItems::Center)
.spacing(6.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
