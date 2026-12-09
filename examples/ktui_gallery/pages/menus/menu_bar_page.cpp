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

// ==================== MenuBar ====================
WidgetPtr build_menu_bar_page(GalleryApp& app) {
    auto status = std::make_shared<Property<std::string>>(
        "输出：点击顶部菜单项体验 Hot-Track 切换与多级下拉菜单");
    auto show_status_bar = std::make_shared<bool>(true);
    auto zoom_level = std::make_shared<int>(100);

    return app.make_scroll_page(VStack {
        page_header(app, "顶部菜单栏 (MenuBar)",
                    "WinUI 3 桌面应用顶部菜单栏控件：支持鼠标滑过自动切换展开 (Hot-Track)、预测锥防误触、勾选/单选菜单项、快捷键提示与多级级联子菜单。"),

        ControlExample {
            .title = "标准应用菜单栏（文件 / 编辑 / 查看 / 帮助）",
            .content = MenuBar {
                MenuBarItem("文件", {
                    MenuFlyoutItem("新建").shortcut("Ctrl+N").on_click([status]() {
                        status->set("输出：执行「文件 -> 新建」");
                    }),
                    MenuFlyoutItem("打开...").shortcut("Ctrl+O").on_click([status]() {
                        status->set("输出：执行「文件 -> 打开...」");
                    }),
                    MenuFlyoutItem("保存").shortcut("Ctrl+S").on_click([status]() {
                        status->set("输出：执行「文件 -> 保存」");
                    }),
                    MenuFlyoutItem::separator(),
                    MenuFlyoutItem("导出为").sub_items({
                        MenuFlyoutItem("PNG 图像").on_click([status]() { status->set("输出：导出为 PNG 图像"); }),
                        MenuFlyoutItem("PDF 文档").on_click([status]() { status->set("输出：导出为 PDF 文档"); }),
                        MenuFlyoutItem("SVG 矢量图").on_click([status]() { status->set("输出：导出为 SVG 矢量图"); })
                    })
                }),
                MenuBarItem("编辑", {
                    MenuFlyoutItem("撤销").shortcut("Ctrl+Z").on_click([status]() { status->set("输出：执行「编辑 -> 撤销」"); }),
                    MenuFlyoutItem("重做").shortcut("Ctrl+Y").on_click([status]() { status->set("输出：执行「编辑 -> 重做」"); }),
                    MenuFlyoutItem::separator(),
                    MenuFlyoutItem("剪切").shortcut("Ctrl+X").on_click([status]() { status->set("输出：执行「编辑 -> 剪切」"); }),
                    MenuFlyoutItem("复制").shortcut("Ctrl+C").on_click([status]() { status->set("输出：执行「编辑 -> 复制」"); }),
                    MenuFlyoutItem("粘贴").shortcut("Ctrl+V").on_click([status]() { status->set("输出：执行「编辑 -> 粘贴」"); })
                }),
                MenuBarItem("查看", {
                    MenuFlyoutItem("状态栏")
                        .is_checkable(true)
                        .checked(*show_status_bar)
                        .on_click([status, show_status_bar]() {
                            *show_status_bar = !*show_status_bar;
                            status->set(std::string("输出：状态栏已") + (*show_status_bar ? "显示" : "隐藏"));
                        }),
                    MenuFlyoutItem::separator(),
                    MenuFlyoutItem("缩放").sub_items({
                        MenuFlyoutItem("75%").radio(true).checked(*zoom_level == 75).on_click([status, zoom_level]() { *zoom_level = 75; status->set("输出：缩放 75%"); }),
                        MenuFlyoutItem("100%").radio(true).checked(*zoom_level == 100).on_click([status, zoom_level]() { *zoom_level = 100; status->set("输出：缩放 100%"); }),
                        MenuFlyoutItem("125%").radio(true).checked(*zoom_level == 125).on_click([status, zoom_level]() { *zoom_level = 125; status->set("输出：缩放 125%"); })
                    })
                }),
                MenuBarItem("帮助", {
                    MenuFlyoutItem("关于 KerneTile").on_click([status]() {
                        status->set("输出：执行「帮助 -> 关于 KerneTile」");
                    })
                })
            },
            .output = TextBlock(status->get())
                .font_size(12.0f)
                .bind(&RenderTextBlock::set_text, *status)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code =
                "MenuBar {\n"
                "    MenuBarItem(\"文件\", {\n"
                "        MenuFlyoutItem(\"新建\").shortcut(\"Ctrl+N\"),\n"
                "        MenuFlyoutItem(\"保存\").shortcut(\"Ctrl+S\")\n"
                "    }),\n"
                "    MenuBarItem(\"编辑\", { ... })\n"
                "};"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(16.0f));
}

} // namespace gallery::pages
