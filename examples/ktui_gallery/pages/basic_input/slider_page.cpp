#include "../gallery_pages.hpp"
#include <cmath>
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

// ==================== Slider ====================
WidgetPtr build_slider_page(GalleryApp& app) {
    auto std_disabled  = std::make_shared<Property<bool>>(false);
    auto std_status    = std::make_shared<Property<std::string>>(
        "输出：" + std::to_string(static_cast<int>(std::round(app.slider_val.get()))) + "%");

    auto tick_status   = std::make_shared<Property<std::string>>("输出：40（步进 10）");
    auto range_status  = std::make_shared<Property<std::string>>("输出：20 - 75");
    auto vert_text     = std::make_shared<Property<std::string>>("音量：65%");
    auto vert_rng_text = std::make_shared<Property<std::string>>("频段：25 - 80 Hz");

    return app.make_scroll_page(VStack {
        page_header(app, "滑块 (Slider)",
                    "WinUI 3 滑块家族，支持连续数值调节、刻度标尺步进吸附、双滑块区间选择 (RangeSlider) 与竖向滑块。"),

        ControlExample {
            .title = "基础连续滑块",
            .content = Slider()
                .range(0.0f, 100.0f)
                .step(1.0f)
                .width(260.0f)
                .on_change([&app, std_status](float v) {
                    const int iv = static_cast<int>(std::round(v));
                    app.slider_text.set("调节数值 (滑块): " + std::to_string(iv) + "%");
                    app.progress_norm.set(v / 100.0f);
                    std_status->set("输出：" + std::to_string(iv) + "%");
                })
                .bind_two_way(app.slider_val)
                .bind(&RenderSlider::set_disabled, std_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, std_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("禁用滑块").bind_two_way(std_disabled),
            .source_code = R"(Slider()
    .range(0.0f, 100.0f)
    .step(1.0f)
    .width(260.0f)
    .on_change([&app, std_status](float v) {
        const int iv = static_cast<int>(std::round(v));
        app.slider_text.set("调节数值 (滑块): " + std::to_string(iv) + "%");
        app.progress_norm.set(v / 100.0f);
        std_status->set("输出：" + std::to_string(iv) + "%");
    })
    .bind_two_way(app.slider_val)
    .bind(&RenderSlider::set_disabled, std_disabled))"
        },

        ControlExample {
            .title = "带刻度标尺的步进滑块",
            .content = Slider(40.0f)
                .range(0.0f, 100.0f)
                .step(10.0f)
                .width(260.0f)
                .tick_frequency(10.0f)
                .show_ticks(true)
                .on_change([tick_status](float v) {
                    tick_status->set("输出：" + std::to_string(static_cast<int>(std::round(v))) + "（步进 10）");
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, tick_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(Slider(40.0f)
    .range(0.0f, 100.0f)
    .step(10.0f)
    .width(260.0f)
    .tick_frequency(10.0f)
    .show_ticks(true)
    .on_change([tick_status](float v) {
        tick_status->set("输出：" + std::to_string(static_cast<int>(std::round(v))) + "（步进 10）");
    }))"
        },

        ControlExample {
            .title = "双滑块区间选择 (RangeSlider)",
            .content = Slider()
                .range(0.0f, 100.0f)
                .step(1.0f)
                .width(260.0f)
                .tick_frequency(20.0f)
                .show_ticks(true)
                .range_values(20.0f, 75.0f)
                .on_range_changed([range_status](float s, float e) {
                    range_status->set("输出：" +
                        std::to_string(static_cast<int>(std::round(s))) + " - " +
                        std::to_string(static_cast<int>(std::round(e))));
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, range_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(Slider()
    .range(0.0f, 100.0f)
    .step(1.0f)
    .width(260.0f)
    .tick_frequency(20.0f)
    .show_ticks(true)
    .range_values(20.0f, 75.0f)
    .on_range_changed([range_status](float s, float e) {
        range_status->set("输出：" +
            std::to_string(static_cast<int>(std::round(s))) + " - " +
            std::to_string(static_cast<int>(std::round(e))));
    }))"
        },

        ControlExample {
            .title = "竖向滑块与竖向区间选择",
            .content = HStack {
                VStack {
                    Slider(65.0f)
                        .range(0.0f, 100.0f)
                        .step(1.0f)
                        .orientation(SliderOrientation::Vertical)
                        .height(140.0f)
                        .on_change([vert_text](float v) {
                            vert_text->set("音量：" + std::to_string(static_cast<int>(std::round(v))) + "%");
                        }),
                    Text()
                        .font_size(12.0f)
                        .bind(&RenderText::set_text, vert_text)
                        .bind(&RenderText::set_color, app.muted_text)
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                VStack {
                    Slider()
                        .range(0.0f, 100.0f)
                        .step(5.0f)
                        .orientation(SliderOrientation::Vertical)
                        .height(140.0f)
                        .tick_frequency(20.0f)
                        .show_ticks(true)
                        .range_values(25.0f, 80.0f)
                        .on_range_changed([vert_rng_text](float s, float e) {
                            vert_rng_text->set("频段：" +
                                std::to_string(static_cast<int>(std::round(s))) + " - " +
                                std::to_string(static_cast<int>(std::round(e))) + " Hz");
                        }),
                    Text()
                        .font_size(12.0f)
                        .bind(&RenderText::set_text, vert_rng_text)
                        .bind(&RenderText::set_color, app.muted_text)
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }
            .align_items(AlignItems::Center)
            .spacing(44.0f),
            .source_code = R"(HStack {
    VStack {
        Slider(65.0f)
            .range(0.0f, 100.0f)
            .step(1.0f)
            .orientation(SliderOrientation::Vertical)
            .height(140.0f)
            .on_change([vert_text](float v) {
                vert_text->set("音量：" + std::to_string(static_cast<int>(std::round(v))) + "%");
            }),
        Text().font_size(12.0f)
            .bind(&RenderText::set_text, vert_text)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Center)
    .spacing(8.0f),
    VStack {
        Slider()
            .range(0.0f, 100.0f)
            .step(5.0f)
            .orientation(SliderOrientation::Vertical)
            .height(140.0f)
            .tick_frequency(20.0f)
            .show_ticks(true)
            .range_values(25.0f, 80.0f)
            .on_range_changed([vert_rng_text](float s, float e) {
                vert_rng_text->set("频段：" +
                    std::to_string(static_cast<int>(std::round(s))) + " - " +
                    std::to_string(static_cast<int>(std::round(e))) + " Hz");
            }),
        Text().font_size(12.0f)
            .bind(&RenderText::set_text, vert_rng_text)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Center)
    .spacing(8.0f)
}
.align_items(AlignItems::Center)
.spacing(44.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
