#include "../gallery_pages.hpp"
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

constexpr const char* kMailSvg =
    "M5.25 4A3.25 3.25 0 0 0 2 7.25v9.5A3.25 3.25 0 0 0 5.25 20h13.5A3.25 3.25 0 0 0 22 16.75v-9.5A3.25 3.25 0 0 0 18.75 4H5.25ZM3.5 7.25c0-.97.78-1.75 1.75-1.75h13.5c.97 0 1.75.78 1.75 1.75v.56l-8.5 4.46-8.5-4.46v-.56Zm0 2.25 8.15 4.28a.75.75 0 0 0 .7 0l8.15-4.28v7.25c0 .97-.78 1.75-1.75 1.75H5.25a1.75 1.75 0 0 1-1.75-1.75V9.5Z";

constexpr const char* kSendSvg =
    "M5.69 3.1a1.25 1.25 0 0 0-1.69 1.5l1.98 6.4h6.27a.75.75 0 0 1 0 1.5H5.98L4 18.9a1.25 1.25 0 0 0 1.69 1.5l14.95-7.48a1.25 1.25 0 0 0 0-2.24L5.69 3.1Z";

constexpr const char* kReplySvg =
    "M10.28 5.22a.75.75 0 0 1 0 1.06L6.56 10h6.69A6.75 6.75 0 0 1 20 16.75v2a.75.75 0 0 1-1.5 0v-2a5.25 5.25 0 0 0-5.25-5.25H6.56l3.72 3.72a.75.75 0 1 1-1.06 1.06l-5-5a.75.75 0 0 1 0-1.06l5-5a.75.75 0 0 1 1.06 0Z";

constexpr const char* kCopySvg =
    "M5.5 4.625V16.5a2.5 2.5 0 0 0 2.5 2.5h7.375a2.25 2.25 0 0 1-2.125 1.5H8a4 4 0 0 1-4-4V6.75A2.25 2.25 0 0 1 5.5 4.625ZM9.25 2A2.25 2.25 0 0 0 7 4.25v11.5A2.25 2.25 0 0 0 9.25 18h7.5A2.25 2.25 0 0 0 19 15.75V4.25A2.25 2.25 0 0 0 16.75 2h-7.5ZM8.5 4.25a.75.75 0 0 1 .75-.75h7.5a.75.75 0 0 1 .75.75v11.5a.75.75 0 0 1-.75.75h-7.5a.75.75 0 0 1-.75-.75V4.25Z";

constexpr const char* kSaveSvg =
    "M5.25 3A2.25 2.25 0 0 0 3 5.25v13.5A2.25 2.25 0 0 0 5.25 21h13.5A2.25 2.25 0 0 0 21 18.75V7.96a2.25 2.25 0 0 0-.659-1.591l-2.71-2.71A2.25 2.25 0 0 0 16.04 3H5.25ZM4.5 5.25a.75.75 0 0 1 .75-.75H7v4.25A1.75 1.75 0 0 0 8.75 10.5h5.5A1.75 1.75 0 0 0 16 8.75V4.5h.04a.75.75 0 0 1 .53.22l2.71 2.71a.75.75 0 0 1 .22.53v10.79a.75.75 0 0 1-.75.75H17v-5.25A1.75 1.75 0 0 0 15.25 12.5h-6.5A1.75 1.75 0 0 0 7 14.25v5.25H5.25a.75.75 0 0 1-.75-.75V5.25Zm4 9a.25.25 0 0 1 .25-.25h6.5a.25.25 0 0 1 .25.25v5.25h-7v-5.25ZM8.5 4.5h6v4.25a.25.25 0 0 1-.25.25h-5.5a.25.25 0 0 1-.25-.25V4.5Z";

constexpr const char* kShareSvg =
    "M12 2.25a.75.75 0 0 1 .53.22l4.25 4.25a.75.75 0 0 1-1.06 1.06l-2.97-2.97V15a.75.75 0 0 1-1.5 0V4.81L8.28 7.78a.75.75 0 0 1-1.06-1.06l4.25-4.25a.75.75 0 0 1 .53-.22ZM4.75 13a.75.75 0 0 1 .75.75v4.5c0 .69.56 1.25 1.25 1.25h10.5c.69 0 1.25-.56 1.25-1.25v-4.5a.75.75 0 0 1 1.5 0v4.5A2.75 2.75 0 0 1 17.25 21H6.75A2.75 2.75 0 0 1 4 18.25v-4.5a.75.75 0 0 1 .75-.75Z";

constexpr const char* kDeleteSvg =
    "M10 3a2 2 0 0 0-2 2H4.75a.75.75 0 0 0 0 1.5h.58l.92 12.15A2.25 2.25 0 0 0 8.5 20.75h7a2.25 2.25 0 0 0 2.24-2.1l.92-12.15h.59a.75.75 0 0 0 0-1.5H16a2 2 0 0 0-2-2h-4Zm4.5 2h-5a.5.5 0 0 1 .5-.5h4a.5.5 0 0 1 .5.5Zm-7.66 1.5h10.32l-.91 12.04a.75.75 0 0 1-.75.71h-7a.75.75 0 0 1-.75-.71L6.84 6.5Z";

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

std::vector<MenuFlyoutItem> make_email_items(const std::shared_ptr<Property<std::string>>& out) {
    return {
        MenuFlyoutItem("发送")
            .shortcut("Ctrl+Enter")
            .svg_path(kSendSvg)
            .on_click([out]() { out->set("输出：已点击 发送"); }),
        MenuFlyoutItem("回复")
            .shortcut("Ctrl+R")
            .svg_path(kReplySvg)
            .on_click([out]() { out->set("输出：已点击 回复"); }),
        MenuFlyoutItem("全部回复")
            .shortcut("Ctrl+Shift+R")
            .svg_path(kReplySvg)
            .on_click([out]() { out->set("输出：已点击 全部回复"); })
    };
}

} // namespace

// ==================== DropDownButton & SplitButton ====================
WidgetPtr build_dropdown_button_page(GalleryApp& app) {
    auto dd_disabled = std::make_shared<Property<bool>>(false);
    auto dd_status = std::make_shared<Property<std::string>>("输出：等待选择");

    auto icon_dd_status = std::make_shared<Property<std::string>>("输出：等待选择");
    auto file_dd_status = std::make_shared<Property<std::string>>("输出：等待选择");

    auto split_accent = std::make_shared<Property<bool>>(true);
    auto split_disabled = std::make_shared<Property<bool>>(false);
    auto split_status = std::make_shared<Property<std::string>>("输出：等待点击");

    struct NamedColor {
        std::string name;
        Color color;
    };
    auto palette = std::make_shared<std::vector<NamedColor>>(std::vector<NamedColor>{
        {"蔚蓝",   Color{0.00f, 0.47f, 0.83f, 1.0f}},
        {"翠绿",   Color{0.06f, 0.72f, 0.51f, 1.0f}},
        {"琥珀金", Color{0.96f, 0.62f, 0.04f, 1.0f}},
        {"绯红",   Color{0.93f, 0.28f, 0.42f, 1.0f}},
        {"星紫",   Color{0.55f, 0.36f, 0.96f, 1.0f}}
    });
    auto active_color = std::make_shared<Property<Color>>((*palette)[0].color);
    auto active_color_name = std::make_shared<std::string>((*palette)[0].name);
    auto color_status = std::make_shared<Property<std::string>>("输出：当前颜色 蔚蓝");

    return app.make_scroll_page(VStack {
        page_header(app, "下拉与拆分按钮 (DropDownButton & SplitButton)",
                    "带下拉箭头的菜单触发按钮（DropDownButton），以及左侧主操作 + 右侧下拉菜单独立响应的拆分按钮（SplitButton）。"),

        // 1. 基础下拉按钮
        ControlExample {
            .title = "基础下拉按钮",
            .content = DropDownButton("邮件")
                .items(make_email_items(dd_status))
                .bind(&RenderDropDownButton::set_disabled, dd_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, dd_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("禁用按钮").bind_two_way(dd_disabled),
            .source_code = R"(DropDownButton("邮件")
    .items({
        MenuFlyoutItem("发送").shortcut("Ctrl+Enter").svg_path(kSendSvg)
            .on_click([dd_status]() { dd_status->set("输出：已点击 发送"); }),
        MenuFlyoutItem("回复").shortcut("Ctrl+R").svg_path(kReplySvg)
            .on_click([dd_status]() { dd_status->set("输出：已点击 回复"); }),
        MenuFlyoutItem("全部回复").shortcut("Ctrl+Shift+R").svg_path(kReplySvg)
            .on_click([dd_status]() { dd_status->set("输出：已点击 全部回复"); })
    })
    .bind(&RenderDropDownButton::set_disabled, dd_disabled))"
        },

        // 2. 纯图标下拉按钮
        ControlExample {
            .title = "纯图标下拉按钮",
            .content = DropDownButton("")
                .svg_path(kMailSvg)
                .items(make_email_items(icon_dd_status)),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, icon_dd_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(DropDownButton("")
    .svg_path(kMailSvg)
    .items({
        MenuFlyoutItem("发送").shortcut("Ctrl+Enter").svg_path(kSendSvg)
            .on_click([icon_dd_status]() { icon_dd_status->set("输出：已点击 发送"); }),
        MenuFlyoutItem("回复").shortcut("Ctrl+R").svg_path(kReplySvg)
            .on_click([icon_dd_status]() { icon_dd_status->set("输出：已点击 回复"); }),
        MenuFlyoutItem("全部回复").shortcut("Ctrl+Shift+R").svg_path(kReplySvg)
            .on_click([icon_dd_status]() { icon_dd_status->set("输出：已点击 全部回复"); })
    }))"
        },

        // 3. 图标与文字下拉按钮（动态 items_builder 实时同步勾选状态）
        ControlExample {
            .title = "图标与文字下拉按钮",
            .content = DropDownButton("文件")
                .svg_path(kSaveSvg)
                .items_builder([&app, file_dd_status]() -> std::vector<MenuFlyoutItem> {
                    return {
                        MenuFlyoutItem("保存文件")
                            .shortcut("Ctrl+S")
                            .svg_path(kSaveSvg)
                            .on_click([file_dd_status]() { file_dd_status->set("输出：保存文件 (Ctrl+S)"); }),
                        MenuFlyoutItem("复制内容")
                            .shortcut("Ctrl+C")
                            .svg_path(kCopySvg)
                            .on_click([file_dd_status]() { file_dd_status->set("输出：复制内容 (Ctrl+C)"); }),
                        MenuFlyoutItem("导出并分享")
                            .shortcut("Ctrl+Shift+E")
                            .svg_path(kShareSvg)
                            .on_click([file_dd_status]() { file_dd_status->set("输出：导出并分享"); }),
                        MenuFlyoutItem::separator(),
                        MenuFlyoutItem("自动保存")
                            .is_checkable(true)
                            .checked(app.menu_auto_save.get())
                            .on_click([&app, file_dd_status]() {
                                bool next = !app.menu_auto_save.get();
                                app.menu_auto_save.set(next);
                                file_dd_status->set(next ? "输出：自动保存已开启" : "输出：自动保存已关闭");
                            }),
                        MenuFlyoutItem("只读保护（已禁用）").disabled(true),
                        MenuFlyoutItem::separator(),
                        MenuFlyoutItem("删除项目")
                            .shortcut("Del")
                            .svg_path(kDeleteSvg)
                            .on_click([file_dd_status]() { file_dd_status->set("输出：删除项目"); })
                    };
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, file_dd_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"ktui(DropDownButton("文件")
    .svg_path(kSaveSvg)
    .items_builder([&app, file_dd_status]() -> std::vector<MenuFlyoutItem> {
        return {
            MenuFlyoutItem("保存文件").shortcut("Ctrl+S").svg_path(kSaveSvg)
                .on_click([file_dd_status]() { file_dd_status->set("输出：保存文件 (Ctrl+S)"); }),
            MenuFlyoutItem("复制内容").shortcut("Ctrl+C").svg_path(kCopySvg)
                .on_click([file_dd_status]() { file_dd_status->set("输出：复制内容 (Ctrl+C)"); }),
            MenuFlyoutItem("导出并分享").shortcut("Ctrl+Shift+E").svg_path(kShareSvg)
                .on_click([file_dd_status]() { file_dd_status->set("输出：导出并分享"); }),
            MenuFlyoutItem::separator(),
            MenuFlyoutItem("自动保存").is_checkable(true).checked(app.menu_auto_save.get())
                .on_click([&app, file_dd_status]() {
                    bool next = !app.menu_auto_save.get();
                    app.menu_auto_save.set(next);
                    file_dd_status->set(next ? "输出：自动保存已开启" : "输出：自动保存已关闭");
                }),
            MenuFlyoutItem("只读保护（已禁用）").disabled(true),
            MenuFlyoutItem::separator(),
            MenuFlyoutItem("删除项目").shortcut("Del").svg_path(kDeleteSvg)
                .on_click([file_dd_status]() { file_dd_status->set("输出：删除项目"); })
        };
    }))ktui"
        },

        // 4. 拆分按钮（标准/强调样式 + 禁用实时切换）
        ControlExample {
            .title = "主操作与下拉菜单拆分按钮 (SplitButton)",
            .content = SplitButton("保存")
                .svg_path(kSaveSvg)
                .accent(true)
                .items({
                    MenuFlyoutItem("另存为...")
                        .shortcut("Ctrl+Shift+S")
                        .svg_path(kSaveSvg)
                        .on_click([split_status]() { split_status->set("输出：菜单 -> 另存为..."); }),
                    MenuFlyoutItem("复制路径")
                        .shortcut("Ctrl+C")
                        .svg_path(kCopySvg)
                        .on_click([split_status]() { split_status->set("输出：菜单 -> 复制路径"); }),
                    MenuFlyoutItem("导出并分享")
                        .svg_path(kShareSvg)
                        .on_click([split_status]() { split_status->set("输出：菜单 -> 导出并分享"); })
                })
                .on_click([split_status]() {
                    split_status->set("输出：主操作 -> 立即保存");
                })
                .bind(&RenderSplitButton::set_accent, split_accent)
                .bind(&RenderSplitButton::set_disabled, split_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, split_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                Checkbox("强调样式").bind_two_way(split_accent),
                Checkbox("禁用按钮").bind_two_way(split_disabled)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(8.0f),
            .source_code = R"(SplitButton("保存")
    .svg_path(kSaveSvg)
    .accent(true)
    .items({
        MenuFlyoutItem("另存为...").shortcut("Ctrl+Shift+S").svg_path(kSaveSvg)
            .on_click([split_status]() { split_status->set("输出：菜单 -> 另存为..."); }),
        MenuFlyoutItem("复制路径").shortcut("Ctrl+C").svg_path(kCopySvg)
            .on_click([split_status]() { split_status->set("输出：菜单 -> 复制路径"); }),
        MenuFlyoutItem("导出并分享").svg_path(kShareSvg)
            .on_click([split_status]() { split_status->set("输出：菜单 -> 导出并分享"); })
    })
    .on_click([split_status]() { split_status->set("输出：主操作 -> 立即保存"); })
    .bind(&RenderSplitButton::set_accent, split_accent)
    .bind(&RenderSplitButton::set_disabled, split_disabled))"
        },

        // 5. 自定义内容拆分按钮（颜色选择器）
        ControlExample {
            .title = "自定义内容拆分按钮（颜色选择器）",
            .content = SplitButton("")
                .on_click([active_color_name, color_status]() {
                    color_status->set("输出：已应用颜色 " + *active_color_name);
                })
                .child(Box()
                    .size(24.0f, 18.0f)
                    .background_color(active_color->get())
                    .border(Color{0.0f, 0.0f, 0.0f, 0.22f}, 1.0f)
                    .corner_radius(3.0f)
                    .bind(&RenderDecoratedBox::set_background_color, active_color))
                .items_builder([palette, active_color, active_color_name, color_status]() {
                    std::vector<MenuFlyoutItem> items;
                    items.reserve(palette->size());
                    for (const auto& entry : *palette) {
                        items.push_back(MenuFlyoutItem(entry.name)
                            .checked(*active_color_name == entry.name)
                            .is_radio(true)
                            .trailing_widget(Box()
                                .size(14.0f, 14.0f)
                                .background_color(entry.color)
                                .border(Color{0.0f, 0.0f, 0.0f, 0.20f}, 1.0f)
                                .corner_radius(3.0f))
                            .on_click([entry, active_color, active_color_name, color_status]() {
                                *active_color_name = entry.name;
                                active_color->set(entry.color);
                                color_status->set("输出：当前颜色 " + entry.name);
                            }));
                    }
                    return items;
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, color_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(SplitButton("")
    .on_click([active_color_name, color_status]() {
        color_status->set("输出：已应用颜色 " + *active_color_name);
    })
    .child(Box()
        .size(24.0f, 18.0f)
        .background_color(active_color->get())
        .border(Color{0.0f, 0.0f, 0.0f, 0.22f}, 1.0f)
        .corner_radius(3.0f)
        .bind(&RenderDecoratedBox::set_background_color, active_color))
    .items_builder([palette, active_color, active_color_name, color_status]() {
        std::vector<MenuFlyoutItem> items;
        for (const auto& entry : *palette) {
            items.push_back(MenuFlyoutItem(entry.name)
                .checked(*active_color_name == entry.name)
                .is_radio(true)
                .trailing_widget(Box()
                    .size(14.0f, 14.0f)
                    .background_color(entry.color)
                    .border(Color{0.0f, 0.0f, 0.0f, 0.20f}, 1.0f)
                    .corner_radius(3.0f))
                .on_click([entry, active_color, active_color_name, color_status]() {
                    *active_color_name = entry.name;
                    active_color->set(entry.color);
                    color_status->set("输出：当前颜色 " + entry.name);
                }));
        }
        return items;
    }))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
