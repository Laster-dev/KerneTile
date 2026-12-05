#include "../gallery_pages.hpp"
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

constexpr const char* kIconLayers =
    "M12 2.5 2.5 7.5 12 12.5 21.5 7.5 12 2.5Zm-9.5 9.5L12 17l9.5-5M2.5 16.5 12 21.5l9.5-5";
constexpr const char* kIconWindow =
    "M4.5 4h15A1.5 1.5 0 0 1 21 5.5v13a1.5 1.5 0 0 1-1.5 1.5h-15A1.5 1.5 0 0 1 3 18.5v-13A1.5 1.5 0 0 1 4.5 4Zm0 4v10.5h15V8h-15Z";
constexpr const char* kIconSparkle =
    "M12 2l2.2 6.2L20.5 10l-6.3 1.8L12 18l-2.2-6.2L3.5 10l6.3-1.8L12 2Z";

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

// ==================== SettingsCard & SettingsExpander ====================
WidgetPtr build_settings_card_page(GalleryApp& app) {
    auto hw_accel    = std::make_shared<Property<bool>>(true);
    auto use_rim     = std::make_shared<Property<bool>>(true);
    auto card_status = std::make_shared<Property<std::string>>("输出：点击开关或可点击设置卡片体验交互");

    auto auto_update    = std::make_shared<Property<bool>>(true);
    auto font_scale     = std::make_shared<Property<float>>(100.0f);
    auto expander_status = std::make_shared<Property<std::string>>("输出：可在可展开分组内组合下拉框、滑块与操作按钮");

    return app.make_scroll_page(VStack {
        page_header(app, "设置卡片与分组 (SettingsCard & SettingsExpander)",
                    "对标 Windows 11 设置应用与 CommunityToolkit.WinUI.Controls：支持前置矢量图标、主副标题、右侧任意真实控件嵌套、可点击导航卡片与可展开分组。"),

        ControlExample {
            .title = "SettingsCard：嵌入式控件与可点击导航卡片",
            .content = VStack {
                SettingsCard("硬件加速合成")
                    .description("启用 D3D12 Compute Shader 瓦片渲染，显著降低高刷屏 CPU 占用")
                    .header_icon_svg(kIconSparkle)
                    .child(ToggleSwitch()
                        .checked(hw_accel->get())
                        .on_change([hw_accel, card_status](bool on) {
                            hw_accel->set(on);
                            card_status->set(on ? "输出：硬件加速合成已开启" : "输出：硬件加速合成已关闭");
                        }))
                    .bind(&RenderSettingsCard::set_directional_rim, use_rim),
                SettingsCard("可点击导航设置卡片")
                    .description("启用 is_click_enabled(true) 后整张卡片支持悬停高亮与右侧跳转箭头")
                    .header_icon_svg(kIconWindow)
                    .is_click_enabled(true)
                    .on_click([card_status]() {
                        card_status->set("输出：触发了可点击 SettingsCard 导航事件");
                        Toast("可用于跳转子设置页或打开对话框")
                            .title("SettingsCard 点击")
                            .severity(ToastSeverity::Informational)
                            .show();
                    })
                    .bind(&RenderSettingsCard::set_directional_rim, use_rim)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, card_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("方向性高光边框").bind_two_way(use_rim),
            .stacked_layout = true,
            .source_code = R"(VStack {
    SettingsCard("硬件加速合成")
        .description("启用 D3D12 Compute Shader 瓦片渲染，显著降低高刷屏 CPU 占用")
        .header_icon_svg(kIconSparkle)
        .child(ToggleSwitch()
            .checked(hw_accel->get())
            .on_change([hw_accel, card_status](bool on) {
                hw_accel->set(on);
                card_status->set(on ? "输出：硬件加速合成已开启" : "输出：硬件加速合成已关闭");
            }))
        .bind(&RenderSettingsCard::set_directional_rim, use_rim),
    SettingsCard("可点击导航设置卡片")
        .description("启用 is_click_enabled(true) 后整张卡片支持悬停高亮与右侧跳转箭头")
        .header_icon_svg(kIconWindow)
        .is_click_enabled(true)
        .on_click([card_status]() {
            card_status->set("输出：触发了可点击 SettingsCard 导航事件");
            Toast("可用于跳转子设置页或打开对话框")
                .title("SettingsCard 点击")
                .severity(ToastSeverity::Informational)
                .show();
        })
        .bind(&RenderSettingsCard::set_directional_rim, use_rim)
}
.align_items(AlignItems::Stretch)
.spacing(8.0f))"
        },

        ControlExample {
            .title = "SettingsExpander：头部控件与嵌套子设置条目",
            .content = SettingsExpander("高级更新与显示选项")
                .description("头部可直接放置右侧开关，点击整行平滑展开子设置卡片列表")
                .header_icon_svg(kIconLayers)
                .expanded(true)
                .header_content(ToggleSwitch()
                    .checked(auto_update->get())
                    .on_change([auto_update, expander_status](bool on) {
                        auto_update->set(on);
                        expander_status->set(on ? "输出：自动更新已开启" : "输出：自动更新已关闭");
                    }))
                .items({
                    SettingsCard("更新通道")
                        .description("选择稳定版、预览版或每日构建通道")
                        .is_nested(true)
                        .child(ComboBox { "Stable 稳定版", "Beta 预览版", "Canary 每日构建" }
                            .selected_index(0)
                            .width(160.0f)
                            .on_change([expander_status](int, const std::string& label) {
                                expander_status->set("输出：已切换更新通道 - " + label);
                            })),
                    SettingsCard("界面缩放比例")
                        .description("拖动右侧 Slider 实时调整缩放百分比")
                        .is_nested(true)
                        .child(Slider(font_scale->get())
                            .range(75.0f, 150.0f)
                            .step(5.0f)
                            .width(160.0f)
                            .on_change([font_scale, expander_status](float v) {
                                font_scale->set(v);
                                expander_status->set("输出：界面缩放比例 = " + std::to_string(static_cast<int>(v)) + "%");
                            })),
                    SettingsCard("重置全部高级设置")
                        .description("将所有配置恢复到出厂默认值")
                        .is_nested(true)
                        .child(Button("重置").on_click([expander_status]() {
                            expander_status->set("输出：已重置所有高级设置");
                        }))
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, expander_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"(SettingsExpander("高级更新与显示选项")
    .description("头部可直接放置右侧开关，点击整行平滑展开子设置卡片列表")
    .header_icon_svg(kIconLayers)
    .expanded(true)
    .header_content(ToggleSwitch()
        .checked(auto_update->get())
        .on_change([auto_update, expander_status](bool on) {
            auto_update->set(on);
            expander_status->set(on ? "输出：自动更新已开启" : "输出：自动更新已关闭");
        }))
    .items({
        SettingsCard("更新通道")
            .description("选择稳定版、预览版或每日构建通道")
            .is_nested(true)
            .child(ComboBox { "Stable 稳定版", "Beta 预览版", "Canary 每日构建" }
                .selected_index(0)
                .width(160.0f)
                .on_change([expander_status](int, const std::string& label) {
                    expander_status->set("输出：已切换更新通道 - " + label);
                })),
        SettingsCard("界面缩放比例")
            .description("拖动右侧 Slider 实时调整缩放百分比")
            .is_nested(true)
            .child(Slider(font_scale->get())
                .range(75.0f, 150.0f)
                .step(5.0f)
                .width(160.0f)
                .on_change([font_scale, expander_status](float v) {
                    font_scale->set(v);
                    expander_status->set("输出：界面缩放比例 = " + std::to_string(static_cast<int>(v)) + "%");
                })),
        SettingsCard("重置全部高级设置")
            .description("将所有配置恢复到出厂默认值")
            .is_nested(true)
            .child(Button("重置").on_click([expander_status]() {
                expander_status->set("输出：已重置所有高级设置");
            }))
    }))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
