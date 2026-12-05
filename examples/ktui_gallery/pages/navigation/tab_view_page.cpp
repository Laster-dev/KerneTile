#include "../gallery_pages.hpp"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

constexpr const char* kSaveSvg =
    "M5.25 3A2.25 2.25 0 0 0 3 5.25v13.5A2.25 2.25 0 0 0 5.25 21h13.5A2.25 2.25 0 0 0 21 18.75V7.96a2.25 2.25 0 0 0-.659-1.591l-2.71-2.71A2.25 2.25 0 0 0 16.04 3H5.25ZM4.5 5.25a.75.75 0 0 1 .75-.75H7v4.25A1.75 1.75 0 0 0 8.75 10.5h5.5A1.75 1.75 0 0 0 16 8.75V4.5h.04a.75.75 0 0 1 .53.22l2.71 2.71a.75.75 0 0 1 .22.53v10.79a.75.75 0 0 1-.75.75H17v-5.25A1.75 1.75 0 0 0 15.25 12.5h-6.5A1.75 1.75 0 0 0 7 14.25v5.25H5.25a.75.75 0 0 1-.75-.75V5.25Zm4 9a.25.25 0 0 1 .25-.25h6.5a.25.25 0 0 1 .25.25v5.25h-7v-5.25ZM8.5 4.5h6v4.25a.25.25 0 0 1-.25.25h-5.5a.25.25 0 0 1-.25-.25V4.5Z";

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

// ==================== TabView ====================
WidgetPtr build_tab_view_page(GalleryApp& app) {
    auto show_add_btn = std::make_shared<Property<bool>>(app.tab_show_add_btn);
    auto tab_status   = std::make_shared<Property<std::string>>(
        "输出：当前选中标签 #" + std::to_string(app.tab_selected.get()) +
        " | 总标签数 " + std::to_string(app.tab_items.get().size()));

    auto static_tab_idx    = std::make_shared<Property<int>>(0);
    auto static_tab_status = std::make_shared<Property<std::string>>(
        "输出：静态视图当前页 overview（支持左/右方向键切换）");

    return app.make_scroll_page(VStack {
        page_header(app, "多标签页 (TabView)",
                    "WinUI 3 多标签页控件（Windows Terminal / Edge 风格）：选中标签无缝融底、单标签关闭 (x)、动态新建 (+) 以及左右方向键切换。"),

        ControlExample {
            .title = "动态可增删多标签页（支持新建 + / 关闭 x / 固定首标签）",
            .content = TabView(app.tab_items.get())
                .is_add_tab_button_visible(app.tab_show_add_btn)
                .selected_index(app.tab_selected.get())
                .height(250.0f)
                .content_builder([&app](const std::string& tab_id) -> WidgetPtr {
                    return Box {
                        VStack {
                            Label("当前标签页: " + tab_id).variant(LabelVariant::Subtitle),
                            TextBlock("点击顶部「+」可动态新建标签页，点击标签右侧「x」可关闭可关闭标签页；首标签「欢迎页」设置为不可关闭 (is_closable = false)。")
                                .font_size(13.0f)
                                .overflow(TextOverflow::Wrap)
                                .is_text_selection_enabled(true)
                                .bind(&RenderTextBlock::set_color, app.muted_text),
                            HStack {
                                Label("Tab ID: " + tab_id).variant(LabelVariant::Accent).pill(true),
                                Label("GPU 硬件合成").variant(LabelVariant::Success).pill(true)
                            }
                            .align_items(AlignItems::Center)
                            .spacing(8.0f)
                        }
                        .align_items(AlignItems::Stretch)
                        .spacing(10.0f)
                    }.padding(18.0f, 20.0f);
                })
                .on_change([&app, tab_status](int idx) {
                    app.tab_selected.set(idx);
                    tab_status->set("输出：当前选中标签 #" + std::to_string(idx) +
                                    " | 总标签数 " + std::to_string(app.tab_items.get().size()));
                })
                .on_tab_close([&app, tab_status](int idx) {
                    auto list = app.tab_items.get();
                    if (idx >= 0 && idx < static_cast<int>(list.size())) {
                        const std::string closed_title = list[static_cast<size_t>(idx)].header();
                        list.erase(list.begin() + idx);
                        int next_sel = std::min(app.tab_selected.get(), static_cast<int>(list.size()) - 1);
                        app.tab_items.set(std::move(list));
                        app.tab_selected.set(std::max(0, next_sel));
                        tab_status->set("输出：已关闭「" + closed_title + "」，剩余 " +
                                        std::to_string(app.tab_items.get().size()) + " 个标签");
                    }
                })
                .on_add_tab([&app, tab_status]() {
                    auto list = app.tab_items.get();
                    int n = app.tab_seq++;
                    list.push_back(TabViewItem("文档 #" + std::to_string(n))
                        .id("tab_" + std::to_string(n))
                        .svg_path(kSaveSvg)
                        .is_closable(true));
                    int new_idx = static_cast<int>(list.size()) - 1;
                    app.tab_items.set(std::move(list));
                    app.tab_selected.set(new_idx);
                    tab_status->set("输出：新建「文档 #" + std::to_string(n) + "」，总标签数 " +
                                    std::to_string(app.tab_items.get().size()));
                })
                .bind(&RenderTabView::set_add_tab_button_visible, show_add_btn)
                .bind(&RenderTabView::set_tabs_value, app.tab_items)
                .bind_two_way(app.tab_selected),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, tab_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                ToggleSwitch()
                    .label("显示新建 (+) 按钮")
                    .checked(app.tab_show_add_btn)
                    .on_change([&app](bool v) { app.tab_show_add_btn = v; })
                    .bind_two_way(show_add_btn),
                Button("重置默认标签")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app, tab_status]() {
                        app.tab_items.set({
                            TabViewItem("欢迎页").id("tab_1").is_closable(false),
                            TabViewItem("renderer.cpp").id("tab_2").is_closable(true),
                            TabViewItem("tab_view.hpp").id("tab_3").is_closable(true)
                        });
                        app.tab_selected.set(0);
                        tab_status->set("输出：已重置为默认 3 个标签页");
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"ktui(TabView(app.tab_items.get())
    .is_add_tab_button_visible(true)
    .height(250.0f)
    .content_builder([&app](const std::string& tab_id) -> WidgetPtr {
        return Box {
            VStack {
                Label("当前标签页: " + tab_id).variant(LabelVariant::Subtitle),
                TextBlock("点击顶部「+」可动态新建标签页，点击标签右侧「x」可关闭可关闭标签页；首标签「欢迎页」设置为不可关闭 (is_closable = false)。")
                    .font_size(13.0f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_color, app.muted_text),
                HStack {
                    Label("Tab ID: " + tab_id).variant(LabelVariant::Accent).pill(true),
                    Label("GPU 硬件合成").variant(LabelVariant::Success).pill(true)
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f)
        }.padding(18.0f, 20.0f);
    })
    .on_change([&app, tab_status](int idx) {
        app.tab_selected.set(idx);
        tab_status->set("输出：当前选中标签 #" + std::to_string(idx) +
                        " | 总标签数 " + std::to_string(app.tab_items.get().size()));
    })
    .on_tab_close([&app, tab_status](int idx) {
        auto list = app.tab_items.get();
        if (idx >= 0 && idx < static_cast<int>(list.size())) {
            const std::string closed_title = list[static_cast<size_t>(idx)].header();
            list.erase(list.begin() + idx);
            int next_sel = std::min(app.tab_selected.get(), static_cast<int>(list.size()) - 1);
            app.tab_items.set(std::move(list));
            app.tab_selected.set(std::max(0, next_sel));
            tab_status->set("输出：已关闭「" + closed_title + "」，剩余 " +
                            std::to_string(app.tab_items.get().size()) + " 个标签");
        }
    })
    .on_add_tab([&app, tab_status]() {
        auto list = app.tab_items.get();
        int n = app.tab_seq++;
        list.push_back(TabViewItem("文档 #" + std::to_string(n))
            .id("tab_" + std::to_string(n))
            .svg_path(kSaveSvg)
            .is_closable(true));
        int new_idx = static_cast<int>(list.size()) - 1;
        app.tab_items.set(std::move(list));
        app.tab_selected.set(new_idx);
        tab_status->set("输出：新建「文档 #" + std::to_string(n) + "」，总标签数 " +
                        std::to_string(app.tab_items.get().size()));
    })
    .bind(&RenderTabView::set_add_tab_button_visible, show_add_btn)
    .bind(&RenderTabView::set_tabs_value, app.tab_items)
    .bind_two_way(app.tab_selected))ktui"
        },

        ControlExample {
            .title = "不可新建静态视图选项卡（固定页签 + 左右方向键切换）",
            .content = TabView {
                TabViewItem("概览").id("overview").is_closable(false),
                TabViewItem("构建日志").id("build_log").svg_path(kSaveSvg).is_closable(false),
                TabViewItem("编译配置").id("config").is_closable(false)
            }
            .is_add_tab_button_visible(false)
            .height(176.0f)
            .content_builder([&app](const std::string& id) -> WidgetPtr {
                std::string desc;
                if (id == "overview") desc = "模块状态正常，0 个警告，动态图集命中率 99.6%。";
                else if (id == "build_log") desc = "[Clang-CL] Release 构建完成，耗时 5.4 s。";
                else desc = "C++20 / HiDPI PixelSnapping / Fluent 2 Motion 开启。";
                return Box(
                    VStack {
                        Label("静态面板: " + id).variant(LabelVariant::Subtitle),
                        TextBlock(desc).font_size(13.0f).is_text_selection_enabled(true)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }.spacing(8.0f)
                ).padding(16.0f, 18.0f);
            })
            .on_change([static_tab_status](int idx) {
                static constexpr const char* kIds[] = {"overview", "build_log", "config"};
                if (idx >= 0 && idx < 3) {
                    static_tab_status->set(std::string("输出：静态视图当前页 ") + kIds[idx]);
                }
            })
            .bind_two_way(static_tab_idx),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, static_tab_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(TabView {
    TabViewItem("概览").id("overview").is_closable(false),
    TabViewItem("构建日志").id("build_log").svg_path(kSaveSvg).is_closable(false),
    TabViewItem("编译配置").id("config").is_closable(false)
}
.is_add_tab_button_visible(false)
.height(176.0f)
.content_builder([&app](const std::string& id) -> WidgetPtr {
    std::string desc;
    if (id == "overview") desc = "模块状态正常，0 个警告，动态图集命中率 99.6%。";
    else if (id == "build_log") desc = "[Clang-CL] Release 构建完成，耗时 5.4 s。";
    else desc = "C++20 / HiDPI PixelSnapping / Fluent 2 Motion 开启。";
    return Box(
        VStack {
            Label("静态面板: " + id).variant(LabelVariant::Subtitle),
            TextBlock(desc).font_size(13.0f).is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text)
        }.spacing(8.0f)
    ).padding(16.0f, 18.0f);
})
.on_change([static_tab_status](int idx) {
    static constexpr const char* kIds[] = {"overview", "build_log", "config"};
    if (idx >= 0 && idx < 3) {
        static_tab_status->set(std::string("输出：静态视图当前页 ") + kIds[idx]);
    }
})
.bind_two_way(static_tab_idx))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
