#include "../gallery_pages.hpp"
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

WidgetPtr make_demo_tile(const std::string& label, Color bg, float w = -1.0f, float h = 42.0f) {
    return Box(
        Text(label)
            .font_size(12.5f)
            .color(Color::white())
            .font_weight(FontWeight::Medium)
    )
    .size(w, h)
    .background_color(bg)
    .border(Color{1.0f, 1.0f, 1.0f, 0.16f}, 1.0f)
    .corner_radius(6.0f)
    .padding(6.0f, 12.0f)
    .alignment(Alignment::center());
}

WidgetPtr make_stage_box(WidgetPtr child, float height = -1.0f) {
    return Box(std::move(child))
        .height(height)
        .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
        .border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
        .corner_radius(6.0f)
        .padding(10.0f, 10.0f);
}

const Color kBlue   {0.00f, 0.47f, 0.84f, 0.88f};
const Color kTeal   {0.06f, 0.60f, 0.56f, 0.88f};
const Color kPurple {0.48f, 0.36f, 0.86f, 0.88f};
const Color kGreen  {0.16f, 0.62f, 0.34f, 0.88f};

} // namespace

// ==================== Align / Center / Padding / AspectRatio / Divider ====================
WidgetPtr build_layout_align_page(GalleryApp& app) {
    static constexpr Alignment kAligns[] = {
        Alignment::top_left(), Alignment::top_center(), Alignment::top_right(),
        Alignment::center_left(), Alignment::center(), Alignment::center_right(),
        Alignment::bottom_left(), Alignment::bottom_center(), Alignment::bottom_right()
    };
    static constexpr const char* kAlignLabels[] = {
        "top_left", "top_center", "top_right",
        "center_left", "center", "center_right",
        "bottom_left", "bottom_center", "bottom_right"
    };

    auto align_idx    = std::make_shared<Property<int>>(4);
    auto align_val    = std::make_shared<Property<Alignment>>(Alignment::center());
    auto align_status = std::make_shared<Property<std::string>>("输出：Alignment::center()");

    auto ratio_idx    = std::make_shared<Property<int>>(0);
    auto ratio_val    = std::make_shared<Property<float>>(16.0f / 9.0f);
    auto ratio_status = std::make_shared<Property<std::string>>("输出：当前动态比例 16 : 9 (1.78)");

    auto pad_idx    = std::make_shared<Property<int>>(1);
    auto pad_val    = std::make_shared<Property<EdgeInsets>>(EdgeInsets(12.0f, 20.0f));
    auto pad_status = std::make_shared<Property<std::string>>("输出：Padding = EdgeInsets(12, 20)");

    return app.make_scroll_page(VStack {
        page_header(app, "对齐、比例与分割线 (Align / Center / Padding / AspectRatio / Divider)",
                    "基础单子项几何约束与装饰原语：单子项九向对齐包装、固定宽高比容器、轻量内边距/居中包装以及主题自适应横/竖分隔线。"),

        ControlExample {
            .title = "Align 单子项九宫格对齐包装",
            .content = Box(
                Align(make_demo_tile("Align 子项", kBlue, 108.0f, 32.0f))
                    .alignment(Alignment::center())
                    .bind(&RenderAlign::set_alignment, align_val)
            )
            .size(260.0f, 110.0f)
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
            .corner_radius(6.0f)
            .padding(8.0f, 8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, align_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = ComboBox {
                ComboBoxItem("左上 (top_left)"),
                ComboBoxItem("中上 (top_center)"),
                ComboBoxItem("右上 (top_right)"),
                ComboBoxItem("左中 (center_left)"),
                ComboBoxItem("居中 (center)"),
                ComboBoxItem("右中 (center_right)"),
                ComboBoxItem("左下 (bottom_left)"),
                ComboBoxItem("中下 (bottom_center)"),
                ComboBoxItem("右下 (bottom_right)")
            }
            .width(190.0f)
            .on_change([align_val, align_status](int idx, const std::string&) {
                if (idx >= 0 && idx < 9) {
                    align_val->set(kAligns[idx]);
                    align_status->set(std::string("输出：Alignment::") + kAlignLabels[idx] + "()");
                }
            })
            .bind_two_way(align_idx),
            .source_code = R"(Box(
    Align(
        Box(Text("Align 子项").font_size(12.5f).color(Color::white()))
            .size(108.0f, 32.0f).background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center())
    )
    .alignment(Alignment::center())
    .bind(&RenderAlign::set_alignment, align_val)
)
.size(260.0f, 110.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(8.0f))"
        },

        ControlExample {
            .title = "AspectRatio 固定宽高比 & Divider 横/竖分隔线",
            .content = VStack {
                Wrap {
                    Box(AspectRatio(16.0f / 9.0f, make_demo_tile("16 : 9", kBlue, -1.0f, -1.0f)))
                        .width(148.0f),
                    Divider(true).length(72.0f),
                    Box(AspectRatio(4.0f / 3.0f, make_demo_tile("4 : 3", kTeal, -1.0f, -1.0f)))
                        .width(112.0f),
                    Divider(true).length(72.0f),
                    Box(AspectRatio(1.0f, make_demo_tile("1 : 1", kPurple, -1.0f, -1.0f)))
                        .width(84.0f),
                    Divider(true).length(72.0f),
                    Box(
                        AspectRatio(16.0f / 9.0f, make_demo_tile("动态比例", kGreen, -1.0f, -1.0f))
                            .bind(&RenderAspectRatio::set_ratio, ratio_val)
                    )
                    .width(156.0f)
                }
                .spacing(14.0f)
                .run_spacing(12.0f)
                .cross_alignment(AlignItems::Center),
                Divider()
            }
            .align_items(AlignItems::Stretch)
            .spacing(12.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, ratio_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {
                SegmentedItem("16 : 9"),
                SegmentedItem("4 : 3"),
                SegmentedItem("1 : 1"),
                SegmentedItem("21 : 9")
            }
            .on_change([ratio_val, ratio_status](int idx) {
                static constexpr float kRatios[] = {16.0f / 9.0f, 4.0f / 3.0f, 1.0f, 21.0f / 9.0f};
                static constexpr const char* kNames[] = {"16 : 9 (1.78)", "4 : 3 (1.33)", "1 : 1 (1.00)", "21 : 9 (2.33)"};
                if (idx >= 0 && idx < 4) {
                    ratio_val->set(kRatios[idx]);
                    ratio_status->set(std::string("输出：当前动态比例 ") + kNames[idx]);
                }
            })
            .bind_two_way(ratio_idx),
            .stacked_layout = true,
            .source_code = R"(VStack {
    Wrap {
        Box(AspectRatio(16.0f / 9.0f, Box(Text("16 : 9").color(Color::white()))
            .background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center()))).width(148.0f),
        Divider(true).length(72.0f),
        Box(AspectRatio(4.0f / 3.0f, Box(Text("4 : 3").color(Color::white()))
            .background_color(kTeal).corner_radius(6.0f).alignment(Alignment::center()))).width(112.0f),
        Divider(true).length(72.0f),
        Box(AspectRatio(1.0f, Box(Text("1 : 1").color(Color::white()))
            .background_color(kPurple).corner_radius(6.0f).alignment(Alignment::center()))).width(84.0f),
        Divider(true).length(72.0f),
        Box(AspectRatio(16.0f / 9.0f, Box(Text("动态比例").color(Color::white()))
            .background_color(kGreen).corner_radius(6.0f).alignment(Alignment::center()))
            .bind(&RenderAspectRatio::set_ratio, ratio_val)).width(156.0f)
    }.spacing(14.0f).run_spacing(12.0f).cross_alignment(AlignItems::Center),
    Divider()
}.align_items(AlignItems::Stretch).spacing(12.0f))"
        },

        ControlExample {
            .title = "Center & Padding 边距嵌套包装",
            .content = make_stage_box(
                Center(
                    Box(
                        Padding(EdgeInsets(12.0f, 20.0f), make_demo_tile("Center(Padding(...))", kGreen, 198.0f, 36.0f))
                            .bind(&RenderPadding::set_insets, pad_val)
                    )
                    .background_color(Color{0.16f, 0.62f, 0.34f, 0.16f})
                    .border(Color{0.16f, 0.62f, 0.34f, 0.45f}, 1.0f)
                    .corner_radius(6.0f)
                ),
                108.0f
            ),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, pad_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {
                SegmentedItem("紧凑 (6, 10)"),
                SegmentedItem("标准 (12, 20)"),
                SegmentedItem("宽松 (20, 32)")
            }
            .on_change([pad_val, pad_status](int idx) {
                static constexpr float kV[] = {6.0f, 12.0f, 20.0f};
                static constexpr float kH[] = {10.0f, 20.0f, 32.0f};
                static constexpr const char* kNames[] = {"EdgeInsets(6, 10)", "EdgeInsets(12, 20)", "EdgeInsets(20, 32)"};
                if (idx >= 0 && idx < 3) {
                    pad_val->set(EdgeInsets(kV[idx], kH[idx]));
                    pad_status->set(std::string("输出：Padding = ") + kNames[idx]);
                }
            })
            .bind_two_way(pad_idx),
            .stacked_layout = true,
            .source_code = R"ktui(Box(
    Center(
        Box(
            Padding(
                EdgeInsets(12.0f, 20.0f),
                Box(Text("Center(Padding(...))").color(Color::white()))
                    .size(198.0f, 36.0f).background_color(kGreen).corner_radius(6.0f).alignment(Alignment::center())
            ).bind(&RenderPadding::set_insets, pad_val)
        ).background_color(Color{0.16f, 0.62f, 0.34f, 0.16f}).corner_radius(6.0f)
    )
).height(108.0f).background_color(Color{0.0f, 0.0f, 0.0f, 0.14f}).corner_radius(6.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
