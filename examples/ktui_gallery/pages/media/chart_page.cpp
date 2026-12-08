#include "../gallery_pages.hpp"
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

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

std::vector<ChartSeries> make_waveform_series(int preset, float phase) {
    constexpr int kSamples = 72;
    ChartSeries s1;
    ChartSeries s2;
    s1.stroke_width(2.2f).fill_area(true);
    s2.stroke_width(1.8f).fill_area(false);

    if (preset == 0) {
        s1.name("基波 + 谐波信号");
        s2.name("包络参考波");
        for (int i = 0; i < kSamples; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSamples - 1);
            const float x = t * 6.283185f * 2.5f + phase;
            s1.values().push_back(std::sin(x) * 0.72f + std::sin(x * 3.0f) * 0.24f);
            s2.values().push_back(std::cos(x * 0.75f) * 0.55f);
        }
    } else if (preset == 1) {
        s1.name("阻尼震荡脉冲");
        s2.name("相位正交波");
        for (int i = 0; i < kSamples; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSamples - 1);
            const float env = std::exp(-t * 2.2f);
            const float x = t * 6.283185f * 4.0f + phase;
            s1.values().push_back(std::sin(x) * env);
            s2.values().push_back(std::cos(x) * env * 0.65f);
        }
    } else {
        s1.name("GPU 帧耗时 (ms)");
        s2.name("CPU 布局耗时 (ms)");
        for (int i = 0; i < kSamples; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kSamples - 1);
            const float x = t * 6.283185f * 3.0f + phase;
            s1.values().push_back(1.8f + 0.55f * std::sin(x) + 0.25f * std::cos(x * 2.3f));
            s2.values().push_back(0.65f + 0.20f * std::sin(x * 1.4f + 0.8f));
        }
    }
    return {std::move(s1), std::move(s2)};
}

} // namespace

// ==================== Chart 数据可视化图表 ====================
WidgetPtr build_chart_page(GalleryApp& app) {
    struct ChartPageState {
        Property<bool> fps_live{true};
        Property<bool> fps_show_grid{true};
        Property<std::string> fps_readout{"输出：实时帧率 -- FPS | 帧耗时 -- ms | 平滑均值 -- FPS"};
        float fps_accum_dt{0.0f};
        int fps_accum_frames{0};
        float fps_text_accum{0.0f};
        float fps_ema{60.0f};

        Property<int> wave_preset{0};
        Property<int> wave_mode_idx{0};
        Property<ChartType> wave_type{ChartType::Waveform};
        Property<bool> wave_points{false};
        float wave_target_phase{0.0f};
        SpringSolver wave_phase_spring{0.0f, SpringConfig(180.0f, 28.0f)};
        Property<bool> wave_phase_animating{false};
        Property<std::vector<ChartSeries>> wave_series{make_waveform_series(0, 0.0f)};
        Property<std::string> wave_status{"输出：复合谐波 | 模式 Waveform (平滑贝塞尔) | 相位 0°"};

        Property<int> bar_preset{0};
        Property<std::vector<ChartSeries>> bar_series{{
            ChartSeries("空载帧率",   {240.0f, 232.0f, 225.0f, 120.0f, 144.0f}),
            ChartSeries("千图元满载", {198.0f, 186.0f, 180.0f, 96.0f,  88.0f})
        }};
        Property<std::string> bar_status{"输出：场景 1 (桌面高刷对比，悬停柱体查看各平台读数)"};

        Property<int> pie_mode_idx{0};
        Property<ChartType> pie_type{ChartType::Donut};
        Property<float> donut_ratio{0.56f};
        int pie_preset{0};
        Property<std::vector<ChartSlice>> pie_slices{{
            ChartSlice("字形图集", 2.4f),
            ChartSlice("帧缓冲",   4.8f),
            ChartSlice("瓦片分箱", 1.2f),
            ChartSlice("场景树",   1.6f),
            ChartSlice("其他资源", 0.8f)
        }};
        Property<std::string> pie_status{"输出：Donut 环形图 (内径比 56%) | 悬停扇区自动弹出占比与数值"};
    };
    auto st = std::make_shared<ChartPageState>();

    std::vector<std::string> wave_labels;
    wave_labels.reserve(72);
    for (int i = 0; i < 72; ++i) {
        wave_labels.push_back(std::to_string(i * 2) + "ms");
    }

    auto refresh_wave_status = [st]() {
        static constexpr const char* kPresets[] = {"复合谐波", "阻尼震荡", "帧耗时曲线"};
        const int deg = static_cast<int>(std::lround(st->wave_target_phase * 180.0f / 3.14159265f));
        st->wave_status.set(std::string("输出：") + kPresets[std::clamp(st->wave_preset.get(), 0, 2)] +
                            (st->wave_mode_idx.get() == 0 ? " | 模式 Waveform (平滑曲线)" : " | 模式 Line + 采样点") +
                            " | 目标相位 " + std::to_string(deg) + "°");
    };

    return app.make_scroll_page(VStack {
        page_header(app, "数据可视化图表 (Chart)",
                    "原生支持实时流式波形、平滑波形图 (Waveform)、折线图 (Line)、柱形图 (Bar) 与扇形/环形图 (Pie / Donut)，支持弹簧形变过渡与悬停准星读数。"),

        ControlExample {
            .title = "实时流式帧率波形 (ChartType::Waveform + push_stream_sample)",
            .content = Chart(ChartType::Waveform)
                .title("实时帧率波形 (Live FPS / 真实渲染帧率监控)")
                .series({
                    ChartSeries("实时帧率 (FPS)", std::vector<float>(81, 60.0f))
                        .stroke_width(2.2f)
                        .fill_area(true),
                    ChartSeries("平滑均值 (EMA)", std::vector<float>(81, 60.0f))
                        .stroke_width(1.6f)
                        .fill_area(false)
                })
                .height(210.0f)
                .show_grid(true)
                .show_legend(true)
                .show_tooltip(true)
                .y_range(0.0f, 180.0f)
                .live(true)
                .on_tick([st](RenderChart& chart, float dt) {
                    constexpr float kSamplePeriod = 0.06f;
                    st->fps_accum_dt += dt;
                    st->fps_accum_frames += 1;
                    st->fps_text_accum += dt;
                    int pushed = 0;
                    while (st->fps_accum_dt >= kSamplePeriod && pushed < 3) {
                        const float period_dt = std::max(kSamplePeriod, st->fps_accum_dt);
                        const float inst_fps = std::clamp(
                            static_cast<float>(st->fps_accum_frames) / std::max(0.001f, period_dt),
                            1.0f, 500.0f);
                        st->fps_ema = st->fps_ema * 0.86f + inst_fps * 0.14f;
                        chart.push_stream_sample(0, inst_fps, 81);
                        chart.push_stream_sample(1, st->fps_ema, 81);
                        if (st->fps_text_accum >= 0.25f) {
                            char buf[128];
                            std::snprintf(buf, sizeof(buf),
                                          "输出：实时帧率 %.1f FPS | 帧耗时 %.2f ms | 平滑均值 %.1f FPS",
                                          inst_fps, 1000.0f / std::max(1.0f, inst_fps), st->fps_ema);
                            st->fps_readout.set(buf);
                            st->fps_text_accum = 0.0f;
                        }
                        st->fps_accum_dt -= kSamplePeriod;
                        st->fps_accum_frames = 0;
                        ++pushed;
                    }
                    if (st->fps_accum_dt >= kSamplePeriod) {
                        st->fps_accum_dt = std::fmod(st->fps_accum_dt, kSamplePeriod);
                    }
                    chart.set_stream_scroll_phase(st->fps_accum_dt / kSamplePeriod);
                })
                .bind(&RenderChart::set_live, st->fps_live)
                .bind(&RenderChart::set_show_grid, st->fps_show_grid),
            .output = TextBlock()
                .font_size(12.5f)
                .tabular_nums(true)
                .bind(&RenderTextBlock::set_text, st->fps_readout)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                ToggleSwitch()
                    .checked(true)
                    .label("实时流式采样 (live)")
                    .bind_two_way(st->fps_live),
                ToggleSwitch()
                    .checked(true)
                    .label("显示坐标网格")
                    .bind_two_way(st->fps_show_grid)
            }
            .align_items(AlignItems::Center)
            .spacing(16.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Chart(ChartType::Waveform)
    .title("实时帧率波形 (Live FPS / 真实渲染帧率监控)")
    .series({
        ChartSeries("实时帧率 (FPS)", std::vector<float>(81, 60.0f))
            .stroke_width(2.2f)
            .fill_area(true),
        ChartSeries("平滑均值 (EMA)", std::vector<float>(81, 60.0f))
            .stroke_width(1.6f)
            .fill_area(false)
    })
    .height(210.0f)
    .show_grid(true)
    .show_legend(true)
    .show_tooltip(true)
    .y_range(0.0f, 180.0f)
    .live(true)
    .on_tick([st](RenderChart& chart, float dt) {
        constexpr float kSamplePeriod = 0.06f;
        st->fps_accum_dt += dt;
        st->fps_accum_frames += 1;
        if (st->fps_accum_dt >= kSamplePeriod) {
            const float inst_fps = std::clamp(
                static_cast<float>(st->fps_accum_frames) / std::max(0.001f, st->fps_accum_dt),
                1.0f, 500.0f);
            st->fps_ema = st->fps_ema * 0.86f + inst_fps * 0.14f;
            chart.push_stream_sample(0, inst_fps, 81);
            chart.push_stream_sample(1, st->fps_ema, 81);
            st->fps_accum_dt = std::fmod(st->fps_accum_dt, kSamplePeriod);
            st->fps_accum_frames = 0;
        }
        chart.set_stream_scroll_phase(st->fps_accum_dt / kSamplePeriod);
    })
    .bind(&RenderChart::set_live, st->fps_live)
    .bind(&RenderChart::set_show_grid, st->fps_show_grid))ktui"
        },

        ControlExample {
            .title = "波形图 / 折线图切换与弹簧相位过渡 (Waveform / Line)",
            .content = Chart(ChartType::Waveform)
                .title("波形图 / 折线图 (悬停查看实时采样点读数)")
                .x_labels(wave_labels)
                .series(st->wave_series.get())
                .height(240.0f)
                .show_grid(true)
                .show_legend(true)
                .show_tooltip(true)
                .interactive_zoom(true)
                .live(false)
                .on_tick([st](RenderChart& chart, float dt) {
                    st->wave_phase_spring.update(dt);
                    chart.set_series_immediate(make_waveform_series(st->wave_preset.get(), st->wave_phase_spring.value()));
                    if (st->wave_phase_spring.is_settled()) {
                        st->wave_phase_animating.set(false);
                    }
                })
                .bind(&RenderChart::set_type, st->wave_type)
                .bind(&RenderChart::set_show_points, st->wave_points)
                .bind(&RenderChart::set_series, st->wave_series)
                .bind(&RenderChart::set_live, st->wave_phase_animating),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, st->wave_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Wrap {
                SegmentedControl {
                    SegmentedItem("复合谐波"),
                    SegmentedItem("阻尼震荡"),
                    SegmentedItem("帧耗时曲线")
                }
                .on_change([st, refresh_wave_status](int idx) {
                    st->wave_series.set(make_waveform_series(idx, st->wave_phase_spring.value()));
                    refresh_wave_status();
                })
                .bind_two_way(st->wave_preset),
                SegmentedControl {
                    SegmentedItem("平滑波形"),
                    SegmentedItem("折线节点")
                }
                .on_change([st, refresh_wave_status](int idx) {
                    st->wave_type.set(idx == 0 ? ChartType::Waveform : ChartType::Line);
                    st->wave_points.set(idx == 1);
                    refresh_wave_status();
                })
                .bind_two_way(st->wave_mode_idx),
                Button("步进相位 +45°")
                    .variant(ButtonVariant::Standard)
                    .on_click([st, refresh_wave_status]() {
                        st->wave_target_phase += 0.785398f;
                        st->wave_phase_spring.rebind(st->wave_phase_spring.value(),
                                                     st->wave_phase_spring.velocity(),
                                                     st->wave_target_phase);
                        st->wave_phase_animating.set(true);
                        refresh_wave_status();
                    })
            }
            .spacing(10.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Chart(ChartType::Waveform)
    .title("波形图 / 折线图 (悬停查看实时采样点读数)")
    .x_labels(wave_labels)
    .series(st->wave_series.get())
    .height(240.0f)
    .show_grid(true)
    .show_legend(true)
    .show_tooltip(true)
    .live(false)
    .on_tick([st](RenderChart& chart, float dt) {
        st->wave_phase_spring.update(dt);
        chart.set_series_immediate(make_waveform_series(st->wave_preset.get(), st->wave_phase_spring.value()));
        if (st->wave_phase_spring.is_settled()) st->wave_phase_animating.set(false);
    })
    .bind(&RenderChart::set_type, st->wave_type)
    .bind(&RenderChart::set_show_points, st->wave_points)
    .bind(&RenderChart::set_series, st->wave_series)
    .bind(&RenderChart::set_live, st->wave_phase_animating))ktui"
        },

        ControlExample {
            .title = "分组柱形图对比与数据切换 (ChartType::Bar)",
            .content = Chart(ChartType::Bar)
                .title("柱形图 - 各平台帧率对比 (FPS)")
                .x_labels({"D3D12", "Vulkan", "Metal", "WebGL", "CPU GDI"})
                .series(st->bar_series.get())
                .height(224.0f)
                .show_grid(true)
                .show_legend(true)
                .show_tooltip(true)
                .bind(&RenderChart::set_series, st->bar_series),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, st->bar_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {
                SegmentedItem("桌面高刷"),
                SegmentedItem("移动节能"),
                SegmentedItem("极致超频")
            }
            .on_change([st](int idx) {
                if (idx == 0) {
                    st->bar_series.set({
                        ChartSeries("空载帧率",   {240.0f, 232.0f, 225.0f, 120.0f, 144.0f}),
                        ChartSeries("千图元满载", {198.0f, 186.0f, 180.0f, 96.0f,  88.0f})
                    });
                    st->bar_status.set("输出：场景 1 (桌面高刷对比，悬停柱体查看各平台读数)");
                } else if (idx == 1) {
                    st->bar_series.set({
                        ChartSeries("空载帧率",   {180.0f, 210.0f, 240.0f, 110.0f, 120.0f}),
                        ChartSeries("千图元满载", {152.0f, 174.0f, 205.0f, 82.0f,  72.0f})
                    });
                    st->bar_status.set("输出：场景 2 (移动节能预设，触发柱高平滑弹簧插值)");
                } else {
                    st->bar_series.set({
                        ChartSeries("空载帧率",   {260.0f, 248.0f, 212.0f, 140.0f, 165.0f}),
                        ChartSeries("千图元满载", {228.0f, 215.0f, 168.0f, 118.0f, 110.0f})
                    });
                    st->bar_status.set("输出：场景 3 (极致超频预设)");
                }
            })
            .bind_two_way(st->bar_preset),
            .stacked_layout = true,
            .source_code = R"ktui(Chart(ChartType::Bar)
    .title("柱形图 - 各平台帧率对比 (FPS)")
    .x_labels({"D3D12", "Vulkan", "Metal", "WebGL", "CPU GDI"})
    .series(st->bar_series.get())
    .height(224.0f)
    .show_grid(true)
    .show_legend(true)
    .show_tooltip(true)
    .bind(&RenderChart::set_series, st->bar_series))ktui"
        },

        ControlExample {
            .title = "扇形图与环形图平滑形变 (ChartType::Donut / ChartType::Pie)",
            .content = Chart(ChartType::Donut)
                .title("扇形 / 环形图 - 渲染管线内存占比 (MB)")
                .slices(st->pie_slices.get())
                .donut_ratio(0.56f)
                .height(224.0f)
                .show_legend(true)
                .show_tooltip(true)
                .bind(&RenderChart::set_type, st->pie_type)
                .bind(&RenderChart::set_donut_ratio, st->donut_ratio)
                .bind(&RenderChart::set_slices, st->pie_slices),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, st->pie_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Wrap {
                SegmentedControl {
                    SegmentedItem("环形图 (Donut)"),
                    SegmentedItem("扇形图 (Pie)")
                }
                .on_change([st](int idx) {
                    st->pie_type.set(idx == 0 ? ChartType::Donut : ChartType::Pie);
                    st->pie_status.set(idx == 0
                        ? ("输出：Donut 环形图 (内径比 " + std::to_string(static_cast<int>(std::lround(st->donut_ratio.get() * 100.0f))) + "%)")
                        : "输出：Pie 实心扇形图 (悬停扇区支持弹性突出效果)");
                })
                .bind_two_way(st->pie_mode_idx),
                HStack {
                    TextBlock("内径比").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider(0.56f)
                        .range(0.30f, 0.76f)
                        .step(0.04f)
                        .width(120.0f)
                        .on_change([st](float ratio) {
                            st->donut_ratio.set(ratio);
                            if (st->pie_type.get() == ChartType::Donut) {
                                st->pie_status.set("输出：Donut 环形图 (内径比 " +
                                                   std::to_string(static_cast<int>(std::lround(ratio * 100.0f))) + "%)");
                            }
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(6.0f),
                Button("切换内存占比预设")
                    .variant(ButtonVariant::Standard)
                    .on_click([st]() {
                        st->pie_preset = (st->pie_preset + 1) % 2;
                        if (st->pie_preset == 0) {
                            st->pie_slices.set({
                                ChartSlice("字形图集", 2.4f),
                                ChartSlice("帧缓冲",   4.8f),
                                ChartSlice("瓦片分箱", 1.2f),
                                ChartSlice("场景树",   1.6f),
                                ChartSlice("其他资源", 0.8f)
                            });
                        } else {
                            st->pie_slices.set({
                                ChartSlice("字形图集", 4.2f),
                                ChartSlice("帧缓冲",   2.6f),
                                ChartSlice("瓦片分箱", 2.8f),
                                ChartSlice("场景树",   1.1f),
                                ChartSlice("其他资源", 1.5f)
                            });
                        }
                    })
            }
            .spacing(12.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Chart(ChartType::Donut)
    .title("扇形 / 环形图 - 渲染管线内存占比 (MB)")
    .slices(st->pie_slices.get())
    .donut_ratio(0.56f)
    .height(224.0f)
    .show_legend(true)
    .show_tooltip(true)
    .bind(&RenderChart::set_type, st->pie_type)
    .bind(&RenderChart::set_donut_ratio, st->donut_ratio)
    .bind(&RenderChart::set_slices, st->pie_slices))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
