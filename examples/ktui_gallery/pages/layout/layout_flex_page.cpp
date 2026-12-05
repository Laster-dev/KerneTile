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
    .padding(4.0f, 8.0f)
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
const Color kAmber  {0.82f, 0.52f, 0.10f, 0.88f};
const Color kCoral  {0.84f, 0.30f, 0.36f, 0.88f};
const Color kGreen  {0.16f, 0.62f, 0.34f, 0.88f};

} // namespace

// ==================== Flex 弹性布局 ====================
WidgetPtr build_layout_flex_page(GalleryApp& app) {
    auto flex_output = std::make_shared<Property<std::string>>(
        "输出：" + app.layout_flex_gap_label.get());

    return app.make_scroll_page(VStack {
        page_header(app, "弹性布局 (HStack / VStack / Expanded / Flexible / Spacer)",
                    "双通道 Flexbox 求解器：支持主轴对齐 (JustifyContent)、交叉轴对齐 (AlignItems)、反向排布、Expanded 权重比例分配、Flexible 溢出压缩与 32 项内零堆分配。"),

        ControlExample {
            .title = "交互式主轴与交叉轴对齐演练场 (HStack)",
            .content = VStack {
                Wrap {
                    HStack {
                        Text("Justify:").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                        SegmentedControl {
                            SegmentedItem("Start"),
                            SegmentedItem("Center"),
                            SegmentedItem("End"),
                            SegmentedItem("Between"),
                            SegmentedItem("Evenly")
                        }
                        .on_change([&app, flex_output](int idx) {
                            static constexpr JustifyContent kMap[] = {
                                JustifyContent::FlexStart,
                                JustifyContent::Center,
                                JustifyContent::FlexEnd,
                                JustifyContent::SpaceBetween,
                                JustifyContent::SpaceEvenly
                            };
                            static constexpr const char* kNames[] = {
                                "FlexStart", "Center", "FlexEnd", "SpaceBetween", "SpaceEvenly"
                            };
                            if (idx >= 0 && idx < 5) {
                                app.layout_flex_justify.set(kMap[idx]);
                                flex_output->set(std::string("输出：Justify = ") + kNames[idx] +
                                    " | " + app.layout_flex_gap_label.get());
                            }
                        })
                        .bind_two_way(app.layout_flex_justify_idx)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f),
                    HStack {
                        Text("Align:").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                        SegmentedControl {
                            SegmentedItem("Start"),
                            SegmentedItem("Center"),
                            SegmentedItem("End"),
                            SegmentedItem("Stretch")
                        }
                        .on_change([&app, flex_output](int idx) {
                            static constexpr AlignItems kMap[] = {
                                AlignItems::FlexStart,
                                AlignItems::Center,
                                AlignItems::FlexEnd,
                                AlignItems::Stretch
                            };
                            static constexpr const char* kNames[] = {
                                "FlexStart", "Center", "FlexEnd", "Stretch"
                            };
                            if (idx >= 0 && idx < 4) {
                                app.layout_flex_align.set(kMap[idx]);
                                flex_output->set(std::string("输出：Align = ") + kNames[idx] +
                                    " | " + app.layout_flex_gap_label.get());
                            }
                        })
                        .bind_two_way(app.layout_flex_align_idx)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(6.0f)
                }
                .spacing(12.0f)
                .run_spacing(8.0f),
                make_stage_box(
                    HStack {
                        make_demo_tile("A (86x36)", kBlue, 86.0f, 36.0f),
                        make_demo_tile("B (104x56)", kTeal, 104.0f, 56.0f),
                        make_demo_tile("C (92x44)", kPurple, 92.0f, 44.0f),
                        make_demo_tile("D (82x28)", kAmber, 82.0f, 28.0f)
                    }
                    .justify(app.layout_flex_justify.get())
                    .align_items(app.layout_flex_align.get())
                    .spacing(app.layout_flex_gap.get())
                    .bind(&RenderFlexBox::set_justify, app.layout_flex_justify)
                    .bind(&RenderFlexBox::set_align_items, app.layout_flex_align)
                    .bind(&RenderFlexBox::set_gap, app.layout_flex_gap)
                    .bind(&RenderFlexBox::set_direction, app.layout_flex_dir),
                    116.0f
                )
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, flex_output)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Text("间距").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                Slider()
                    .range(0.0f, 28.0f)
                    .step(2.0f)
                    .width(140.0f)
                    .on_change([&app, flex_output](float v) {
                        const std::string s = "主轴间距 (spacing): " + std::to_string(static_cast<int>(std::lround(v))) + " px";
                        app.layout_flex_gap_label.set(s);
                        flex_output->set("输出：" + s);
                    })
                    .bind_two_way(app.layout_flex_gap),
                ToggleSwitch("RowReverse")
                    .on_change([&app, flex_output](bool rev) {
                        app.layout_flex_dir.set(rev ? FlexDirection::RowReverse : FlexDirection::Row);
                        flex_output->set(rev ? "输出：主轴方向 = RowReverse" : "输出：主轴方向 = Row");
                    })
                    .bind_two_way(app.layout_flex_reverse)
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"ktui(auto tile = [](const char* text, Color bg, float w, float h) {
    return Box(Text(text).font_size(12.5f).color(Color::white()))
        .size(w, h).background_color(bg).corner_radius(6.0f)
        .padding(4.0f, 8.0f).alignment(Alignment::center());
};

Box(
    HStack {
        tile("A (86x36)",  kBlue,   86.0f,  36.0f),
        tile("B (104x56)", kTeal,   104.0f, 56.0f),
        tile("C (92x44)",  kPurple, 92.0f,  44.0f),
        tile("D (82x28)",  kAmber,  82.0f,  28.0f)
    }
    .justify(app.layout_flex_justify.get())
    .align_items(app.layout_flex_align.get())
    .spacing(app.layout_flex_gap.get())
    .bind(&RenderFlexBox::set_justify, app.layout_flex_justify)
    .bind(&RenderFlexBox::set_align_items, app.layout_flex_align)
    .bind(&RenderFlexBox::set_gap, app.layout_flex_gap)
    .bind(&RenderFlexBox::set_direction, app.layout_flex_dir)
)
.height(116.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(10.0f))ktui"
        },

        ControlExample {
            .title = "Expanded 权重分配 (1 : 2 : 1) 与 Spacer 弹性推开",
            .content = VStack {
                make_stage_box(HStack {
                    Expanded(make_demo_tile("Expanded(1)", kBlue)).flex(1.0f),
                    Expanded(make_demo_tile("Expanded(2)", kTeal)).flex(2.0f),
                    Expanded(make_demo_tile("Expanded(1)", kPurple)).flex(1.0f)
                }
                .spacing(8.0f)),
                make_stage_box(HStack {
                    make_demo_tile("左侧工具", kGreen, 92.0f, 36.0f),
                    Spacer(),
                    make_demo_tile("右侧状态", kAmber, 92.0f, 36.0f),
                    make_demo_tile("操作", kCoral, 68.0f, 36.0f)
                }
                .spacing(8.0f))
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f),
            .output = TextBlock("输出：Expanded 按 flex 权重均分剩余空间，Spacer() 将两端元素推向两侧")
                .font_size(12.5f)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(VStack {
    Box(HStack {
        Expanded(Box(Text("Expanded(1)").color(Color::white())).height(42.0f)
            .background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center())).flex(1.0f),
        Expanded(Box(Text("Expanded(2)").color(Color::white())).height(42.0f)
            .background_color(kTeal).corner_radius(6.0f).alignment(Alignment::center())).flex(2.0f),
        Expanded(Box(Text("Expanded(1)").color(Color::white())).height(42.0f)
            .background_color(kPurple).corner_radius(6.0f).alignment(Alignment::center())).flex(1.0f)
    }.spacing(8.0f))
        .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f}).corner_radius(6.0f).padding(10.0f),

    Box(HStack {
        Box(Text("左侧工具").color(Color::white())).size(92.0f, 36.0f)
            .background_color(kGreen).corner_radius(6.0f).alignment(Alignment::center()),
        Spacer(),
        Box(Text("右侧状态").color(Color::white())).size(92.0f, 36.0f)
            .background_color(kAmber).corner_radius(6.0f).alignment(Alignment::center()),
        Box(Text("操作").color(Color::white())).size(68.0f, 36.0f)
            .background_color(kCoral).corner_radius(6.0f).alignment(Alignment::center())
    }.spacing(8.0f))
        .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f}).corner_radius(6.0f).padding(10.0f)
}
.align_items(AlignItems::Stretch)
.spacing(10.0f))ktui"
        },

        ControlExample {
            .title = "Flexible flex_shrink 溢出比例压缩",
            .content = Box(HStack {
                Flexible(make_demo_tile("固定 (shrink=0)", kCoral, 136.0f, 38.0f)).flex_shrink(0.0f),
                Flexible(make_demo_tile("shrink=1", kBlue, 180.0f, 38.0f)).flex_shrink(1.0f),
                Flexible(make_demo_tile("shrink=2", kTeal, 180.0f, 38.0f)).flex_shrink(2.0f)
            }
            .spacing(6.0f))
            .width(400.0f)
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.10f}, 1.0f)
            .corner_radius(6.0f)
            .padding(8.0f, 8.0f),
            .output = TextBlock("输出：400px 容器容纳 496px 子项时，首项保持 136px，后两项按 1:2 收窄")
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(Box(HStack {
    Flexible(Box(Text("固定 (shrink=0)").color(Color::white())).size(136.0f, 38.0f)
        .background_color(kCoral).corner_radius(6.0f).alignment(Alignment::center())).flex_shrink(0.0f),
    Flexible(Box(Text("shrink=1").color(Color::white())).size(180.0f, 38.0f)
        .background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center())).flex_shrink(1.0f),
    Flexible(Box(Text("shrink=2").color(Color::white())).size(180.0f, 38.0f)
        .background_color(kTeal).corner_radius(6.0f).alignment(Alignment::center())).flex_shrink(2.0f)
}.spacing(6.0f))
.width(400.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(8.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
