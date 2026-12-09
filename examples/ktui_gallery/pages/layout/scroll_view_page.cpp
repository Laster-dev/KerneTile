#include "../gallery_pages.hpp"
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

} // namespace

// ==================== ScrollView ====================
WidgetPtr build_scroll_view_page(GalleryApp& app) {
    std::vector<WidgetPtr> list_items;
    list_items.reserve(18);
    for (int i = 1; i <= 18; ++i) {
        list_items.push_back(
            Box {
                HStack {
                    Label("#" + std::to_string(i)).variant(LabelVariant::Accent).pill(true),
                    TextBlock("可滚动列表项 #" + std::to_string(i) + " — 支持平滑滚轮物理阻尼、触摸拖拽惯性与自动隐藏滚动条")
                        .font_size(13.0f)
                }
                .align_items(AlignItems::Center)
                .spacing(10.0f)
            }
            .padding(8.0f, 12.0f)
            .corner_radius(6.0f)
            .border_width(1.0f)
            .bind(&RenderDecoratedBox::set_border_color, app.card_border)
        );
    }

    return app.make_scroll_page(VStack {
        page_header(app, "滚动视图 (ScrollView)",
                    "WinUI 3 平滑滚动容器：支持高帧率平滑滚轮物理、触摸惯性回弹、自动隐现悬浮滚动条与局部滚动位块复用 (ScrollBlit)。"),

        ControlExample {
            .title = "固定高度竖向 ScrollView（共 18 项内容）",
            .content = Box {
                ScrollView {
                    Box {
                        VStack(std::move(list_items))
                            .align_items(AlignItems::Stretch)
                            .spacing(6.0f)
                    }
                    .padding(10.0f)
                }
            }
            .height(240.0f)
            .corner_radius(6.0f)
            .border_width(1.0f)
            .bind(&RenderDecoratedBox::set_border_color, app.card_border),
            .source_code =
                "Box {\n"
                "    ScrollView {\n"
                "        VStack { /* 超出可视高度的子控件集合 */ }\n"
                "    }\n"
                "}.height(240.0f);"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(16.0f));
}

} // namespace gallery::pages
