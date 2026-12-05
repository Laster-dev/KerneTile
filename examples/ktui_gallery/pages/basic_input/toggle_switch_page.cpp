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

} // namespace

// ==================== ToggleSwitch ====================
WidgetPtr build_toggle_switch_page(GalleryApp& app) {
    auto simple_on = std::make_shared<Property<bool>>(false);
    auto simple_disabled = std::make_shared<Property<bool>>(false);
    auto simple_status = std::make_shared<Property<std::string>>("输出：关闭");

    auto custom_on = std::make_shared<Property<bool>>(true);
    auto custom_status = std::make_shared<Property<std::string>>("输出：运行中");

    auto fx_on = std::make_shared<Property<bool>>(true);
    auto fx_inset = std::make_shared<Property<bool>>(true);
    auto fx_status = std::make_shared<Property<std::string>>("输出：开启");

    return app.make_scroll_page(VStack {
        page_header(app, "拨动开关 (ToggleSwitch)",
                    "WinUI 3 拨动开关，内置四路弹性回弹动效与 ×/✓ 图标过渡，支持顶部标题、动态开关状态文案与凹槽内阴影。"),

        ControlExample {
            .title = "基础拨动开关",
            .content = ToggleSwitch()
                .on_content("开启")
                .off_content("关闭")
                .on_change([simple_status](bool on) {
                    simple_status->set(on ? "输出：开启" : "输出：关闭");
                })
                .bind_two_way(simple_on)
                .bind(&RenderToggleSwitch::set_disabled, simple_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, simple_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("禁用开关").bind_two_way(simple_disabled),
            .source_code = R"(ToggleSwitch()
    .on_content("开启")
    .off_content("关闭")
    .on_change([simple_status](bool on) {
        simple_status->set(on ? "输出：开启" : "输出：关闭");
    })
    .bind_two_way(simple_on)
    .bind(&RenderToggleSwitch::set_disabled, simple_disabled))"
        },

        ControlExample {
            .title = "自定义标题与状态文案",
            .content = ToggleSwitch("后台同步任务")
                .checked(true)
                .on_content("运行中")
                .off_content("已暂停")
                .on_change([custom_status](bool on) {
                    custom_status->set(on ? "输出：运行中" : "输出：已暂停");
                })
                .bind_two_way(custom_on),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, custom_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(ToggleSwitch("后台同步任务")
    .checked(true)
    .on_content("运行中")
    .off_content("已暂停")
    .on_change([custom_status](bool on) {
        custom_status->set(on ? "输出：运行中" : "输出：已暂停");
    })
    .bind_two_way(custom_on))"
        },

        ControlExample {
            .title = "凹槽内阴影样式",
            .content = ToggleSwitch()
                .checked(true)
                .inset_shadow(true)
                .on_content("开启")
                .off_content("关闭")
                .on_change([fx_status](bool on) {
                    fx_status->set(on ? "输出：开启" : "输出：关闭");
                })
                .bind_two_way(fx_on)
                .bind(&RenderToggleSwitch::set_inset_shadow, fx_inset),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, fx_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("启用凹槽内阴影").bind_two_way(fx_inset),
            .source_code = R"(ToggleSwitch()
    .checked(true)
    .inset_shadow(true)
    .on_content("开启")
    .off_content("关闭")
    .on_change([fx_status](bool on) {
        fx_status->set(on ? "输出：开启" : "输出：关闭");
    })
    .bind_two_way(fx_on)
    .bind(&RenderToggleSwitch::set_inset_shadow, fx_inset))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
