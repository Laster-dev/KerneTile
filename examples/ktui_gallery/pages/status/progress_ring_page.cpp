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
        TextBlock(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

} // namespace

// ==================== ProgressRing ====================
WidgetPtr build_progress_ring_page(GalleryApp& app) {
    auto indet_track    = std::make_shared<Property<bool>>(false);
    auto indet_disabled = std::make_shared<Property<bool>>(false);
    auto indet_status   = std::make_shared<Property<std::string>>(
        "输出：不确定旋转加载运行中 | 底轨圆环 隐藏 | 状态 启用");

    auto refresh_indet_status = [indet_track, indet_disabled, indet_status]() {
        indet_status->set(std::string("输出：不确定旋转加载运行中 | 底轨圆环 ") +
                          (indet_track->get() ? "显示" : "隐藏") +
                          (indet_disabled->get() ? " | 状态 禁用" : " | 状态 启用"));
    };

    auto stroke_w   = std::make_shared<Property<float>>(4.0f);
    auto det_track  = std::make_shared<Property<bool>>(true);
    auto det_status = std::make_shared<Property<std::string>>(
        "输出：确定环形进度 " + std::to_string(static_cast<int>(std::round(app.progress_norm.get() * 100.0f))) +
        "% | 线宽 4 px | 底轨圆环 显示");

    auto refresh_det_status = [&app, stroke_w, det_track, det_status]() {
        const int pct = static_cast<int>(std::round(app.progress_norm.get() * 100.0f));
        det_status->set("输出：确定环形进度 " + std::to_string(pct) +
                        "% | 线宽 " + std::to_string(static_cast<int>(std::lround(stroke_w->get()))) + " px" +
                        " | 底轨圆环 " + (det_track->get() ? "显示" : "隐藏"));
    };

    return app.make_scroll_page(VStack {
        page_header(app, "环形进度指示器 (ProgressRing)",
                    "WinUI 3 环形加载圈：支持不确定动态旋转（Round Cap 药丸圆头、零跳变周期衔接）与确定进度渲染、底轨圆环显示控制及线宽调节。"),

        ControlExample {
            .title = "不确定旋转加载 (Indeterminate) 与多尺寸规范",
            .content = HStack {
                VStack {
                    ProgressRing()
                        .indeterminate(true)
                        .size(18.0f)
                        .bind(&RenderProgressRing::set_show_track, indet_track)
                        .bind(&RenderProgressRing::set_disabled, indet_disabled),
                    TextBlock("18px 紧凑").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }
                .align_items(AlignItems::Center)
                .spacing(6.0f),
                VStack {
                    ProgressRing()
                        .indeterminate(true)
                        .size(32.0f)
                        .bind(&RenderProgressRing::set_show_track, indet_track)
                        .bind(&RenderProgressRing::set_disabled, indet_disabled),
                    TextBlock("32px 标准").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }
                .align_items(AlignItems::Center)
                .spacing(6.0f),
                VStack {
                    ProgressRing()
                        .indeterminate(true)
                        .size(54.0f)
                        .bind(&RenderProgressRing::set_show_track, indet_track)
                        .bind(&RenderProgressRing::set_disabled, indet_disabled),
                    TextBlock("54px 大号").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }
                .align_items(AlignItems::Center)
                .spacing(6.0f)
            }
            .align_items(AlignItems::Center)
            .spacing(32.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, indet_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                ToggleSwitch()
                    .label("显示底轨圆环 (show_track)")
                    .checked(false)
                    .on_change([indet_track, refresh_indet_status](bool on) {
                        indet_track->set(on);
                        refresh_indet_status();
                    }),
                ToggleSwitch()
                    .label("禁用状态 (disabled)")
                    .checked(false)
                    .on_change([indet_disabled, refresh_indet_status](bool dis) {
                        indet_disabled->set(dis);
                        refresh_indet_status();
                    })
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .source_code = R"ktui(HStack {
    ProgressRing()
        .indeterminate(true)
        .size(18.0f)
        .bind(&RenderProgressRing::set_show_track, indet_track)
        .bind(&RenderProgressRing::set_disabled, indet_disabled),
    ProgressRing()
        .indeterminate(true)
        .size(32.0f)
        .bind(&RenderProgressRing::set_show_track, indet_track)
        .bind(&RenderProgressRing::set_disabled, indet_disabled),
    ProgressRing()
        .indeterminate(true)
        .size(54.0f)
        .bind(&RenderProgressRing::set_show_track, indet_track)
        .bind(&RenderProgressRing::set_disabled, indet_disabled)
}
.align_items(AlignItems::Center)
.spacing(32.0f))ktui"
        },

        ControlExample {
            .title = "确定环形进度 (Determinate) 与线宽调节",
            .content = HStack {
                ProgressRing(app.progress_norm.get())
                    .indeterminate(false)
                    .size(48.0f)
                    .stroke_width(4.0f)
                    .show_track(true)
                    .bind(app.progress_norm, [](RenderProgressRing& n, float v) { n.set_value(v, true); })
                    .bind(&RenderProgressRing::set_stroke_width, stroke_w)
                    .bind(&RenderProgressRing::set_show_track, det_track),
                TextBlock()
                    .font_size(13.0f)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_text, app.slider_text)
                    .bind(&RenderTextBlock::set_color, app.muted_text)
            }
            .align_items(AlignItems::Center)
            .spacing(18.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, det_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    TextBlock("进度值").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider()
                        .range(0.0f, 100.0f)
                        .step(1.0f)
                        .width(180.0f)
                        .on_change([&app, refresh_det_status](float v) {
                            app.slider_val.set(v);
                            app.slider_text.set("调节数值 (滑块): " + std::to_string(static_cast<int>(std::round(v))) + "%");
                            app.progress_norm.set(v / 100.0f);
                            refresh_det_status();
                        })
                        .bind_two_way(app.slider_val)
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f),
                HStack {
                    TextBlock("圆环线宽").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider(4.0f)
                        .range(2.0f, 8.0f)
                        .step(1.0f)
                        .width(120.0f)
                        .on_change([stroke_w, refresh_det_status](float w) {
                            stroke_w->set(w);
                            refresh_det_status();
                        }),
                    ToggleSwitch()
                        .label("显示底轨")
                        .checked(true)
                        .on_change([det_track, refresh_det_status](bool on) {
                            det_track->set(on);
                            refresh_det_status();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(HStack {
    ProgressRing(app.progress_norm.get())
        .indeterminate(false)
        .size(48.0f)
        .stroke_width(4.0f)
        .show_track(true)
        .bind(app.progress_norm, [](RenderProgressRing& n, float v) { n.set_value(v, true); })
        .bind(&RenderProgressRing::set_stroke_width, stroke_w)
        .bind(&RenderProgressRing::set_show_track, det_track),
    TextBlock()
        .font_size(13.0f)
        .is_text_selection_enabled(true)
        .bind(&RenderTextBlock::set_text, app.slider_text)
        .bind(&RenderTextBlock::set_color, app.muted_text)
}
.align_items(AlignItems::Center)
.spacing(18.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
