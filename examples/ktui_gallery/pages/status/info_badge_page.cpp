#include "../gallery_pages.hpp"
#include <algorithm>
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

constexpr const char* kStarSvg =
    "M12 2.5l2.84 5.75 6.35.92-4.6 4.48 1.09 6.32L12 16.98l-5.68 2.99 1.09-6.32-4.6-4.48 6.35-.92L12 2.5z";

constexpr const char* kMailSvg =
    "M3.75 5.25A2.25 2.25 0 0 0 1.5 7.5v9a2.25 2.25 0 0 0 2.25 2.25h16.5a2.25 2.25 0 0 0 2.25-2.25v-9a2.25 2.25 0 0 0-2.25-2.25H3.75ZM3 7.5a.75.75 0 0 1 .75-.75h16.5a.75.75 0 0 1 .75.75v.58l-9 5.25-9-5.25V7.5Zm0 2.32 8.62 5.03a.75.75 0 0 0 .76 0L21 9.82v6.68a.75.75 0 0 1-.75.75H3.75a.75.75 0 0 1-.75-.75V9.82Z";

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

// ==================== InfoBadge ====================
WidgetPtr build_info_badge_page(GalleryApp& app) {
    auto sev_idx     = std::make_shared<Property<int>>(0);
    auto sev_prop    = std::make_shared<Property<InfoBadgeSeverity>>(InfoBadgeSeverity::Attention);
    auto max_val     = std::make_shared<Property<int>>(99);
    auto badge_status = std::make_shared<Property<std::string>>(
        "输出：动态角标数值 " + std::to_string(app.badge_count.get()) + " | 级别 Attention | 上限 max_value = 99");

    auto refresh_badge_status = [&app, sev_idx, max_val, badge_status]() {
        static constexpr const char* kSevNames[] = {
            "Attention", "Informational", "Success", "Caution", "Critical"
        };
        const int val = app.badge_count.get();
        const std::string disp = (val < 0) ? "(圆点模式)"
            : (val > max_val->get() ? (std::to_string(max_val->get()) + "+") : std::to_string(val));
        badge_status->set("输出：数值 " + std::to_string(val) + " (显示 \"" + disp + "\") | 级别 " +
                          kSevNames[std::clamp(sev_idx->get(), 0, 4)] +
                          " | max_value = " + std::to_string(max_val->get()));
    };

    return app.make_scroll_page(VStack {
        page_header(app, "状态角标 (InfoBadge)",
                    "WinUI 3 状态与未读计数角标：支持整数（超出 max_value 自动显示 99+）、纯圆点 (-1) 与矢量图标三种形态，覆盖 5 种 Fluent 2 语义色。"),

        ControlExample {
            .title = "动态数字角标、语义色与 99+ 溢出截断",
            .content = HStack {
                VStack {
                    InfoBadge(app.badge_count.get())
                        .severity(InfoBadgeSeverity::Attention)
                        .bind(&RenderInfoBadge::set_value, app.badge_count)
                        .bind(&RenderInfoBadge::set_severity, sev_prop)
                        .bind(&RenderInfoBadge::set_max_value, max_val),
                    TextBlock("动态控制").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f),
                VStack {
                    InfoBadge(128).severity(InfoBadgeSeverity::Critical),
                    TextBlock("Critical 99+").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f),
                VStack {
                    InfoBadge(-1).severity(InfoBadgeSeverity::Success),
                    TextBlock("Success 圆点").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f),
                VStack {
                    InfoBadge(-1).severity(InfoBadgeSeverity::Caution).svg_path(kStarSvg),
                    TextBlock("Caution 图标").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f),
                VStack {
                    InfoBadge(7).severity(InfoBadgeSeverity::Informational),
                    TextBlock("Info 数字").font_size(11.5f).is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }.align_items(AlignItems::Center).spacing(6.0f)
            }
            .align_items(AlignItems::Center)
            .spacing(22.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, badge_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                Wrap {
                    Button("未读数 +1")
                        .variant(ButtonVariant::Accent)
                        .on_click([&app, refresh_badge_status]() {
                            const int cur = app.badge_count.get();
                            app.badge_count.set(cur < 0 ? 1 : cur + 1);
                            refresh_badge_status();
                        }),
                    Button("设为 105 (触发 99+)")
                        .on_click([&app, refresh_badge_status]() {
                            app.badge_count.set(105);
                            refresh_badge_status();
                        }),
                    Button("设为圆点 (-1)")
                        .on_click([&app, refresh_badge_status]() {
                            app.badge_count.set(-1);
                            refresh_badge_status();
                        }),
                    Button("清零 (0)")
                        .on_click([&app, refresh_badge_status]() {
                            app.badge_count.set(0);
                            refresh_badge_status();
                        })
                }
                .spacing(8.0f)
                .run_spacing(8.0f),
                HStack {
                    TextBlock("语义级别").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    SegmentedControl {
                        SegmentedItem("Attention"),
                        SegmentedItem("Info"),
                        SegmentedItem("Success"),
                        SegmentedItem("Caution"),
                        SegmentedItem("Critical")
                    }
                    .on_change([sev_idx, sev_prop, refresh_badge_status](int idx) {
                        static constexpr InfoBadgeSeverity kMap[] = {
                            InfoBadgeSeverity::Attention,
                            InfoBadgeSeverity::Informational,
                            InfoBadgeSeverity::Success,
                            InfoBadgeSeverity::Caution,
                            InfoBadgeSeverity::Critical
                        };
                        if (idx >= 0 && idx < 5) {
                            sev_idx->set(idx);
                            sev_prop->set(kMap[idx]);
                            refresh_badge_status();
                        }
                    })
                    .bind_two_way(sev_idx)
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(HStack {
    InfoBadge(app.badge_count.get())
        .severity(InfoBadgeSeverity::Attention)
        .bind(&RenderInfoBadge::set_value, app.badge_count)
        .bind(&RenderInfoBadge::set_severity, sev_prop)
        .bind(&RenderInfoBadge::set_max_value, max_val),
    InfoBadge(128).severity(InfoBadgeSeverity::Critical),
    InfoBadge(-1).severity(InfoBadgeSeverity::Success),
    InfoBadge(-1).severity(InfoBadgeSeverity::Caution).svg_path(kStarSvg),
    InfoBadge(7).severity(InfoBadgeSeverity::Informational)
}
.align_items(AlignItems::Center)
.spacing(22.0f))ktui"
        },

        ControlExample {
            .title = "实战角标挂载 (ZStack + Positioned 叠加在按钮与图标容器右上角)",
            .content = HStack {
                ZStack {
                    Box(
                        Button("收件箱消息")
                            .svg_path(kMailSvg)
                            .variant(ButtonVariant::Standard)
                            .on_click([&app, refresh_badge_status]() {
                                app.badge_count.set(std::max(0, app.badge_count.get() + 1));
                                refresh_badge_status();
                            })
                    ).padding(6.0f, 8.0f),
                    Positioned(
                        InfoBadge(app.badge_count.get())
                            .severity(InfoBadgeSeverity::Critical)
                            .bind(&RenderInfoBadge::set_value, app.badge_count)
                    )
                    .right(0.0f)
                    .top(0.0f)
                },
                ZStack {
                    Box(
                        Box(Svg(kMailSvg).viewbox_size(24.0f).size(22.0f))
                            .size(44.0f, 44.0f)
                            .background_color(Color{1.0f, 1.0f, 1.0f, 0.06f})
                            .border(Color{1.0f, 1.0f, 1.0f, 0.12f}, 1.0f)
                            .corner_radius(8.0f)
                            .alignment(Alignment::center())
                    ).padding(5.0f, 5.0f),
                    Positioned(
                        InfoBadge(-1).severity(InfoBadgeSeverity::Success)
                    )
                    .right(1.0f)
                    .top(1.0f)
                }
            }
            .align_items(AlignItems::Center)
            .spacing(24.0f),
            .source_code = R"ktui(HStack {
    ZStack {
        Box(
            Button("收件箱消息")
                .svg_path(kMailSvg)
                .variant(ButtonVariant::Standard)
                .on_click([&app, refresh_badge_status]() {
                    app.badge_count.set(std::max(0, app.badge_count.get() + 1));
                    refresh_badge_status();
                })
        ).padding(6.0f, 8.0f),
        Positioned(
            InfoBadge(app.badge_count.get())
                .severity(InfoBadgeSeverity::Critical)
                .bind(&RenderInfoBadge::set_value, app.badge_count)
        )
        .right(0.0f)
        .top(0.0f)
    },
    ZStack {
        Box(
            Box(Svg(kMailSvg).viewbox_size(24.0f).size(22.0f))
                .size(44.0f, 44.0f)
                .background_color(Color{1.0f, 1.0f, 1.0f, 0.06f})
                .border(Color{1.0f, 1.0f, 1.0f, 0.12f}, 1.0f)
                .corner_radius(8.0f)
                .alignment(Alignment::center())
        ).padding(5.0f, 5.0f),
        Positioned(
            InfoBadge(-1).severity(InfoBadgeSeverity::Success)
        )
        .right(1.0f)
        .top(1.0f)
    }
}
.align_items(AlignItems::Center)
.spacing(24.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
