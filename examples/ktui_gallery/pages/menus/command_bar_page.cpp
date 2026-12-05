#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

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

// ==================== CommandBar ====================
WidgetPtr build_command_bar_page(GalleryApp& app) {
    auto label_pos_idx = std::make_shared<Property<int>>(0);
    auto label_pos     = std::make_shared<Property<CommandBarDefaultLabelPosition>>(CommandBarDefaultLabelPosition::Right);

    auto bar_width    = std::make_shared<Property<float>>(320.0f);
    auto width_status = std::make_shared<Property<std::string>>(
        "输出：当前固定宽度 320 px（主命令自动按需折叠进右侧 ... 菜单）");

    auto make_primary_cmds = [&app]() -> std::vector<CommandBarItem> {
        return {
            CommandBarItem("保存").svg_path(kSaveSvg).shortcut("Ctrl+S")
                .on_click([&app]() { app.commandbar_status.set("输出：已点击「保存」"); }),
            CommandBarItem("复制").svg_path(kCopySvg).shortcut("Ctrl+C")
                .on_click([&app]() { app.commandbar_status.set("输出：已点击「复制」"); }),
            CommandBarItem("分享").svg_path(kShareSvg)
                .on_click([&app]() { app.commandbar_status.set("输出：已点击「分享」"); }),
            CommandBarItem::separator(),
            CommandBarItem("自动保存").svg_path(kSaveSvg).is_toggle(true).checked(true)
                .on_toggle([&app](bool on) {
                    app.commandbar_status.set(on ? "输出：Toggle 自动保存已开启" : "输出：Toggle 自动保存已关闭");
                }),
            CommandBarItem("删除").svg_path(kDeleteSvg).shortcut("Del")
                .on_click([&app]() { app.commandbar_status.set("输出：已点击「删除」"); })
        };
    };

    auto make_secondary_cmds = [&app]() -> std::vector<CommandBarItem> {
        return {
            CommandBarItem("导出为 PDF").svg_path(kShareSvg).shortcut("Ctrl+P")
                .on_click([&app]() { app.commandbar_status.set("输出：二级命令「导出为 PDF」"); }),
            CommandBarItem::separator(),
            CommandBarItem("清空缓存").svg_path(kDeleteSvg)
                .on_click([&app]() { app.commandbar_status.set("输出：二级命令「清空缓存」"); })
        };
    };

    app.commandbar_status.set("输出：CommandBar 就绪，点击命令项或右侧 ... 展开二级菜单");

    return app.make_scroll_page(VStack {
        page_header(app, "命令工具栏 (CommandBar)",
                    "WinUI 3 命令工具栏，支持普通命令按钮、Toggle 开关项、分隔线、Right / Bottom / Collapsed 标签布局与窄宽度自适应溢出到 ... 菜单。"),

        ControlExample {
            .title = "标签布局切换 (Right / Bottom / Collapsed) 与二级命令菜单",
            .content = CommandBar(make_primary_cmds())
                .content("文档操作")
                .secondary_commands(make_secondary_cmds())
                .default_label_position(CommandBarDefaultLabelPosition::Right)
                .bind(&RenderCommandBar::set_default_label_position, label_pos),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.commandbar_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                TextBlock("标签位置").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                SegmentedControl {
                    SegmentedItem("Right (图标左)"),
                    SegmentedItem("Bottom (经典底)"),
                    SegmentedItem("Collapsed (仅图标)")
                }
                .on_change([&app, label_pos](int idx) {
                    static constexpr CommandBarDefaultLabelPosition kPos[] = {
                        CommandBarDefaultLabelPosition::Right,
                        CommandBarDefaultLabelPosition::Bottom,
                        CommandBarDefaultLabelPosition::Collapsed
                    };
                    static constexpr const char* kNames[] = {"Right", "Bottom", "Collapsed"};
                    if (idx >= 0 && idx < 3) {
                        label_pos->set(kPos[idx]);
                        app.commandbar_status.set(std::string("输出：已切换标签位置为 ") + kNames[idx]);
                    }
                })
                .bind_two_way(label_pos_idx)
            }
            .align_items(AlignItems::Center)
            .spacing(10.0f),
            .stacked_layout = true,
            .source_code = R"ktui(CommandBar({
    CommandBarItem("保存").svg_path(kSaveSvg).shortcut("Ctrl+S")
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「保存」"); }),
    CommandBarItem("复制").svg_path(kCopySvg).shortcut("Ctrl+C")
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「复制」"); }),
    CommandBarItem("分享").svg_path(kShareSvg)
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「分享」"); }),
    CommandBarItem::separator(),
    CommandBarItem("自动保存").svg_path(kSaveSvg).is_toggle(true).checked(true)
        .on_toggle([&app](bool on) {
            app.commandbar_status.set(on ? "输出：Toggle 自动保存已开启" : "输出：Toggle 自动保存已关闭");
        }),
    CommandBarItem("删除").svg_path(kDeleteSvg).shortcut("Del")
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「删除」"); })
})
    .content("文档操作")
    .secondary_commands({
        CommandBarItem("导出为 PDF").svg_path(kShareSvg).shortcut("Ctrl+P")
            .on_click([&app]() { app.commandbar_status.set("输出：二级命令「导出为 PDF」"); }),
        CommandBarItem::separator(),
        CommandBarItem("清空缓存").svg_path(kDeleteSvg)
            .on_click([&app]() { app.commandbar_status.set("输出：二级命令「清空缓存」"); })
    })
    .default_label_position(CommandBarDefaultLabelPosition::Right)
    .bind(&RenderCommandBar::set_default_label_position, label_pos))ktui"
        },

        ControlExample {
            .title = "窄宽度自适应溢出测试（超出部分自动折叠至 ... 溢出菜单）",
            .content = Box(
                CommandBar(make_primary_cmds())
                    .content("自适应栏")
                    .secondary_commands(make_secondary_cmds())
                    .default_label_position(CommandBarDefaultLabelPosition::Right)
                    .width(320.0f)
                    .bind(&RenderCommandBar::set_width, bar_width)
            )
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
            .corner_radius(6.0f)
            .padding(6.0f, 8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, width_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                TextBlock("工具栏宽度").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                Slider(320.0f)
                    .range(180.0f, 560.0f)
                    .step(20.0f)
                    .width(180.0f)
                    .on_change([bar_width, width_status](float w) {
                        bar_width->set(w);
                        width_status->set("输出：当前固定宽度 " +
                                          std::to_string(static_cast<int>(std::lround(w))) +
                                          " px（点击右侧 ... 查看自动溢出的主命令与二级命令）");
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(10.0f),
            .stacked_layout = true,
            .source_code = R"ktui(CommandBar({
    CommandBarItem("保存").svg_path(kSaveSvg).shortcut("Ctrl+S")
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「保存」"); }),
    CommandBarItem("复制").svg_path(kCopySvg).shortcut("Ctrl+C")
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「复制」"); }),
    CommandBarItem("分享").svg_path(kShareSvg)
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「分享」"); }),
    CommandBarItem::separator(),
    CommandBarItem("自动保存").svg_path(kSaveSvg).is_toggle(true).checked(true)
        .on_toggle([&app](bool on) {
            app.commandbar_status.set(on ? "输出：Toggle 自动保存已开启" : "输出：Toggle 自动保存已关闭");
        }),
    CommandBarItem("删除").svg_path(kDeleteSvg).shortcut("Del")
        .on_click([&app]() { app.commandbar_status.set("输出：已点击「删除」"); })
})
    .content("自适应栏")
    .secondary_commands(make_secondary_cmds())
    .default_label_position(CommandBarDefaultLabelPosition::Right)
    .width(320.0f)
    .bind(&RenderCommandBar::set_width, bar_width))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
