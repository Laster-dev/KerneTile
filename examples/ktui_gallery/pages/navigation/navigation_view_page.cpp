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

// ==================== NavigationView ====================
WidgetPtr build_navigation_view_page(GalleryApp& app) {
    auto nav_status = std::make_shared<Property<std::string>>(
        "输出：当前页面 ID = " + app.demo_nav_selected.get() +
        " | 侧栏状态 = " + (app.demo_nav_pane_open.get() ? "展开" : "折叠"));

    auto top_selected = std::make_shared<Property<std::string>>("home");
    auto top_status   = std::make_shared<Property<std::string>>(
        "输出：顶部水平导航当前页面 = home");

    return app.make_scroll_page(VStack {
        page_header(app, "导航视图 (NavigationView)",
                    "WinUI 3 完整导航框架：支持 Left / LeftCompact / LeftMinimal / Top 四种布局模式、弹性拉伸强调条、折叠态浮层子菜单、内置搜索框、返回历史与旋转设置齿轮。"),

        ControlExample {
            .title = "多布局模式与嵌套子菜单 (Left / LeftCompact / LeftMinimal / Top)",
            .content = Box {
                NavigationView {
                    NavigationViewItem("overview", "概览", NavigationIcon::Home),
                    NavigationViewItem("workspace", "工作区", NavigationIcon::Controls)
                        .badge("2")
                        .expanded(true)
                        .children({
                            NavigationViewItem("files", "项目文件"),
                            NavigationViewItem("tasks", "构建任务")
                        }),
                    NavigationViewItem("analytics", "性能遥测", NavigationIcon::Progress)
                }
                .pane_title("示例导航")
                .selected_id(app.demo_nav_selected.get())
                .pane_display_mode(app.demo_nav_mode.get())
                .is_pane_open(app.demo_nav_pane_open.get())
                .is_pane_toggle_button_visible(true)
                .is_back_button_visible(true)
                .is_settings_visible(true)
                .open_pane_length(190.0f)
                .page_builder([&app](const std::string& pid) -> WidgetPtr {
                    const std::string desc = "当前内嵌页面 ID: " + pid + "（可切换下方布局模式或在折叠态点击「工作区」测试浮层子菜单）";
                    return Box {
                        VStack {
                            Label("页面: " + pid).variant(LabelVariant::Subtitle),
                            TextBlock(desc)
                                .font_size(13.0f)
                                .overflow(TextOverflow::Wrap)
                                .is_text_selection_enabled(true)
                                .bind(&RenderTextBlock::set_color, app.muted_text)
                        }
                        .align_items(AlignItems::Stretch)
                        .spacing(8.0f)
                    }.padding(18.0f, 20.0f);
                })
                .on_change([&app, nav_status](const std::string& pid) {
                    nav_status->set("输出：当前页面 ID = " + pid +
                                    " | 侧栏状态 = " + (app.demo_nav_pane_open.get() ? "展开" : "折叠"));
                })
                .on_pane_toggled([nav_status, &app](bool open) {
                    app.demo_nav_pane_open.set(open);
                    nav_status->set("输出：当前页面 ID = " + app.demo_nav_selected.get() +
                                    " | 侧栏状态 = " + (open ? "展开" : "折叠"));
                })
                .bind_two_way(app.demo_nav_selected)
                .bind(&RenderNavigationView::set_pane_display_mode, app.demo_nav_mode)
                .bind(app.demo_nav_pane_open, [](RenderNavigationView& n, bool open) {
                    n.set_pane_open(open, false);
                })
            }
            .height(330.0f)
            .border_width(1.0f)
            .corner_radius(8.0f)
            .theme_card(true),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, nav_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Wrap {
                HStack {
                    TextBlock("布局模式").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    ComboBox {
                        ComboBoxItem("Left (展开侧边栏)"),
                        ComboBoxItem("LeftCompact (紧凑图标栏)"),
                        ComboBoxItem("LeftMinimal (极简汉堡菜单)"),
                        ComboBoxItem("Top (顶部水平导航)")
                    }
                    .width(220.0f)
                    .on_change([&app](int idx, const std::string&) {
                        app.demo_nav_mode_idx.set(idx);
                        switch (idx) {
                            case 1: app.demo_nav_mode.set(NavigationPaneDisplayMode::LeftCompact); break;
                            case 2: app.demo_nav_mode.set(NavigationPaneDisplayMode::LeftMinimal); break;
                            case 3: app.demo_nav_mode.set(NavigationPaneDisplayMode::Top); break;
                            default: app.demo_nav_mode.set(NavigationPaneDisplayMode::Left); break;
                        }
                    })
                    .bind_two_way(app.demo_nav_mode_idx)
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                ToggleSwitch()
                    .label("展开左侧面板 (is_pane_open)")
                    .checked(app.demo_nav_pane_open.get())
                    .bind_two_way(app.demo_nav_pane_open)
            }
            .spacing(14.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Box {
    NavigationView {
        NavigationViewItem("overview", "概览", NavigationIcon::Home),
        NavigationViewItem("workspace", "工作区", NavigationIcon::Controls)
            .badge("2")
            .expanded(true)
            .children({
                NavigationViewItem("files", "项目文件"),
                NavigationViewItem("tasks", "构建任务")
            }),
        NavigationViewItem("analytics", "性能遥测", NavigationIcon::Progress)
    }
    .pane_title("示例导航")
    .is_pane_open(true)
    .is_pane_toggle_button_visible(true)
    .is_back_button_visible(true)
    .is_settings_visible(true)
    .open_pane_length(190.0f)
    .page_builder([&app](const std::string& pid) -> WidgetPtr {
        const std::string desc = "当前内嵌页面 ID: " + pid + "（可切换下方布局模式或在折叠态点击「工作区」测试浮层子菜单）";
        return Box {
            VStack {
                Label("页面: " + pid).variant(LabelVariant::Subtitle),
                TextBlock(desc)
                    .font_size(13.0f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_color, app.muted_text)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f)
        }.padding(18.0f, 20.0f);
    })
    .on_change([nav_status, pane_open](const std::string& pid) {
        nav_status->set("输出：当前页面 ID = " + pid +
                        " | 侧栏状态 = " + (pane_open->get() ? "展开" : "折叠"));
    })
    .on_pane_toggled([pane_open, nav_status, &app](bool open) {
        pane_open->set(open);
        nav_status->set("输出：当前页面 ID = " + app.demo_nav_selected.get() +
                        " | 侧栏状态 = " + (open ? "展开" : "折叠"));
    })
    .bind_two_way(app.demo_nav_selected)
    .bind(&RenderNavigationView::set_pane_display_mode, app.demo_nav_mode)
    .bind(pane_open, [](RenderNavigationView& n, bool open) {
        n.set_pane_open(open, false);
    })
}
.height(330.0f)
.border_width(1.0f)
.corner_radius(8.0f)
.theme_card(true))ktui"
        },

        ControlExample {
            .title = "顶部水平导航栏与自定义头部标题 (Top Mode + Header + Footer)",
            .content = Box {
                NavigationView {
                    NavigationViewItem("home", "主页", NavigationIcon::Home),
                    NavigationViewItem("library", "媒体库", NavigationIcon::Media),
                    NavigationViewItem("downloads", "下载中心", NavigationIcon::Collections).badge("5")
                }
                .footer_items({
                    NavigationViewItem("help", "帮助与文档", NavigationIcon::Info)
                })
                .pane_display_mode(NavigationPaneDisplayMode::Top)
                .header("媒体中心")
                .is_back_button_visible(false)
                .is_settings_visible(true)
                .page_builder([&app](const std::string& pid) -> WidgetPtr {
                    return Box {
                        TextBlock("顶部导航当前视图: " + pid + "（点击右侧齿轮图标可预览设置入口与旋转动效）")
                            .font_size(13.0f)
                            .overflow(TextOverflow::Wrap)
                            .is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }.padding(18.0f, 20.0f);
                })
                .on_change([top_status](const std::string& pid) {
                    top_status->set("输出：顶部水平导航当前页面 = " + pid);
                })
                .bind_two_way(top_selected)
            }
            .height(210.0f)
            .border_width(1.0f)
            .corner_radius(8.0f)
            .theme_card(true),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, top_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(Box {
    NavigationView {
        NavigationViewItem("home", "主页", NavigationIcon::Home),
        NavigationViewItem("library", "媒体库", NavigationIcon::Media),
        NavigationViewItem("downloads", "下载中心", NavigationIcon::Collections).badge("5")
    }
    .footer_items({
        NavigationViewItem("help", "帮助与文档", NavigationIcon::Info)
    })
    .pane_display_mode(NavigationPaneDisplayMode::Top)
    .header("媒体中心")
    .is_back_button_visible(false)
    .is_settings_visible(true)
    .page_builder([&app](const std::string& pid) -> WidgetPtr {
        return Box {
            TextBlock("顶部导航当前视图: " + pid + "（点击右侧齿轮图标可预览设置入口与旋转动效）")
                .font_size(13.0f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text)
        }.padding(18.0f, 20.0f);
    })
    .on_change([top_status](const std::string& pid) {
        top_status->set("输出：顶部水平导航当前页面 = " + pid);
    })
    .bind_two_way(top_selected)
}
.height(210.0f)
.border_width(1.0f)
.corner_radius(8.0f)
.theme_card(true))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
