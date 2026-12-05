#include "../gallery_pages.hpp"
#include <algorithm>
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

} // namespace

// ==================== RadioButton ====================
WidgetPtr build_radio_button_page(GalleryApp& app) {
    static const char* kRenderModes[] = {"推荐默认配置", "高刷新率优先 (120 FPS)", "极简省电模式", "已禁用项"};
    static const char* kDensities[]   = {"标准间距", "紧凑间距", "宽松间距"};

    auto v_status = std::make_shared<Property<std::string>>(
        std::string("输出：") + kRenderModes[std::clamp(app.radio_btn_val.get(), 0, 3)]);

    auto h_val = std::make_shared<Property<int>>(0);
    auto h_status = std::make_shared<Property<std::string>>("输出：标准间距");

    return app.make_scroll_page(VStack {
        page_header(app, "单选按钮 (RadioButton)",
                    "经典 WinUI 3 圆形单选按钮组，支持像素对齐同心圆点动效、纵向/横向排布、单项禁用与双向绑定。"),

        ControlExample {
            .title = "纵向单选按钮组（含禁用项）",
            .content = RadioGroup {
                RadioOption("选项 A — 推荐默认配置", 0),
                RadioOption("选项 B — 高刷新率优先 (120 FPS)", 1),
                RadioOption("选项 C — 极简省电模式", 2),
                RadioOption("选项 D — 已禁用项", 3).disabled(true)
            }
            .spacing(8.0f)
            .on_change([v_status](int v) {
                if (v >= 0 && v < 4) {
                    v_status->set(std::string("输出：") + kRenderModes[v]);
                }
            })
            .bind_two_way(app.radio_btn_val),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, v_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"cpp(RadioGroup {
    RadioOption("选项 A — 推荐默认配置", 0),
    RadioOption("选项 B — 高刷新率优先 (120 FPS)", 1),
    RadioOption("选项 C — 极简省电模式", 2),
    RadioOption("选项 D — 已禁用项", 3).disabled(true)
}
.spacing(8.0f)
.on_change([v_status](int v) {
    if (v >= 0 && v < 4) {
        v_status->set(std::string("输出：") + kRenderModes[v]);
    }
})
.bind_two_way(app.radio_btn_val))cpp"
        },

        ControlExample {
            .title = "横向单选按钮组",
            .content = RadioGroup {
                RadioOption("标准", 0),
                RadioOption("紧凑", 1),
                RadioOption("宽松", 2)
            }
            .horizontal(true)
            .spacing(20.0f)
            .on_change([h_status](int v) {
                if (v >= 0 && v < 3) {
                    h_status->set(std::string("输出：") + kDensities[v]);
                }
            })
            .bind_two_way(h_val),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, h_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(RadioGroup {
    RadioOption("标准", 0),
    RadioOption("紧凑", 1),
    RadioOption("宽松", 2)
}
.horizontal(true)
.spacing(20.0f)
.on_change([h_status](int v) {
    if (v >= 0 && v < 3) {
        h_status->set(std::string("输出：") + kDensities[v]);
    }
})
.bind_two_way(h_val))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
