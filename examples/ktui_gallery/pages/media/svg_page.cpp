#include "../gallery_pages.hpp"
#include <cmath>
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

inline constexpr const char* kShieldPath =
    "M12 2.25c.3 0 .59.07.86.2l6.5 3.1c.54.26.89.8.89 1.4v4.73c0 4.65-3.07 8.79-7.53 10.12a2.5 2.5 0 0 1-1.44 0C6.82 20.47 3.75 16.33 3.75 11.68V6.95c0-.6.35-1.14.89-1.4l6.5-3.1c.27-.13.56-.2.86-.2Zm0 1.66-6.5 3.1v4.67c0 3.94 2.58 7.45 6.37 8.63.08.02.18.02.26 0 3.79-1.18 6.37-4.69 6.37-8.63V7.01L12 3.91Zm3.53 5.56a.75.75 0 0 1 0 1.06l-4.25 4.25a.75.75 0 0 1-1.06 0l-2-2a.75.75 0 1 1 1.06-1.06l1.47 1.47 3.72-3.72a.75.75 0 0 1 1.06 0Z";

inline constexpr const char* kRocketPath =
    "M12 2c3.87 0 7 3.13 7 7 0 2.57-1.39 5.05-3.5 6.82V19a1 1 0 0 1-1 1h-5a1 1 0 0 1-1-1v-3.18C6.39 14.05 5 11.57 5 9c0-3.87 3.13-7 7-7Zm0 4a3 3 0 1 0 0 6 3 3 0 0 0 0-6Zm-2 15h4a1 1 0 0 1 0 2h-4a1 1 0 0 1 0-2Z";

inline constexpr const char* kHeartPath =
    "M12 20.75a.75.75 0 0 1-.48-.17C6.2 16.22 2.5 12.69 2.5 8.5 2.5 5.42 4.92 3 8 3c1.74 0 3.41.81 4 2.09C12.59 3.81 14.26 3 16 3c3.08 0 5.5 2.42 5.5 5.5 0 4.19-3.7 7.72-9.02 12.08a.75.75 0 0 1-.48.17Z";

inline constexpr const char* kMultiColorBadgeSvg =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 48 48'>"
    "<circle cx='24' cy='24' r='20' fill='#10B981'/>"
    "<path fill='#F59E0B' d='M24 24V4a20 20 0 0 1 17.32 10z'/>"
    "<path fill='#EC4899' d='M24 24l17.32-10A20 20 0 0 1 38.14 38.14z'/>"
    "<circle cx='24' cy='24' r='8' fill='#FFFFFF'/>"
    "<circle cx='24' cy='24' r='4' fill='#0078D4'/>"
    "</svg>";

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

// ==================== NanoSVG 矢量图形 ====================
WidgetPtr build_svg_page(GalleryApp& app) {
    auto icon_size = std::make_shared<Property<float>>(40.0f);
    auto rot_deg   = std::make_shared<Property<float>>(0.0f);
    auto rot_rad   = std::make_shared<Property<float>>(0.0f);
    auto fill_mode = std::make_shared<Property<bool>>(true);
    auto stroke_w  = std::make_shared<Property<float>>(0.0f);
    auto tint_idx  = std::make_shared<Property<int>>(0);
    auto tint_col  = std::make_shared<Property<Color>>(Color{0.0f, 0.0f, 0.0f, -1.0f});
    auto path_status = std::make_shared<Property<std::string>>(
        "输出：尺寸 40 px | 旋转 0° | 实心填充 | 自动跟随主题文字色");

    auto refresh_path_status = [icon_size, rot_deg, fill_mode, tint_idx, path_status]() {
        static constexpr const char* kTintNames[] = {"自动跟随主题", "强调蓝", "极光青", "玫瑰红"};
        const int sz = static_cast<int>(std::lround(icon_size->get()));
        const int deg = static_cast<int>(std::lround(rot_deg->get()));
        path_status->set("输出：尺寸 " + std::to_string(sz) + " px | 旋转 " +
                         std::to_string(deg) + "° | " +
                         (fill_mode->get() ? "实心填充" : "轮廓描边 (1.8 px)") + " | " +
                         kTintNames[std::clamp(tint_idx->get(), 0, 3)]);
    };

    auto preserve_xml_color = std::make_shared<Property<bool>>(true);
    auto xml_size           = std::make_shared<Property<float>>(56.0f);
    auto xml_status         = std::make_shared<Property<std::string>>(
        "输出：preserve_color = true (保留 SVG 原生多色 RGBA8 填充与渐变)");

    return app.make_scroll_page(VStack {
        page_header(app, "NanoSVG 矢量图形 (Svg)",
                    "由 NanoSVG 解析光栅化并缓存至 DynamicAtlas，支持内联 SVG Path / 完整 XML / .svg 文件、动态 tint 着色、线条描边、任意角度旋转及原生多色保留。"),

        ControlExample {
            .title = "内联 SVG Path 动态尺寸、旋转、描边与主题着色",
            .content = Box(
                HStack {
                    VStack {
                        Svg(kShieldPath)
                            .viewbox_size(24.0f)
                            .size(40.0f)
                            .bind(icon_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); })
                            .bind(&RenderSvg::set_rotation, rot_rad)
                            .bind(&RenderSvg::set_fill, fill_mode)
                            .bind(&RenderSvg::set_stroke_width, stroke_w)
                            .bind(&RenderSvg::set_tint, tint_col),
                        TextBlock("Shield").font_size(11.5f).is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f),
                    VStack {
                        Svg(kRocketPath)
                            .viewbox_size(24.0f)
                            .size(40.0f)
                            .bind(icon_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); })
                            .bind(&RenderSvg::set_rotation, rot_rad)
                            .bind(&RenderSvg::set_fill, fill_mode)
                            .bind(&RenderSvg::set_stroke_width, stroke_w)
                            .bind(&RenderSvg::set_tint, tint_col),
                        TextBlock("Rocket").font_size(11.5f).is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f),
                    VStack {
                        Svg(kHeartPath)
                            .viewbox_size(24.0f)
                            .size(40.0f)
                            .bind(icon_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); })
                            .bind(&RenderSvg::set_rotation, rot_rad)
                            .bind(&RenderSvg::set_fill, fill_mode)
                            .bind(&RenderSvg::set_stroke_width, stroke_w)
                            .bind(&RenderSvg::set_tint, tint_col),
                        TextBlock("Heart").font_size(11.5f).is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f)
                }
                .align_items(AlignItems::Center)
                .spacing(32.0f)
            )
            .height(98.0f)
            .alignment(Alignment::center()),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, path_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    TextBlock("图标尺寸").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider(40.0f)
                        .range(24.0f, 68.0f)
                        .step(4.0f)
                        .width(120.0f)
                        .on_change([icon_size, refresh_path_status](float v) {
                            icon_size->set(v);
                            refresh_path_status();
                        }),
                    TextBlock("旋转角度").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider(0.0f)
                        .range(0.0f, 360.0f)
                        .step(15.0f)
                        .width(120.0f)
                        .on_change([rot_deg, rot_rad, refresh_path_status](float deg) {
                            rot_deg->set(deg);
                            rot_rad->set(deg * 3.14159265f / 180.0f);
                            refresh_path_status();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f),
                Wrap {
                    SegmentedControl {
                        SegmentedItem("主题前景色"),
                        SegmentedItem("强调蓝"),
                        SegmentedItem("极光青"),
                        SegmentedItem("玫瑰红")
                    }
                    .on_change([tint_idx, tint_col, refresh_path_status](int idx) {
                        static const Color kTints[] = {
                            Color{0.0f, 0.0f, 0.0f, -1.0f},
                            Color{0.24f, 0.68f, 1.00f, 1.0f},
                            Color{0.10f, 0.78f, 0.66f, 1.0f},
                            Color{0.95f, 0.32f, 0.42f, 1.0f}
                        };
                        if (idx >= 0 && idx < 4) {
                            tint_idx->set(idx);
                            tint_col->set(kTints[idx]);
                            refresh_path_status();
                        }
                    })
                    .bind_two_way(tint_idx),
                    ToggleSwitch()
                        .label("轮廓描边模式 (fill = false)")
                        .checked(false)
                        .on_change([fill_mode, stroke_w, refresh_path_status](bool stroke_only) {
                            fill_mode->set(!stroke_only);
                            stroke_w->set(stroke_only ? 1.8f : 0.0f);
                            refresh_path_status();
                        })
                }
                .spacing(12.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(HStack {
    Svg(kShieldPath)
        .viewbox_size(24.0f)
        .size(40.0f)
        .bind(icon_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); })
        .bind(&RenderSvg::set_rotation, rot_rad)
        .bind(&RenderSvg::set_fill, fill_mode)
        .bind(&RenderSvg::set_stroke_width, stroke_w)
        .bind(&RenderSvg::set_tint, tint_col),
    Svg(kRocketPath)
        .viewbox_size(24.0f)
        .size(40.0f)
        .bind(icon_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); })
        .bind(&RenderSvg::set_rotation, rot_rad)
        .bind(&RenderSvg::set_fill, fill_mode)
        .bind(&RenderSvg::set_stroke_width, stroke_w)
        .bind(&RenderSvg::set_tint, tint_col),
    Svg(kHeartPath)
        .viewbox_size(24.0f)
        .size(40.0f)
        .bind(icon_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); })
        .bind(&RenderSvg::set_rotation, rot_rad)
        .bind(&RenderSvg::set_fill, fill_mode)
        .bind(&RenderSvg::set_stroke_width, stroke_w)
        .bind(&RenderSvg::set_tint, tint_col)
}
.align_items(AlignItems::Center)
.spacing(32.0f))ktui"
        },

        ControlExample {
            .title = "完整 SVG XML 渲染：多色原始填充 vs 单色蒙版着色",
            .content = Box(
                HStack {
                    VStack {
                        Svg(kMultiColorBadgeSvg)
                            .preserve_color(true)
                            .size(56.0f)
                            .bind(&RenderSvg::set_preserve_color, preserve_xml_color)
                            .bind(xml_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); }),
                        TextBlock("动态切换模式")
                            .font_size(11.5f)
                            .is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f),
                    VStack {
                        Svg(kMultiColorBadgeSvg)
                            .preserve_color(true)
                            .size(56.0f),
                        TextBlock("原生多色 (preserve_color)")
                            .font_size(11.5f)
                            .is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f),
                    VStack {
                        Svg(kMultiColorBadgeSvg)
                            .preserve_color(false)
                            .tint(Color{0.24f, 0.68f, 1.00f, 1.0f})
                            .size(56.0f),
                        TextBlock("单色蒙版着色 (tint)")
                            .font_size(11.5f)
                            .is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f)
                }
                .align_items(AlignItems::Center)
                .spacing(28.0f)
            )
            .height(94.0f)
            .alignment(Alignment::center()),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, xml_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                ToggleSwitch()
                    .label("保留原生多色 (preserve_color)")
                    .checked(true)
                    .on_change([preserve_xml_color, xml_status](bool on) {
                        preserve_xml_color->set(on);
                        xml_status->set(on
                            ? "输出：preserve_color = true (保留 SVG 原生多色 RGBA8 填充与渐变)"
                            : "输出：preserve_color = false (提取 Alpha 蒙版并使用主题前景色渲染)");
                    }),
                TextBlock("渲染尺寸").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                Slider(56.0f)
                    .range(32.0f, 72.0f)
                    .step(4.0f)
                    .width(120.0f)
                    .bind_two_way(xml_size)
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"ktui(inline constexpr const char* kMultiColorBadgeSvg =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 48 48'>"
    "<circle cx='24' cy='24' r='20' fill='#10B981'/>"
    "<path fill='#F59E0B' d='M24 24V4a20 20 0 0 1 17.32 10z'/>"
    "<path fill='#EC4899' d='M24 24l17.32-10A20 20 0 0 1 38.14 38.14z'/>"
    "<circle cx='24' cy='24' r='8' fill='#FFFFFF'/>"
    "<circle cx='24' cy='24' r='4' fill='#0078D4'/>"
    "</svg>";

HStack {
    Svg(kMultiColorBadgeSvg)
        .preserve_color(true)
        .size(56.0f)
        .bind(&RenderSvg::set_preserve_color, preserve_xml_color)
        .bind(xml_size, [](RenderSvg& n, float s) { n.set_dimensions(s, s); }),
    Svg(kMultiColorBadgeSvg)
        .preserve_color(true)
        .size(56.0f),
    Svg(kMultiColorBadgeSvg)
        .preserve_color(false)
        .tint(Color{0.24f, 0.68f, 1.00f, 1.0f})
        .size(56.0f)
}
.align_items(AlignItems::Center)
.spacing(28.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
