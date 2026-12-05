#include "../gallery_pages.hpp"
#include <cmath>
#include <memory>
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

// ==================== MenuFlyout, MenuBar & ContextMenu ====================
WidgetPtr build_menu_flyout_page(GalleryApp& app) {
    struct MenuDemoState {
        bool show_minimap{true};
        bool word_wrap{false};
        bool gpu_overlay{true};
        int zoom_idx{1};
        int sort_idx{0};
        int density_idx{1};
        double font_pt{14.0};
        float opacity{85.0f};
        double rating{4.0};
    };
    auto st = std::make_shared<MenuDemoState>();
    auto rich_status = std::make_shared<Property<std::string>>(
        "输出：小地图=开 | 自动换行=关 | 缩放=100% | 密度=标准 | 排序=名称 | 字号=14pt | 不透明度=85%");

    app.menu_status.set("输出：点击顶部菜单栏或右键下方展示区触发弹出菜单");

    auto refresh_st = [st, rich_status]() {
        static constexpr const char* kZooms[4] = {"75%", "100%", "125%", "150%"};
        static constexpr const char* kSorts[3] = {"名称", "修改日期", "体积"};
        static constexpr const char* kDens[3]  = {"紧凑", "标准", "宽松"};
        rich_status->set(std::string("输出：小地图=") + (st->show_minimap ? "开" : "关") +
                         " | 自动换行=" + (st->word_wrap ? "开" : "关") +
                         " | 缩放=" + kZooms[st->zoom_idx] +
                         " | 密度=" + kDens[st->density_idx] +
                         " | 排序=" + kSorts[st->sort_idx] +
                         " | 字号=" + std::to_string(static_cast<int>(std::round(st->font_pt))) + "pt" +
                         " | 不透明度=" + std::to_string(static_cast<int>(std::round(st->opacity))) + "%");
    };

    auto make_cascading_menu = [&app, st, refresh_st]() -> std::vector<MenuFlyoutItem> {
        return {
            MenuFlyoutItem("新建文档").shortcut("Ctrl+N").on_click([&app]() {
                app.menu_status.set("输出：已触发「新建文档」");
            }),
            MenuFlyoutItem("导出为").sub_items({
                MenuFlyoutItem("位图与矢量图像").sub_items({
                    MenuFlyoutItem("PNG 无损图像").shortcut("32-bit").on_click([&app]() {
                        app.menu_status.set("输出：已导出「PNG 无损图像」");
                    }),
                    MenuFlyoutItem("WebP 压缩图像").shortcut("Lossy").on_click([&app]() {
                        app.menu_status.set("输出：已导出「WebP 压缩图像」");
                    }),
                    MenuFlyoutItem("SVG 矢量路径").shortcut("Vector").on_click([&app]() {
                        app.menu_status.set("输出：已导出「SVG 矢量路径」");
                    })
                }),
                MenuFlyoutItem("PDF 排版文档").on_click([&app]() {
                    app.menu_status.set("输出：已导出「PDF 排版文档」");
                }),
                MenuFlyoutItem("JSON 布局树").on_click([&app]() {
                    app.menu_status.set("输出：已导出「JSON 布局树」");
                })
            }),
            MenuFlyoutItem::separator(),
            MenuFlyoutItem("排序方式 (单选分组)").sub_items({
                MenuFlyoutItem("按名称排序").checked(st->sort_idx == 0).is_radio(true).on_click([&app, st, refresh_st]() {
                    st->sort_idx = 0; refresh_st(); app.menu_status.set("输出：排序方式切换为「按名称」");
                }),
                MenuFlyoutItem("按修改日期排序").checked(st->sort_idx == 1).is_radio(true).on_click([&app, st, refresh_st]() {
                    st->sort_idx = 1; refresh_st(); app.menu_status.set("输出：排序方式切换为「按修改日期」");
                }),
                MenuFlyoutItem("按文件体积排序").checked(st->sort_idx == 2).is_radio(true).on_click([&app, st, refresh_st]() {
                    st->sort_idx = 2; refresh_st(); app.menu_status.set("输出：排序方式切换为「按体积」");
                })
            }),
            MenuFlyoutItem::separator(),
            MenuFlyoutItem("显示代码小地图")
                .keep_open_on_click(true)
                .trailing_widget(ToggleSwitch()
                    .checked(st->show_minimap)
                    .on_change([&app, st, refresh_st](bool on) {
                        st->show_minimap = on;
                        refresh_st();
                        app.menu_status.set(on ? "输出：ToggleSwitch 开启代码小地图" : "输出：ToggleSwitch 关闭代码小地图");
                    })),
            MenuFlyoutItem("自动换行 (Word Wrap)")
                .keep_open_on_click(true)
                .trailing_widget(ToggleSwitch()
                    .checked(st->word_wrap)
                    .on_change([&app, st, refresh_st](bool on) {
                        st->word_wrap = on;
                        refresh_st();
                        app.menu_status.set(on ? "输出：ToggleSwitch 开启自动换行" : "输出：ToggleSwitch 关闭自动换行");
                    })),
            MenuFlyoutItem("字号大小 (pt)")
                .keep_open_on_click(true)
                .trailing_widget(NumberBox(st->font_pt)
                    .range(10.0, 24.0)
                    .small_change(1.0)
                    .width(92.0f)
                    .on_change([st, refresh_st](double v) {
                        st->font_pt = v;
                        refresh_st();
                    }))
        };
    };

    auto make_widget_embedded_menu = [&app, st, refresh_st]() -> std::vector<MenuFlyoutItem> {
        auto op_label = std::make_shared<Property<std::string>>(
            "图层不透明度: " + std::to_string(static_cast<int>(std::round(st->opacity))) + "%");
        return {
            MenuFlyoutItem::widget(HStack {
                Button("剪切").height(26.0f).on_click([&app]() { app.menu_status.set("输出：快捷工具栏「剪切」"); }),
                Button("复制").height(26.0f).on_click([&app]() { app.menu_status.set("输出：快捷工具栏「复制」"); }),
                Button("粘贴").height(26.0f).on_click([&app]() { app.menu_status.set("输出：快捷工具栏「粘贴」"); })
            }
            .align_items(AlignItems::Center)
            .spacing(6.0f)),
            MenuFlyoutItem::separator(),
            MenuFlyoutItem::widget(SegmentedControl {
                SegmentedItem("紧凑"),
                SegmentedItem("标准"),
                SegmentedItem("宽松")
            }
            .selected_index(st->density_idx)
            .width(228.0f)
            .on_change([st, refresh_st](int idx) {
                st->density_idx = idx;
                refresh_st();
            })),
            MenuFlyoutItem::widget(VStack {
                TextBlock().font_size(11.5f).bind(&RenderTextBlock::set_text, op_label).bind(&RenderTextBlock::set_color, app.muted_text),
                Slider(st->opacity)
                    .range(0.0f, 100.0f)
                    .step(1.0f)
                    .width(228.0f)
                    .on_change([st, op_label, refresh_st](float v) {
                        st->opacity = v;
                        op_label->set("图层不透明度: " + std::to_string(static_cast<int>(std::round(v))) + "%");
                        refresh_st();
                    })
            }
            .align_items(AlignItems::Stretch)
            .spacing(4.0f)),
            MenuFlyoutItem::separator(),
            MenuFlyoutItem("为图层打分").sub_items({
                MenuFlyoutItem::widget(Slider(static_cast<float>(st->rating))
                    .range(1.0f, 5.0f)
                    .step(1.0f)
                    .width(140.0f)
                    .on_change([&app, st](float r) {
                        st->rating = static_cast<double>(r);
                        app.menu_status.set("输出：子菜单内嵌 Slider 评分 " + std::to_string(static_cast<int>(r)) + " 星");
                    }))
            }),
            MenuFlyoutItem("硬件加速合成")
                .keep_open_on_click(true)
                .trailing_widget(ToggleSwitch()
                    .checked(st->gpu_overlay)
                    .on_change([st, refresh_st](bool on) { st->gpu_overlay = on; refresh_st(); })),
            MenuFlyoutItem::separator(),
            MenuFlyoutItem("重置图层参数").shortcut("Ctrl+0").on_click([&app, st, refresh_st]() {
                st->opacity = 100.0f; st->zoom_idx = 1; st->density_idx = 1; st->font_pt = 14.0; refresh_st();
                app.menu_status.set("输出：已重置图层参数为默认值");
            })
        };
    };

    return app.make_scroll_page(VStack {
        page_header(app, "菜单与上下文浮层 (MenuBar / MenuFlyout / ContextMenuArea)",
                    "WinUI 3 顶部菜单栏、多级级联子菜单、原位切换 ToggleSwitch / NumberBox 尾随控件、自定义内嵌控件菜单及 InWindow / OsWindow 弹出模式。"),

        ControlExample {
            .title = "顶部菜单栏 (MenuBar：展开后滑动即可 Hot-Track 无缝切换)",
            .content = MenuBar {
                MenuBarItem("文件").items_builder(make_cascading_menu),
                MenuBarItem("编辑", {
                    MenuFlyoutItem("撤销").shortcut("Ctrl+Z").on_click([&app]() { app.menu_status.set("输出：顶部菜单「撤销」"); }),
                    MenuFlyoutItem("重做").shortcut("Ctrl+Y").on_click([&app]() { app.menu_status.set("输出：顶部菜单「重做」"); }),
                    MenuFlyoutItem::separator(),
                    MenuFlyoutItem("查找与替换").shortcut("Ctrl+H").on_click([&app]() { app.menu_status.set("输出：顶部菜单「查找与替换」"); })
                }),
                MenuBarItem("视图").items_builder(make_widget_embedded_menu),
                MenuBarItem("帮助", {
                    MenuFlyoutItem("快捷键速查").shortcut("F1").on_click([&app]() { app.menu_status.set("输出：顶部菜单「快捷键速查」"); }),
                    MenuFlyoutItem("关于 KerneTile").on_click([&app]() { app.menu_status.set("输出：KerneTile 2D GPU Compute Engine"); })
                })
            },
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.menu_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(MenuBar {
    MenuBarItem("文件").items_builder(make_cascading_menu),
    MenuBarItem("编辑", {
        MenuFlyoutItem("撤销").shortcut("Ctrl+Z").on_click([&app]() { app.menu_status.set("输出：顶部菜单「撤销」"); }),
        MenuFlyoutItem("重做").shortcut("Ctrl+Y").on_click([&app]() { app.menu_status.set("输出：顶部菜单「重做」"); }),
        MenuFlyoutItem::separator(),
        MenuFlyoutItem("查找与替换").shortcut("Ctrl+H").on_click([&app]() { app.menu_status.set("输出：顶部菜单「查找与替换」"); })
    }),
    MenuBarItem("视图").items_builder(make_widget_embedded_menu),
    MenuBarItem("帮助", {
        MenuFlyoutItem("快捷键速查").shortcut("F1").on_click([&app]() { app.menu_status.set("输出：顶部菜单「快捷键速查」"); }),
        MenuFlyoutItem("关于 KerneTile").on_click([&app]() { app.menu_status.set("输出：KerneTile 2D GPU Compute Engine"); })
    })
})ktui"
        },

        ControlExample {
            .title = "多级级联、Radio 单选分组与原位切换尾随控件 (ContextMenuArea)",
            .content = ContextMenuArea {
                Box {
                    TextBlock("右键点击此处：体验 3 级嵌套子菜单（导出为 -> 位图与矢量图像 -> PNG/WebP/SVG）、Radio 单选分组以及点击不关闭的 ToggleSwitch / NumberBox 尾随控件")
                        .font_size(13.0f)
                        .overflow(TextOverflow::Wrap)
                        .is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }
                .border_width(1.0f)
                .corner_radius(6.0f)
                .padding(20.0f, 16.0f)
                .theme_card(true)
            }
            .items_builder(make_cascading_menu),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.menu_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(ContextMenuArea {
    Box {
        TextBlock("右键点击此处：体验 3 级嵌套子菜单（导出为 -> 位图与矢量图像 -> PNG/WebP/SVG）、Radio 单选分组以及点击不关闭的 ToggleSwitch / NumberBox 尾随控件")
            .font_size(13.0f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .border_width(1.0f)
    .corner_radius(6.0f)
    .padding(20.0f, 16.0f)
    .theme_card(true)
}
.items_builder([&app, st, refresh_st]() -> std::vector<MenuFlyoutItem> {
    return {
        MenuFlyoutItem("新建文档").shortcut("Ctrl+N").on_click([&app]() { app.menu_status.set("输出：已触发「新建文档」"); }),
        MenuFlyoutItem("导出为").sub_items({
            MenuFlyoutItem("位图与矢量图像").sub_items({
                MenuFlyoutItem("PNG 无损图像").shortcut("32-bit").on_click([&app]() { app.menu_status.set("输出：已导出「PNG 无损图像」"); }),
                MenuFlyoutItem("WebP 压缩图像").shortcut("Lossy").on_click([&app]() { app.menu_status.set("输出：已导出「WebP 压缩图像」"); }),
                MenuFlyoutItem("SVG 矢量路径").shortcut("Vector").on_click([&app]() { app.menu_status.set("输出：已导出「SVG 矢量路径」"); })
            }),
            MenuFlyoutItem("PDF 排版文档").on_click([&app]() { app.menu_status.set("输出：已导出「PDF 排版文档」"); }),
            MenuFlyoutItem("JSON 布局树").on_click([&app]() { app.menu_status.set("输出：已导出「JSON 布局树」"); })
        }),
        MenuFlyoutItem::separator(),
        MenuFlyoutItem("排序方式 (单选分组)").sub_items({
            MenuFlyoutItem("按名称排序").checked(st->sort_idx == 0).is_radio(true).on_click([&app, st, refresh_st]() {
                st->sort_idx = 0; refresh_st(); app.menu_status.set("输出：排序方式切换为「按名称」");
            }),
            MenuFlyoutItem("按修改日期排序").checked(st->sort_idx == 1).is_radio(true).on_click([&app, st, refresh_st]() {
                st->sort_idx = 1; refresh_st(); app.menu_status.set("输出：排序方式切换为「按修改日期」");
            }),
            MenuFlyoutItem("按文件体积排序").checked(st->sort_idx == 2).is_radio(true).on_click([&app, st, refresh_st]() {
                st->sort_idx = 2; refresh_st(); app.menu_status.set("输出：排序方式切换为「按体积」");
            })
        }),
        MenuFlyoutItem::separator(),
        MenuFlyoutItem("显示代码小地图")
            .keep_open_on_click(true)
            .trailing_widget(ToggleSwitch().checked(st->show_minimap).on_change([&app, st, refresh_st](bool on) {
                st->show_minimap = on; refresh_st();
                app.menu_status.set(on ? "输出：ToggleSwitch 开启代码小地图" : "输出：ToggleSwitch 关闭代码小地图");
            })),
        MenuFlyoutItem("自动换行 (Word Wrap)")
            .keep_open_on_click(true)
            .trailing_widget(ToggleSwitch().checked(st->word_wrap).on_change([&app, st, refresh_st](bool on) {
                st->word_wrap = on; refresh_st();
                app.menu_status.set(on ? "输出：ToggleSwitch 开启自动换行" : "输出：ToggleSwitch 关闭自动换行");
            })),
        MenuFlyoutItem("字号大小 (pt)")
            .keep_open_on_click(true)
            .trailing_widget(NumberBox(st->font_pt).range(10.0, 24.0).small_change(1.0).width(92.0f)
                .on_change([st, refresh_st](double v) { st->font_pt = v; refresh_st(); }))
    };
}))ktui"
        },

        ControlExample {
            .title = "内嵌自定义控件菜单 (Button 栏 + SegmentedControl + Slider)",
            .content = ContextMenuArea {
                Box {
                    TextBlock("右键点击此处：直接在菜单内拖拽 Slider 调节不透明度、点击快捷按钮栏，以及在二级子菜单内继续嵌入 Slider")
                        .font_size(13.0f)
                        .overflow(TextOverflow::Wrap)
                        .is_text_selection_enabled(true)
                        .bind(&RenderTextBlock::set_color, app.muted_text)
                }
                .border_width(1.0f)
                .corner_radius(6.0f)
                .padding(20.0f, 16.0f)
                .theme_card(true)
            }
            .items_builder(make_widget_embedded_menu),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, rich_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(ContextMenuArea {
    Box {
        TextBlock("右键点击此处：直接在菜单内拖拽 Slider 调节不透明度、点击快捷按钮栏，以及在二级子菜单内继续嵌入 Slider")
            .font_size(13.0f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .border_width(1.0f)
    .corner_radius(6.0f)
    .padding(20.0f, 16.0f)
    .theme_card(true)
}
.items_builder([&app, st, refresh_st]() -> std::vector<MenuFlyoutItem> {
    auto op_label = std::make_shared<Property<std::string>>(
        "图层不透明度: " + std::to_string(static_cast<int>(std::round(st->opacity))) + "%");
    return {
        MenuFlyoutItem::widget(HStack {
            Button("剪切").height(26.0f).on_click([&app]() { app.menu_status.set("输出：快捷工具栏「剪切」"); }),
            Button("复制").height(26.0f).on_click([&app]() { app.menu_status.set("输出：快捷工具栏「复制」"); }),
            Button("粘贴").height(26.0f).on_click([&app]() { app.menu_status.set("输出：快捷工具栏「粘贴」"); })
        }.align_items(AlignItems::Center).spacing(6.0f)),
        MenuFlyoutItem::separator(),
        MenuFlyoutItem::widget(SegmentedControl {
            SegmentedItem("紧凑"), SegmentedItem("标准"), SegmentedItem("宽松")
        }.selected_index(st->density_idx).width(228.0f).on_change([st, refresh_st](int idx) {
            st->density_idx = idx; refresh_st();
        })),
        MenuFlyoutItem::widget(VStack {
            TextBlock().font_size(11.5f).bind(&RenderTextBlock::set_text, op_label).bind(&RenderTextBlock::set_color, app.muted_text),
            Slider(st->opacity).range(0.0f, 100.0f).step(1.0f).width(228.0f)
                .on_change([st, op_label, refresh_st](float v) {
                    st->opacity = v;
                    op_label->set("图层不透明度: " + std::to_string(static_cast<int>(std::round(v))) + "%");
                    refresh_st();
                })
        }.align_items(AlignItems::Stretch).spacing(4.0f)),
        MenuFlyoutItem::separator(),
        MenuFlyoutItem("为图层打分").sub_items({
            MenuFlyoutItem::widget(Slider(static_cast<float>(st->rating)).range(1.0f, 5.0f).step(1.0f).width(140.0f)
                .on_change([&app, st](float r) {
                    st->rating = static_cast<double>(r);
                    app.menu_status.set("输出：子菜单内嵌 Slider 评分 " + std::to_string(static_cast<int>(r)) + " 星");
                }))
        }),
        MenuFlyoutItem("硬件加速合成").keep_open_on_click(true)
            .trailing_widget(ToggleSwitch().checked(st->gpu_overlay).on_change([st, refresh_st](bool on) {
                st->gpu_overlay = on; refresh_st();
            })),
        MenuFlyoutItem::separator(),
        MenuFlyoutItem("重置图层参数").shortcut("Ctrl+0").on_click([&app, st, refresh_st]() {
            st->opacity = 100.0f; st->zoom_idx = 1; st->density_idx = 1; st->font_pt = 14.0; refresh_st();
            app.menu_status.set("输出：已重置图层参数为默认值");
        })
    };
}))ktui"
        },

        ControlExample {
            .title = "弹出层呈现模式对比 (InWindow 窗口内绘制 vs OsWindow 系统级独立浮窗)",
            .content = HStack {
                Expanded {
                    ContextMenuArea {
                        Box {
                            TextBlock("右键点击此处：窗口内部绘制 (InWindow)\n始终在宿主窗口画布内部合成渲染")
                                .font_size(12.5f)
                                .overflow(TextOverflow::Wrap)
                                .is_text_selection_enabled(true)
                                .bind(&RenderTextBlock::set_color, app.muted_text)
                        }
                        .border_width(1.0f)
                        .corner_radius(6.0f)
                        .padding(18.0f, 14.0f)
                        .theme_card(true)
                    }
                    .items_builder(make_cascading_menu)
                    .popup_mode(PopupPresentationMode::InWindow)
                },
                Expanded {
                    ContextMenuArea {
                        Box {
                            TextBlock("右键点击此处：系统级独立浮窗 (OsWindow)\n可自由突破宿主窗口边界并在显示器工作区边缘自动翻转")
                                .font_size(12.5f)
                                .overflow(TextOverflow::Wrap)
                                .is_text_selection_enabled(true)
                                .bind(&RenderTextBlock::set_color, app.muted_text)
                        }
                        .border_width(1.0f)
                        .corner_radius(6.0f)
                        .padding(18.0f, 14.0f)
                        .theme_card(true)
                    }
                    .items_builder(make_cascading_menu)
                    .popup_mode(PopupPresentationMode::OsWindow)
                }
            }
            .align_items(AlignItems::Stretch)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"ktui(HStack {
    Expanded {
        ContextMenuArea {
            Box {
                TextBlock("右键点击此处：窗口内部绘制 (InWindow)\n始终在宿主窗口画布内部合成渲染")
                    .font_size(12.5f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_color, app.muted_text)
            }
            .border_width(1.0f)
            .corner_radius(6.0f)
            .padding(18.0f, 14.0f)
            .theme_card(true)
        }
        .items_builder(make_cascading_menu)
        .popup_mode(PopupPresentationMode::InWindow)
    },
    Expanded {
        ContextMenuArea {
            Box {
                TextBlock("右键点击此处：系统级独立浮窗 (OsWindow)\n可自由突破宿主窗口边界并在显示器工作区边缘自动翻转")
                    .font_size(12.5f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_color, app.muted_text)
            }
            .border_width(1.0f)
            .corner_radius(6.0f)
            .padding(18.0f, 14.0f)
            .theme_card(true)
        }
        .items_builder(make_cascading_menu)
        .popup_mode(PopupPresentationMode::OsWindow)
    }
}
.align_items(AlignItems::Stretch)
.spacing(12.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
