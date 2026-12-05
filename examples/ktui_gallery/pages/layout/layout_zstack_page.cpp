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

const Color kBlue  {0.00f, 0.47f, 0.84f, 0.88f};
const Color kCoral {0.84f, 0.30f, 0.36f, 0.88f};

} // namespace

// ==================== ZStack & Positioned ====================
WidgetPtr build_layout_zstack_page(GalleryApp& app) {
    static constexpr const char* kAlignNames[9] = {
        "TopLeft (-1, -1)", "TopCenter (0, -1)", "TopRight (1, -1)",
        "CenterLeft (-1, 0)", "Center (0, 0)", "CenterRight (1, 0)",
        "BottomLeft (-1, 1)", "BottomCenter (0, 1)", "BottomRight (1, 1)"
    };
    static constexpr Alignment kAlignValues[9] = {
        Alignment::top_left(), Alignment::top_center(), Alignment::top_right(),
        Alignment::center_left(), Alignment::center(), Alignment::center_right(),
        Alignment::bottom_left(), Alignment::bottom_center(), Alignment::bottom_right()
    };

    auto show_badge  = std::make_shared<Property<bool>>(true);
    auto show_footer = std::make_shared<Property<bool>>(true);
    auto card_output = std::make_shared<Property<std::string>>("输出：左上 LIVE 标签 + 右上角标 + 底部通栏标题均独立 Positioned 锚定");

    auto expand_fit = std::make_shared<Property<bool>>(false);

    auto align_btn = [&](int idx, const std::string& label) -> WidgetPtr {
        return Button(label).on_click([&app, idx]() {
            app.layout_zstack_align_idx.set(idx);
            app.layout_zstack_align.set(kAlignValues[idx]);
            app.layout_zstack_align_label.set(std::string("输出：当前对齐锚点 ") + kAlignNames[idx]);
        });
    };

    return app.make_scroll_page(VStack {
        page_header(app, "层叠与边角定位 (ZStack & Positioned)",
                    "ZStack 按声明顺序从底到顶叠加多个图层；Positioned 可把任意子图层独立钉在父容器的四边或四角，常用于角标、浮动工具栏与遮罩提示。"),

        ControlExample {
            .title = "Positioned 实战：媒体卡片多图层独立锚定",
            .content = Box(ZStack {
                VStack {
                    Text("底层主视觉内容 (居中对齐)")
                        .font_size(15.0f)
                        .color(Color::white())
                        .font_weight(FontWeight::SemiBold),
                    Text("其余浮层通过 Positioned(...).left/top/right/bottom 独立锚定")
                        .font_size(12.0f)
                        .bind(&RenderText::set_color, app.muted_text)
                }
                .align_items(AlignItems::Center)
                .spacing(4.0f),
                Positioned(make_demo_tile("LIVE 4K 120Hz", kBlue, 128.0f, 28.0f))
                    .left(12.0f)
                    .top(12.0f),
                Positioned(
                    Visibility(make_demo_tile("未读 99+", kCoral, 88.0f, 28.0f))
                        .visible(true)
                        .bind(&RenderVisibility::set_visible, show_badge)
                )
                .top(12.0f)
                .right(12.0f),
                Positioned(
                    Visibility(
                        Box(
                            Text("底部通栏标题条: Positioned(...).left(12).right(12).bottom(12).height(34)")
                                .font_size(12.0f)
                                .color(Color::white())
                        )
                        .background_color(Color{0.0f, 0.0f, 0.0f, 0.55f})
                        .border(Color{1.0f, 1.0f, 1.0f, 0.14f}, 1.0f)
                        .corner_radius(6.0f)
                        .padding(0.0f, 12.0f)
                        .alignment(Alignment::center_left())
                    )
                    .visible(true)
                    .bind(&RenderVisibility::set_visible, show_footer)
                )
                .left(12.0f)
                .right(12.0f)
                .bottom(12.0f)
                .height(34.0f)
            }
            .height(176.0f)
            .alignment(Alignment::center()))
            .height(176.0f)
            .background_color(Color{0.08f, 0.14f, 0.24f, 0.90f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.12f}, 1.0f)
            .corner_radius(8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, card_output)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Checkbox("显示右上角标").bind_two_way(show_badge),
                Checkbox("显示底部通栏").bind_two_way(show_footer)
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Box(ZStack {
    VStack {
        Text("底层主视觉内容 (居中对齐)")
            .font_size(15.0f).color(Color::white()).font_weight(FontWeight::SemiBold),
        Text("其余浮层通过 Positioned(...).left/top/right/bottom 独立锚定")
            .font_size(12.0f).bind(&RenderText::set_color, app.muted_text)
    }.align_items(AlignItems::Center).spacing(4.0f),

    Positioned(Box(Text("LIVE 4K 120Hz").font_size(12.5f).color(Color::white()))
        .size(128.0f, 28.0f).background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center()))
        .left(12.0f).top(12.0f),

    Positioned(Visibility(Box(Text("未读 99+").font_size(12.5f).color(Color::white()))
        .size(88.0f, 28.0f).background_color(kCoral).corner_radius(6.0f).alignment(Alignment::center()))
        .bind(&RenderVisibility::set_visible, show_badge))
        .top(12.0f).right(12.0f),

    Positioned(Visibility(Box(Text("底部通栏标题条: Positioned(...).left(12).right(12).bottom(12).height(34)")
        .font_size(12.0f).color(Color::white()))
        .background_color(Color{0.0f, 0.0f, 0.0f, 0.55f}).corner_radius(6.0f)
        .padding(0.0f, 12.0f).alignment(Alignment::center_left()))
        .bind(&RenderVisibility::set_visible, show_footer))
        .left(12.0f).right(12.0f).bottom(12.0f).height(34.0f)
}.height(176.0f).alignment(Alignment::center()))
.height(176.0f)
.background_color(Color{0.08f, 0.14f, 0.24f, 0.90f})
.corner_radius(8.0f))ktui"
        },

        ControlExample {
            .title = "ZStack 九宫格全局对齐 (Alignment) 与 StackFit",
            .content = HStack {
                Box(Grid {
                    align_btn(0, "左上"), align_btn(1, "中上"), align_btn(2, "右上"),
                    align_btn(3, "左中"), align_btn(4, "居中"), align_btn(5, "右中"),
                    align_btn(6, "左下"), align_btn(7, "中下"), align_btn(8, "右下")
                }
                .columns(3)
                .spacing(6.0f))
                .width(230.0f),
                Expanded(
                    Box(ZStack {
                        make_demo_tile("锚点子层", kCoral, 104.0f, 34.0f),
                        Positioned(
                            Box(
                                Text("Positioned 固定层")
                                    .font_size(11.5f)
                                    .color(Color::white())
                                    .font_weight(FontWeight::Medium)
                            )
                            .size(126.0f, 26.0f)
                            .background_color(Color{0.00f, 0.47f, 0.84f, 0.85f})
                            .border(Color{1.0f, 1.0f, 1.0f, 0.25f}, 1.0f)
                            .corner_radius(5.0f)
                            .alignment(Alignment::center())
                        )
                        .right(6.0f)
                        .bottom(6.0f)
                    }
                    .height(140.0f)
                    .alignment(app.layout_zstack_align.get())
                    .padding(10.0f, 10.0f)
                    .bind(&RenderZStack::set_alignment, app.layout_zstack_align)
                    .bind(expand_fit, [](RenderZStack& n, bool ex) {
                        n.set_fit(ex ? StackFit::Expand : StackFit::Loose);
                    }))
                    .height(140.0f)
                    .background_color(Color{0.0f, 0.0f, 0.0f, 0.16f})
                    .border(Color{1.0f, 1.0f, 1.0f, 0.12f}, 1.0f)
                    .corner_radius(8.0f)
                )
            }
            .align_items(AlignItems::Center)
            .spacing(16.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, app.layout_zstack_align_label)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("StackFit::Expand 拉伸铺满非 Positioned 子项").bind_two_way(expand_fit),
            .stacked_layout = true,
            .source_code = R"ktui(Box(ZStack {
    Box(Text("锚点子层").font_size(12.5f).color(Color::white()))
        .size(104.0f, 34.0f).background_color(kCoral).corner_radius(6.0f).alignment(Alignment::center()),

    Positioned(Box(Text("Positioned 固定层").font_size(11.5f).color(Color::white()))
        .size(126.0f, 26.0f).background_color(kBlue).corner_radius(5.0f).alignment(Alignment::center()))
        .right(6.0f).bottom(6.0f)
}
.height(140.0f)
.alignment(app.layout_zstack_align.get())
.padding(10.0f, 10.0f)
.bind(&RenderZStack::set_alignment, app.layout_zstack_align)
.bind(expand_fit, [](RenderZStack& n, bool ex) {
    n.set_fit(ex ? StackFit::Expand : StackFit::Loose);
}))
.height(140.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.16f})
.corner_radius(8.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
