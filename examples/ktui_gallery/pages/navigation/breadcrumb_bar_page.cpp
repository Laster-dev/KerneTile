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

// ==================== BreadcrumbBar ====================
WidgetPtr build_breadcrumb_bar_page(GalleryApp& app) {
    auto bar_width = std::make_shared<Property<float>>(520.0f);
    app.breadcrumb_status.set("输出：点击任意前置路径节点即可回溯，或拉窄宽度触发「...」自动折叠");

    auto sibling_path = std::make_shared<Property<std::string>>(
        "输出：当前路径 root / var / log / app（点击节点右侧下拉箭头可横跳同级目录）");
    auto sibling_items = std::make_shared<Property<std::vector<BreadcrumbItem>>>(std::vector<BreadcrumbItem>{
        BreadcrumbItem("root").id("root").siblings({"root", "mnt", "proc"}),
        BreadcrumbItem("var").id("var").siblings({"var", "etc", "usr", "opt"}),
        BreadcrumbItem("log").id("log").siblings({"log", "cache", "lib", "run"}),
        BreadcrumbItem("app").id("app").siblings({"app", "nginx", "systemd", "kernel"})
    });
    auto sibling_font_idx  = std::make_shared<Property<int>>(0);
    auto sibling_font_size = std::make_shared<Property<float>>(13.5f);

    auto format_path = [](const std::vector<BreadcrumbItem>& v) {
        std::string out;
        for (size_t i = 0; i < v.size(); ++i) {
            if (i > 0) out += " / ";
            out += v[i].label();
        }
        return out;
    };

    return app.make_scroll_page(VStack {
        page_header(app, "面包屑路径导航 (BreadcrumbBar)",
                    "WinUI 3 面包屑导航条：支持点击前置路径回溯、窄容器宽度自动将前置路径折叠至「...」浮层菜单，以及路径段同级兄弟节点下拉横跳。"),

        ControlExample {
            .title = "交互式文件系统路径回溯与窄宽度自动折叠 (...)",
            .content = Box(
                BreadcrumbBar(app.breadcrumb_items.get())
                    .font_size(14.5f)
                    .on_item_clicked([&app](size_t idx, const BreadcrumbItem& item) {
                        auto list = app.breadcrumb_items.get();
                        if (idx + 1 < list.size()) {
                            list.resize(idx + 1);
                            app.breadcrumb_items.set(std::move(list));
                        }
                        app.breadcrumb_status.set("输出：已跳转至目录 " + item.label());
                    })
                    .bind(&RenderBreadcrumbBar::set_items_value, app.breadcrumb_items)
            )
            .width(520.0f)
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
            .corner_radius(6.0f)
            .padding(6.0f, 10.0f)
            .bind(&RenderDecoratedBox::set_width, bar_width),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.breadcrumb_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Wrap {
                Button("进入子目录 (+)")
                    .variant(ButtonVariant::Accent)
                    .on_click([&app]() {
                        auto list = app.breadcrumb_items.get();
                        std::string name = "folder_" + std::to_string(list.size());
                        list.push_back(BreadcrumbItem(name).id(name));
                        app.breadcrumb_items.set(std::move(list));
                        app.breadcrumb_status.set("输出：已进入子目录 " + name);
                    }),
                Button("重置完整路径")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app]() {
                        app.breadcrumb_items.set({
                            BreadcrumbItem("此电脑").id("root"),
                            BreadcrumbItem("D:\\").id("d"),
                            BreadcrumbItem("KerneTile").id("kt"),
                            BreadcrumbItem("KTUI").id("ktui"),
                            BreadcrumbItem("widgets").id("widgets")
                        });
                        app.breadcrumb_status.set("输出：已恢复默认 5 级路径");
                    }),
                HStack {
                    TextBlock("容器宽度").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider(520.0f)
                        .range(160.0f, 560.0f)
                        .step(20.0f)
                        .width(150.0f)
                        .on_change([&app, bar_width](float w) {
                            bar_width->set(w);
                            app.breadcrumb_status.set("输出：容器宽度调整为 " +
                                                      std::to_string(static_cast<int>(std::lround(w))) +
                                                      " px（窄于总路径宽时自动折叠前置节点为 ...）");
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }
            .spacing(10.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Box(
    BreadcrumbBar(app.breadcrumb_items.get())
        .font_size(14.5f)
        .on_item_clicked([&app](size_t idx, const BreadcrumbItem& item) {
            auto list = app.breadcrumb_items.get();
            if (idx + 1 < list.size()) {
                list.resize(idx + 1);
                app.breadcrumb_items.set(std::move(list));
            }
            app.breadcrumb_status.set("输出：已跳转至目录 " + item.label());
        })
        .bind(&RenderBreadcrumbBar::set_items_value, app.breadcrumb_items)
)
.width(520.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
.corner_radius(6.0f)
.padding(6.0f, 10.0f)
.bind(&RenderDecoratedBox::set_width, bar_width))ktui"
        },

        ControlExample {
            .title = "路径段同级兄弟节点下拉横跳 (Segment Sibling Jump)",
            .content = BreadcrumbBar(sibling_items->get())
                .font_size(13.5f)
                .on_item_clicked([sibling_items, sibling_path, format_path](size_t idx, const BreadcrumbItem&) {
                    auto list = sibling_items->get();
                    if (idx + 1 < list.size()) {
                        list.resize(idx + 1);
                        sibling_items->set(list);
                    }
                    sibling_path->set("输出：已回退至路径 " + format_path(list));
                })
                .on_sibling_selected([sibling_items, sibling_path, format_path](size_t idx, const std::string& chosen) {
                    auto list = sibling_items->get();
                    if (idx < list.size()) {
                        list[idx].id(chosen).label(chosen);
                        list.resize(idx + 1);
                        sibling_items->set(list);
                    }
                    sibling_path->set("输出：已横跳至兄弟路径 " + format_path(list));
                })
                .bind(&RenderBreadcrumbBar::set_font_size, sibling_font_size)
                .bind(&RenderBreadcrumbBar::set_items_value, sibling_items),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, sibling_path)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                SegmentedControl {
                    SegmentedItem("标准字号 (13.5px)"),
                    SegmentedItem("大字号 (16.5px)")
                }
                .on_change([sibling_font_size](int idx) {
                    sibling_font_size->set(idx == 0 ? 13.5f : 16.5f);
                })
                .bind_two_way(sibling_font_idx),
                Button("重置兄弟路径")
                    .on_click([sibling_items, sibling_path]() {
                        sibling_items->set({
                            BreadcrumbItem("root").id("root").siblings({"root", "mnt", "proc"}),
                            BreadcrumbItem("var").id("var").siblings({"var", "etc", "usr", "opt"}),
                            BreadcrumbItem("log").id("log").siblings({"log", "cache", "lib", "run"}),
                            BreadcrumbItem("app").id("app").siblings({"app", "nginx", "systemd", "kernel"})
                        });
                        sibling_path->set("输出：已重置路径 root / var / log / app");
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(10.0f),
            .stacked_layout = true,
            .source_code = R"ktui(BreadcrumbBar(sibling_items->get())
    .font_size(13.5f)
    .on_item_clicked([sibling_items, sibling_path, format_path](size_t idx, const BreadcrumbItem&) {
        auto list = sibling_items->get();
        if (idx + 1 < list.size()) {
            list.resize(idx + 1);
            sibling_items->set(list);
        }
        sibling_path->set("输出：已回退至路径 " + format_path(list));
    })
    .on_sibling_selected([sibling_items, sibling_path, format_path](size_t idx, const std::string& chosen) {
        auto list = sibling_items->get();
        if (idx < list.size()) {
            list[idx].id(chosen).label(chosen);
            list.resize(idx + 1);
            sibling_items->set(list);
        }
        sibling_path->set("输出：已横跳至兄弟路径 " + format_path(list));
    })
    .bind(&RenderBreadcrumbBar::set_font_size, sibling_font_size)
    .bind(&RenderBreadcrumbBar::set_items_value, sibling_items))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
