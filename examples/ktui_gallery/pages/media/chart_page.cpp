#include "../gallery_pages.hpp"
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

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

// ==================== Chart 图表控件展示页（波形 / 柱形 / 扇形 / 环形） ====================
WidgetPtr build_chart_page(GalleryApp& app) {
    struct ChartPageState {
        Property<bool> fps_live{true};
        Property<std::string> fps_readout{"实时帧率: -- FPS | 帧耗时: -- ms | 平滑均值: -- FPS"};
        float fps_accum_dt{0.0f};
        int fps_accum_frames{0};
        float fps_text_accum{0.0f};
        float fps_ema{60.0f};
        float fps_y_ceil{180.0f};

        Property<int> wave_preset{0};
        float wave_target_phase{0.0f};
        SpringSolver wave_phase_spring{0.0f, SpringConfig(180.0f, 28.0f)};
        Property<bool> wave_phase_animating{false};
        Property<std::vector<ChartSeries>> wave_series{make_waveform_series(0, 0.0f)};
        int bar_preset{0};
        Property<std::vector<ChartSeries>> bar_series{{
            ChartSeries("空载帧率",   {240.0f, 232.0f, 225.0f, 120.0f, 144.0f}),
            ChartSeries("千图元满载", {198.0f, 186.0f, 180.0f, 96.0f,  88.0f})
        }};
        Property<int> pie_mode_idx{0};
        Property<ChartType> pie_type{ChartType::Donut};
        int pie_preset{0};
        Property<std::vector<ChartSlice>> pie_slices{{
            ChartSlice("字形图集", 2.4f),
            ChartSlice("帧缓冲",   4.8f),
            ChartSlice("瓦片分箱", 1.2f),
            ChartSlice("场景树",   1.6f),
            ChartSlice("其他资源", 0.8f)
        }};
    };
    auto st = std::make_shared<ChartPageState>();

    std::vector<std::string> wave_labels;
    for (int i = 0; i < 72; ++i) {
        wave_labels.push_back(std::to_string(i * 2) + "ms");
    }

    return app.make_scroll_page(VStack {
        app.make_page_title("Chart 数据可视化图表", 22.0f),
        app.make_muted("框架内置 Chart 控件：原生支持实时流式波形、折线图（Line）、柱形图（Bar）与扇形/环形图（Pie / Donut），支持弹簧形变过渡与悬停读数。", 12.5f),

        // 0. 实时帧率波形监控 (Live FPS Waveform)
        VStack {
            HStack {
                ToggleSwitch()
                    .checked(true)
                    .label("实时采样")
                    .bind_two_way(st->fps_live),
                Spacer(),
                Text()
                    .font_size(12.0f)
                    .tabular_nums(true)
                    .bind(&RenderText::set_text, st->fps_readout)
                    .bind(&RenderText::set_color, app.muted_text)
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            Chart(ChartType::Waveform)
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
                    constexpr float kSamplePeriod = 0.06f; // 每 60ms 采 1 个点，帧间亚像素连续左移
                    st->fps_accum_dt += dt;
                    st->fps_accum_frames += 1;
                    st->fps_text_accum += dt;
                    if (st->fps_accum_dt >= kSamplePeriod) {
                        const float inst_fps = std::clamp(
                            static_cast<float>(st->fps_accum_frames) / std::max(0.001f, st->fps_accum_dt),
                            1.0f, 500.0f);
                        st->fps_ema = st->fps_ema * 0.86f + inst_fps * 0.14f;
                        chart.push_stream_sample(0, inst_fps, 81);
                        chart.push_stream_sample(1, st->fps_ema, 81);
                        if (st->fps_text_accum >= 0.16f) {
                            char buf[128];
                            std::snprintf(buf, sizeof(buf),
                                          "实时帧率: %.1f FPS | 帧耗时: %.2f ms | 平滑均值: %.1f FPS",
                                          inst_fps, 1000.0f / std::max(1.0f, inst_fps), st->fps_ema);
                            st->fps_readout.set(buf);
                            st->fps_text_accum = 0.0f;
                        }
                        st->fps_accum_dt = std::fmod(st->fps_accum_dt, kSamplePeriod);
                        st->fps_accum_frames = 0;
                    }
                    chart.set_stream_scroll_phase(st->fps_accum_dt / kSamplePeriod);
                })
                .bind(&RenderChart::set_live, st->fps_live)
        }
        .align_items(AlignItems::Stretch)
        .spacing(8.0f),

        // 1. 波形图 / 折线图
        VStack {
            HStack {
                SegmentedControl {
                    SegmentedItem("复合谐波"),
                    SegmentedItem("阻尼震荡"),
                    SegmentedItem("帧耗时曲线")
                }
                .on_change([st](int idx) {
                    st->wave_series.set(make_waveform_series(idx, st->wave_phase_spring.value()));
                })
                .bind_two_way(st->wave_preset),
                Button("步进相位 +45°")
                    .variant(ButtonVariant::Standard)
                    .on_click([st]() {
                        st->wave_target_phase += 0.785398f;
                        st->wave_phase_spring.rebind(st->wave_phase_spring.value(),
                                                     st->wave_phase_spring.velocity(),
                                                     st->wave_target_phase);
                        st->wave_phase_animating.set(true);
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(10.0f),
            Chart(ChartType::Waveform)
                .title("波形图 / 折线图 (悬停查看实时采样点读数)")
                .x_labels(wave_labels)
                .series(st->wave_series.get())
                .height(250.0f)
                .show_grid(true)
                .show_legend(true)
                .show_tooltip(true)
                .live(false)
                .on_tick([st](RenderChart& chart, float dt) {
                    st->wave_phase_spring.update(dt);
                    chart.set_series_immediate(make_waveform_series(st->wave_preset.get(), st->wave_phase_spring.value()));
                    if (st->wave_phase_spring.is_settled()) {
                        st->wave_phase_animating.set(false);
                    }
                })
                .bind(&RenderChart::set_series, st->wave_series)
                .bind(&RenderChart::set_live, st->wave_phase_animating)
        }
        .align_items(AlignItems::Stretch)
        .spacing(8.0f),

        // 2. 柱形图 + 扇形/环形图 并排自适应布局 (ResponsiveGrid)
        ResponsiveGrid {
            VStack {
                HStack {
                    Text("柱形数据:").font_size(12.0f).role(TextRole::Muted),
                    Button("切换场景数据")
                        .variant(ButtonVariant::Standard)
                        .on_click([st]() {
                            st->bar_preset = (st->bar_preset + 1) % 3;
                            if (st->bar_preset == 0) {
                                st->bar_series.set({
                                    ChartSeries("空载帧率",   {240.0f, 232.0f, 225.0f, 120.0f, 144.0f}),
                                    ChartSeries("千图元满载", {198.0f, 186.0f, 180.0f, 96.0f,  88.0f})
                                });
                            } else if (st->bar_preset == 1) {
                                st->bar_series.set({
                                    ChartSeries("空载帧率",   {180.0f, 210.0f, 240.0f, 110.0f, 120.0f}),
                                    ChartSeries("千图元满载", {152.0f, 174.0f, 205.0f, 82.0f,  72.0f})
                                });
                            } else {
                                st->bar_series.set({
                                    ChartSeries("空载帧率",   {260.0f, 248.0f, 212.0f, 140.0f, 165.0f}),
                                    ChartSeries("千图元满载", {228.0f, 215.0f, 168.0f, 118.0f, 110.0f})
                                });
                            }
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                Chart(ChartType::Bar)
                    .title("柱形图 · 各平台帧率对比 (FPS)")
                    .x_labels({"D3D12", "Vulkan", "Metal", "WebGL", "CPU GDI"})
                    .series(st->bar_series.get())
                    .height(224.0f)
                    .show_grid(true)
                    .show_legend(true)
                    .show_tooltip(true)
                    .bind(&RenderChart::set_series, st->bar_series)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            VStack {
                HStack {
                    Text("饼图模式:").font_size(12.0f).role(TextRole::Muted),
                    SegmentedControl {
                        SegmentedItem("环形图 (Donut)"),
                        SegmentedItem("扇形图 (Pie)")
                    }
                    .on_change([st](int idx) {
                        st->pie_type.set(idx == 0 ? ChartType::Donut : ChartType::Pie);
                    })
                    .bind_two_way(st->pie_mode_idx),
                    Button("切换占比")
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
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                Chart(ChartType::Donut)
                    .title("扇形 / 环形图 · 渲染管线内存占比 (MB)")
                    .slices(st->pie_slices.get())
                    .height(224.0f)
                    .show_legend(true)
                    .show_tooltip(true)
                    .bind(&RenderChart::set_type, st->pie_type)
                    .bind(&RenderChart::set_slices, st->pie_slices)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f)
        }
        .max_item_width(560.0f)
        .min_columns(1)
        .spacing(14.0f, 14.0f)
    }
    .align_items(AlignItems::Stretch)
    .spacing(16.0f));
}

} // namespace gallery::pages
