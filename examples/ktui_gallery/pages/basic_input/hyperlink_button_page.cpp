#include "../gallery_pages.hpp"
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

// ==================== HyperlinkButton ====================
WidgetPtr build_hyperlink_button_page(GalleryApp& app) {
    auto click_status = std::make_shared<Property<std::string>>(
        "输出：点击任意超链接按钮查看触发结果");
    auto count = std::make_shared<int>(0);

    return app.make_scroll_page(VStack {
        page_header(app, "超链接按钮 (HyperlinkButton)",
                    "WinUI 3 HyperlinkButton 控件：以主题强调色呈现轻量导航链接，支持外部 URI 跳转、自定义点击回调、禁用态与键盘聚焦激活。"),

        ControlExample {
            .title = "基本超链接按钮（URI 导航 / 动作回调 / 禁用态）",
            .content = HStack {
                HyperlinkButton("访问 KerneTile 仓库")
                    .navigate_uri("https://github.com/Laster-dev/KerneTile")
                    .on_click([click_status]() {
                        click_status->set("输出：已触发外部链接 https://github.com/Laster-dev/KerneTile");
                    }),
                HyperlinkButton("触发自定义动作回调")
                    .on_click([click_status, count]() {
                        ++(*count);
                        click_status->set("输出：已点击动作超链接，累计触发 " + std::to_string(*count) + " 次");
                    }),
                HyperlinkButton("已禁用链接")
                    .disabled(true)
            }
            .align_items(AlignItems::Center)
            .spacing(16.0f),
            .output = TextBlock(click_status->get())
                .font_size(12.0f)
                .bind(&RenderTextBlock::set_text, *click_status)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code =
                "HyperlinkButton(\"访问 KerneTile 仓库\")\n"
                "    .navigate_uri(\"https://github.com/Laster-dev/KerneTile\");\n\n"
                "HyperlinkButton(\"站内导航\")\n"
                "    .on_click([]() { /* 跳转逻辑 */ });"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(16.0f));
}

} // namespace gallery::pages
