#include "../gallery_pages.hpp"
#include <algorithm>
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

// ==================== ProgressBar ====================
WidgetPtr build_progress_bar_page(GalleryApp& app) {
    auto state_idx  = std::make_shared<Property<int>>(0);
    auto bar_state  = std::make_shared<Property<ProgressBarState>>(ProgressBarState::Normal);
    auto track_h    = std::make_shared<Property<float>>(3.0f);
    auto bar_dis    = std::make_shared<Property<bool>>(false);
    auto bar_status = std::make_shared<Property<std::string>>(
        "输出：确定进度 " + std::to_string(static_cast<int>(std::round(app.progress_norm.get() * 100.0f))) +
        "% | 状态 Normal | 轨道高 3 px");

    auto refresh_bar_status = [&app, state_idx, track_h, bar_dis, bar_status]() {
        static constexpr const char* kStates[] = {"Normal (正常)", "Paused (暂停)", "Error (错误)"};
        const int pct = static_cast<int>(std::round(app.progress_norm.get() * 100.0f));
        bar_status->set("输出：确定进度 " + std::to_string(pct) + "% | 状态 " +
                        kStates[std::clamp(state_idx->get(), 0, 2)] +
                        " | 轨道高 " + std::to_string(static_cast<int>(std::lround(track_h->get()))) + " px" +
                        (bar_dis->get() ? " | 已禁用" : ""));
    };

    auto indet_disabled = std::make_shared<Property<bool>>(false);
    auto indet_status   = std::make_shared<Property<std::string>>(
        "输出：不确定流光模式运行中 (indeterminate = true)");

    return app.make_scroll_page(VStack {
        page_header(app, "进度条 (ProgressBar)",
                    "WinUI 3 进度条：1px 居中细导轨与 3px 药丸进度滑块，支持平滑确定进度、Normal / Paused / Error 语义状态、可调轨道厚度及不确定循环流光。"),

        ControlExample {
            .title = "确定进度 (Determinate) 与语义状态切换",
            .content = ProgressBar(app.progress_norm.get())
                .width(280.0f)
                .track_height(3.0f)
                .bind(app.progress_norm, [](RenderProgressBar& n, float v) { n.set_value(v, true); })
                .bind(&RenderProgressBar::set_state, bar_state)
                .bind(&RenderProgressBar::set_track_height, track_h)
                .bind(&RenderProgressBar::set_disabled, bar_dis),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, bar_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    TextBlock("进度值").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider()
                        .range(0.0f, 100.0f)
                        .step(1.0f)
                        .width(200.0f)
                        .on_change([&app, refresh_bar_status](float v) {
                            app.slider_val.set(v);
                            app.slider_text.set("调节数值 (滑块): " + std::to_string(static_cast<int>(std::round(v))) + "%");
                            app.progress_norm.set(v / 100.0f);
                            refresh_bar_status();
                        })
                        .bind_two_way(app.slider_val)
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f),
                Wrap {
                    SegmentedControl {
                        SegmentedItem("Normal"),
                        SegmentedItem("Paused"),
                        SegmentedItem("Error")
                    }
                    .on_change([state_idx, bar_state, refresh_bar_status](int idx) {
                        static constexpr ProgressBarState kMap[] = {
                            ProgressBarState::Normal, ProgressBarState::Paused, ProgressBarState::Error
                        };
                        if (idx >= 0 && idx < 3) {
                            state_idx->set(idx);
                            bar_state->set(kMap[idx]);
                            refresh_bar_status();
                        }
                    })
                    .bind_two_way(state_idx),
                    ToggleSwitch()
                        .label("加粗轨道 (6 px)")
                        .checked(false)
                        .on_change([track_h, refresh_bar_status](bool bold) {
                            track_h->set(bold ? 6.0f : 3.0f);
                            refresh_bar_status();
                        }),
                    Checkbox("禁用")
                        .on_change([refresh_bar_status](bool) { refresh_bar_status(); })
                        .bind_two_way(bar_dis)
                }
                .spacing(12.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(ProgressBar(app.progress_norm.get())
    .width(280.0f)
    .track_height(3.0f)
    .bind(app.progress_norm, [](RenderProgressBar& n, float v) { n.set_value(v, true); })
    .bind(&RenderProgressBar::set_state, bar_state)
    .bind(&RenderProgressBar::set_track_height, track_h)
    .bind(&RenderProgressBar::set_disabled, bar_dis))ktui"
        },

        ControlExample {
            .title = "不确定循环流光进度 (Indeterminate)",
            .content = VStack {
                ProgressBar()
                    .indeterminate(true)
                    .width(280.0f)
                    .bind(&RenderProgressBar::set_disabled, indet_disabled),
                ProgressBar()
                    .indeterminate(true)
                    .state(ProgressBarState::Paused)
                    .width(280.0f)
                    .bind(&RenderProgressBar::set_disabled, indet_disabled),
                ProgressBar()
                    .indeterminate(true)
                    .state(ProgressBarState::Error)
                    .width(280.0f)
                    .bind(&RenderProgressBar::set_disabled, indet_disabled)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(10.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, indet_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("禁用流光动画")
                .on_change([indet_status](bool dis) {
                    indet_status->set(dis
                        ? "输出：流光进度条已处于禁用状态 (disabled = true)"
                        : "输出：不确定流光模式运行中 (indeterminate = true)");
                })
                .bind_two_way(indet_disabled),
            .source_code = R"ktui(VStack {
    ProgressBar()
        .indeterminate(true)
        .width(280.0f)
        .bind(&RenderProgressBar::set_disabled, indet_disabled),
    ProgressBar()
        .indeterminate(true)
        .state(ProgressBarState::Paused)
        .width(280.0f)
        .bind(&RenderProgressBar::set_disabled, indet_disabled),
    ProgressBar()
        .indeterminate(true)
        .state(ProgressBarState::Error)
        .width(280.0f)
        .bind(&RenderProgressBar::set_disabled, indet_disabled)
}
.align_items(AlignItems::FlexStart)
.spacing(10.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
