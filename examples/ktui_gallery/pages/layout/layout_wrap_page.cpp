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

WidgetPtr make_stage_box(WidgetPtr child, float height = -1.0f) {
    return Box(std::move(child))
        .height(height)
        .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
        .border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
        .corner_radius(6.0f)
        .padding(10.0f, 10.0f);
}

WidgetPtr make_chip(const std::string& label, Color tint) {
    return Box(
        Text(label)
            .font_size(12.0f)
            .font_weight(FontWeight::Medium)
    )
    .background_color(Color{tint.r, tint.g, tint.b, 0.22f})
    .border(Color{tint.r, tint.g, tint.b, 0.55f}, 1.0f)
    .corner_radius(12.0f)
    .padding(5.0f, 12.0f);
}

const Color kBlue   {0.00f, 0.47f, 0.84f, 0.88f};
const Color kTeal   {0.06f, 0.60f, 0.56f, 0.88f};
const Color kPurple {0.48f, 0.36f, 0.86f, 0.88f};
const Color kAmber  {0.82f, 0.52f, 0.10f, 0.88f};
const Color kCoral  {0.84f, 0.30f, 0.36f, 0.88f};
const Color kGreen  {0.16f, 0.62f, 0.34f, 0.88f};

} // namespace

// ==================== Wrap 流式自动换行布局 ====================
WidgetPtr build_layout_wrap_page(GalleryApp& app) {
    auto wrap_output = std::make_shared<Property<std::string>>(
        "输出：" + app.layout_wrap_spacing_label.get());

    auto wrap_dir_idx = std::make_shared<Property<int>>(0);
    auto wrap_dir     = std::make_shared<Property<FlexDirection>>(FlexDirection::Row);
    auto wrap_cross   = std::make_shared<Property<AlignItems>>(AlignItems::Center);
    auto wrap_cross_idx = std::make_shared<Property<int>>(1);
    auto wrap2_status = std::make_shared<Property<std::string>>("输出：水平折行 | 交叉轴居中");

    return app.make_scroll_page(VStack {
        page_header(app, "流式自动换行布局 (Wrap)",
                    "当主轴可用宽度或高度不足时自动折行（支持水平与垂直双方向），适用于标签云、筛选 Chip 与自适应工具栏。"),

        ControlExample {
            .title = "标签云：行内对齐与行列间距",
            .content = make_stage_box(
                Wrap {
                    make_chip("C++20 Modules", kBlue),
                    make_chip("Direct3D 12 Compute", kTeal),
                    make_chip("Vulkan SPIR-V", kPurple),
                    make_chip("WebGPU WGSL", kAmber),
                    make_chip("16x16 Tile Binning", kGreen),
                    make_chip("Analytical SDF", kCoral),
                    make_chip("Backdrop Blur", kBlue),
                    make_chip("Premultiplied Linear Alpha", kTeal),
                    make_chip("Spring Physics", kPurple),
                    make_chip("Zero-Wrapper Binding", kAmber),
                    make_chip("Homemade Mica", kGreen),
                    make_chip("Zero-RTTI / Zero-Exceptions", kCoral)
                }
                .spacing(app.layout_wrap_spacing.get())
                .run_spacing(app.layout_wrap_spacing.get())
                .alignment(app.layout_wrap_align.get())
                .bind(&RenderWrap::set_alignment, app.layout_wrap_align)
                .bind(&RenderWrap::set_spacing, app.layout_wrap_spacing)
                .bind(&RenderWrap::set_run_spacing, app.layout_wrap_spacing)
            ),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, wrap_output)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Wrap {
                SegmentedControl {
                    SegmentedItem("左对齐"),
                    SegmentedItem("居中"),
                    SegmentedItem("右对齐"),
                    SegmentedItem("两端")
                }
                .on_change([&app, wrap_output](int idx) {
                    static constexpr JustifyContent kMap[] = {
                        JustifyContent::FlexStart,
                        JustifyContent::Center,
                        JustifyContent::FlexEnd,
                        JustifyContent::SpaceBetween
                    };
                    static constexpr const char* kNames[] = {"左对齐", "居中", "右对齐", "两端对齐"};
                    if (idx >= 0 && idx < 4) {
                        app.layout_wrap_align.set(kMap[idx]);
                        wrap_output->set(std::string("输出：对齐 = ") + kNames[idx] +
                            " | " + app.layout_wrap_spacing_label.get());
                    }
                })
                .bind_two_way(app.layout_wrap_align_idx),
                HStack {
                    Text("间距").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    Slider()
                        .range(2.0f, 20.0f)
                        .step(2.0f)
                        .width(120.0f)
                        .on_change([&app, wrap_output](float v) {
                            const std::string s = "流式行列间距: " + std::to_string(static_cast<int>(std::lround(v))) + " px";
                            app.layout_wrap_spacing_label.set(s);
                            wrap_output->set("输出：" + s);
                        })
                        .bind_two_way(app.layout_wrap_spacing)
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }
            .spacing(12.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"(auto chip = [](const char* label, Color tint) {
    return Box(Text(label).font_size(12.0f).font_weight(FontWeight::Medium))
        .background_color(Color{tint.r, tint.g, tint.b, 0.22f})
        .border(Color{tint.r, tint.g, tint.b, 0.55f}, 1.0f)
        .corner_radius(12.0f).padding(5.0f, 12.0f);
};

Box(
    Wrap {
        chip("C++20 Modules", kBlue),
        chip("Direct3D 12 Compute", kTeal),
        chip("Vulkan SPIR-V", kPurple),
        chip("WebGPU WGSL", kAmber),
        chip("16x16 Tile Binning", kGreen),
        chip("Analytical SDF", kCoral),
        chip("Backdrop Blur", kBlue),
        chip("Premultiplied Linear Alpha", kTeal),
        chip("Spring Physics", kPurple),
        chip("Zero-Wrapper Binding", kAmber),
        chip("Homemade Mica", kGreen),
        chip("Zero-RTTI / Zero-Exceptions", kCoral)
    }
    .spacing(app.layout_wrap_spacing.get())
    .run_spacing(app.layout_wrap_spacing.get())
    .alignment(app.layout_wrap_align.get())
    .bind(&RenderWrap::set_alignment, app.layout_wrap_align)
    .bind(&RenderWrap::set_spacing, app.layout_wrap_spacing)
    .bind(&RenderWrap::set_run_spacing, app.layout_wrap_spacing)
).background_color(Color{0.0f, 0.0f, 0.0f, 0.14f}).corner_radius(6.0f).padding(10.0f))"
        },

        ControlExample {
            .title = "流向切换 (Row / Column) 与交叉轴对齐",
            .content = make_stage_box(
                Wrap {
                    Box(Text("按钮 S").font_size(12.0f)).background_color(Color{0.00f, 0.47f, 0.84f, 0.25f}).border(kBlue, 1.0f).corner_radius(6.0f).padding(4.0f, 10.0f),
                    Box(Text("高按钮 M\n双行文本").font_size(12.0f)).background_color(Color{0.06f, 0.60f, 0.56f, 0.25f}).border(kTeal, 1.0f).corner_radius(6.0f).padding(6.0f, 12.0f),
                    Box(Text("紧凑操作").font_size(12.0f)).background_color(Color{0.48f, 0.36f, 0.86f, 0.25f}).border(kPurple, 1.0f).corner_radius(6.0f).padding(4.0f, 10.0f),
                    Box(Text("导出报表").font_size(12.0f)).background_color(Color{0.82f, 0.52f, 0.10f, 0.25f}).border(kAmber, 1.0f).corner_radius(6.0f).padding(6.0f, 14.0f),
                    Box(Text("筛选器").font_size(12.0f)).background_color(Color{0.16f, 0.62f, 0.34f, 0.25f}).border(kGreen, 1.0f).corner_radius(6.0f).padding(4.0f, 10.0f)
                }
                .direction(FlexDirection::Row)
                .cross_alignment(AlignItems::Center)
                .spacing(10.0f)
                .run_spacing(10.0f)
                .bind(&RenderWrap::set_direction, wrap_dir)
                .bind(&RenderWrap::set_cross_alignment, wrap_cross),
                130.0f
            ),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, wrap2_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                SegmentedControl {
                    SegmentedItem("Row 横向"),
                    SegmentedItem("Column 纵向")
                }
                .on_change([wrap_dir, wrap2_status](int idx) {
                    const bool col = (idx == 1);
                    wrap_dir->set(col ? FlexDirection::Column : FlexDirection::Row);
                    wrap2_status->set(col ? "输出：纵向折列 (Column)" : "输出：横向折行 (Row)");
                })
                .bind_two_way(wrap_dir_idx),
                SegmentedControl {
                    SegmentedItem("顶/左"),
                    SegmentedItem("居中"),
                    SegmentedItem("底/右")
                }
                .on_change([wrap_cross, wrap2_status](int idx) {
                    static constexpr AlignItems kCross[] = {
                        AlignItems::FlexStart, AlignItems::Center, AlignItems::FlexEnd
                    };
                    static constexpr const char* kNames[] = {"FlexStart", "Center", "FlexEnd"};
                    if (idx >= 0 && idx < 3) {
                        wrap_cross->set(kCross[idx]);
                        wrap2_status->set(std::string("输出：交叉轴对齐 = ") + kNames[idx]);
                    }
                })
                .bind_two_way(wrap_cross_idx)
            }
            .align_items(AlignItems::Center)
            .spacing(10.0f),
            .stacked_layout = true,
            .source_code = R"(Box(
    Wrap {
        Box(Text("按钮 S").font_size(12.0f)).background_color(Color{0.00f, 0.47f, 0.84f, 0.25f}).border(kBlue, 1.0f).corner_radius(6.0f).padding(4.0f, 10.0f),
        Box(Text("高按钮 M\n双行文本").font_size(12.0f)).background_color(Color{0.06f, 0.60f, 0.56f, 0.25f}).border(kTeal, 1.0f).corner_radius(6.0f).padding(6.0f, 12.0f),
        Box(Text("紧凑操作").font_size(12.0f)).background_color(Color{0.48f, 0.36f, 0.86f, 0.25f}).border(kPurple, 1.0f).corner_radius(6.0f).padding(4.0f, 10.0f),
        Box(Text("导出报表").font_size(12.0f)).background_color(Color{0.82f, 0.52f, 0.10f, 0.25f}).border(kAmber, 1.0f).corner_radius(6.0f).padding(6.0f, 14.0f),
        Box(Text("筛选器").font_size(12.0f)).background_color(Color{0.16f, 0.62f, 0.34f, 0.25f}).border(kGreen, 1.0f).corner_radius(6.0f).padding(4.0f, 10.0f)
    }
    .direction(FlexDirection::Row)
    .cross_alignment(AlignItems::Center)
    .spacing(10.0f)
    .run_spacing(10.0f)
    .bind(&RenderWrap::set_direction, wrap_dir)
    .bind(&RenderWrap::set_cross_alignment, wrap_cross)
)
.height(130.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(10.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
