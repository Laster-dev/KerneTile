#include "../gallery_pages.hpp"

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        Text(subtitle).font_size(12.5f).bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

} // namespace

// ==================== NavigationView ====================
WidgetPtr build_navigation_view_page(GalleryApp& app) {
    return app.make_scroll_page(VStack {
        page_header(app, "NavigationView", "WinUI 3 完整导航视图：支持 Left / LeftCompact / LeftMinimal / Top 四种布局模式、弹性拉伸强调条、折叠态子菜单浮层、左滑手势展开与旋转设置齿轮。"),
        app.make_card(VStack {
            HStack {
                Text("切换内嵌 NavigationView 布局模式:").font_size(13.0f),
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
            .spacing(10.0f),
            Box {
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
                    std::string desc = "当前内嵌页面 ID: " + pid + " · 可切换上方布局模式或在折叠态点击「工作区」测试浮层子菜单。";
                    return Box {
                        VStack {
                            Label("页面: " + pid).variant(LabelVariant::Subtitle),
                            Text(desc).font_size(13.0f).bind(&RenderText::set_color, app.muted_text)
                        }.spacing(8.0f)
                    }.padding(18.0f, 20.0f);
                })
                .bind_two_way(app.demo_nav_selected)
                .bind(&RenderNavigationView::set_pane_display_mode, app.demo_nav_mode)
            }
            .height(340.0f)
            .border_width(1.0f)
            .corner_radius(8.0f)
            .theme_card(true)
        }
        .align_items(AlignItems::Stretch)
        .spacing(10.0f))
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
