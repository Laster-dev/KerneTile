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

// ==================== VirtualList ====================
WidgetPtr build_virtual_list_page(GalleryApp& app) {
    auto vl_feather  = std::make_shared<Property<bool>>(true);
    auto vl_rubber   = std::make_shared<Property<bool>>(true);
    auto vl_hairline = std::make_shared<Property<bool>>(false);
    auto vl_status   = std::make_shared<Property<std::string>>("输出：100,000 条记录（O(1) 视口裁剪，点击任意条目查看索引）");

    auto log_status  = std::make_shared<Property<std::string>>("输出：20,000 条紧凑日志条目（item_height = 30px）");

    return app.make_scroll_page(VStack {
        page_header(app, "虚拟化列表 (VirtualList)",
                    "高性能视口虚拟化滚动列表：仅实例化可见视口与少量 overscan 节点，100,000+ 条记录仍保持 O(1) 内存占用，支持边缘羽化、越界回弹与滚动细线。"),

        ControlExample {
            .title = "100,000 条记录视口虚拟化滚动列表",
            .content = VirtualList(100000)
                .item_height(38.0f)
                .height(300.0f)
                .overscan(3)
                .item_builder([&app, vl_status](size_t idx) -> WidgetPtr {
                    const bool even = (idx % 2 == 0);
                    return Box(HStack {
                        Label("#" + std::to_string(idx + 1))
                            .variant((idx % 5 == 0) ? LabelVariant::Accent : LabelVariant::Caption)
                            .pill(true),
                        Expanded {
                            Text("KerneTile 虚拟化数据条目 #" + std::to_string(idx + 1) + " - Tile Binning 16x16")
                                .font_size(13.0f)
                                .overflow(TextOverflow::Ellipsis)
                        }.flex(1.0f),
                        Text((idx % 3 == 0) ? "GPU Ready" : "Active")
                            .font_size(11.5f)
                            .bind(&RenderText::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(12.0f))
                    .background_color(even ? Color::transparent() : Color{1.0f, 1.0f, 1.0f, 0.02f})
                    .corner_radius(4.0f)
                    .padding(0.0f, 12.0f)
                    .pointer_reveal(true)
                    .on_click([vl_status, idx]() {
                        vl_status->set("输出：已点击条目 #" + std::to_string(idx + 1));
                    });
                })
                .bind(&RenderVirtualList::set_edge_feather_enabled, vl_feather)
                .bind(&RenderVirtualList::set_rubber_band_enabled, vl_rubber)
                .bind(&RenderVirtualList::set_scroll_hairline_enabled, vl_hairline),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, vl_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Checkbox("边缘羽化").bind_two_way(vl_feather),
                Checkbox("越界回弹").bind_two_way(vl_rubber),
                Checkbox("滚动细线").bind_two_way(vl_hairline)
            }
            .align_items(AlignItems::Center)
            .spacing(14.0f),
            .stacked_layout = true,
            .source_code = R"(VirtualList(100000)
    .item_height(38.0f)
    .height(300.0f)
    .overscan(3)
    .item_builder([&app, vl_status](size_t idx) -> WidgetPtr {
        const bool even = (idx % 2 == 0);
        return Box(HStack {
            Label("#" + std::to_string(idx + 1))
                .variant((idx % 5 == 0) ? LabelVariant::Accent : LabelVariant::Caption)
                .pill(true),
            Expanded {
                Text("KerneTile 虚拟化数据条目 #" + std::to_string(idx + 1) + " - Tile Binning 16x16")
                    .font_size(13.0f)
                    .overflow(TextOverflow::Ellipsis)
            }.flex(1.0f),
            Text((idx % 3 == 0) ? "GPU Ready" : "Active")
                .font_size(11.5f)
                .bind(&RenderText::set_color, app.muted_text)
        }
        .align_items(AlignItems::Center)
        .spacing(12.0f))
        .background_color(even ? Color::transparent() : Color{1.0f, 1.0f, 1.0f, 0.02f})
        .corner_radius(4.0f)
        .padding(0.0f, 12.0f)
        .pointer_reveal(true)
        .on_click([vl_status, idx]() {
            vl_status->set("输出：已点击条目 #" + std::to_string(idx + 1));
        });
    })
    .bind(&RenderVirtualList::set_edge_feather_enabled, vl_feather)
    .bind(&RenderVirtualList::set_rubber_band_enabled, vl_rubber)
    .bind(&RenderVirtualList::set_scroll_hairline_enabled, vl_hairline))"
        },

        ControlExample {
            .title = "紧凑日志流列表（自定义行高与顶部滚动分隔线）",
            .content = VirtualList(20000)
                .item_height(30.0f)
                .height(210.0f)
                .overscan(4)
                .scroll_hairline(true)
                .item_builder([&app, log_status](size_t idx) -> WidgetPtr {
                    static constexpr const char* kLevels[] = {"INFO", "TRACE", "PERF", "WARN"};
                    const int lv = static_cast<int>(idx % 4);
                    const LabelVariant variant =
                        (lv == 3) ? LabelVariant::Warning :
                        (lv == 2) ? LabelVariant::Success : LabelVariant::Caption;
                    return Box(HStack {
                        Label(kLevels[lv]).variant(variant).pill(true),
                        Expanded {
                            Text("Frame #" + std::to_string(1000 + idx) + " | Tile rasterize completed in 0.12 ms")
                                .font_size(12.0f)
                                .overflow(TextOverflow::Ellipsis)
                        }.flex(1.0f),
                        Text("0.12 ms")
                            .font_size(11.5f)
                            .tabular_nums(true)
                            .bind(&RenderText::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Center)
                    .spacing(10.0f))
                    .padding(0.0f, 10.0f)
                    .on_click([log_status, idx]() {
                        log_status->set("输出：已选中日志帧 #" + std::to_string(1000 + idx));
                    });
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, log_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"(VirtualList(20000)
    .item_height(30.0f)
    .height(210.0f)
    .overscan(4)
    .scroll_hairline(true)
    .item_builder([&app, log_status](size_t idx) -> WidgetPtr {
        static constexpr const char* kLevels[] = {"INFO", "TRACE", "PERF", "WARN"};
        const int lv = static_cast<int>(idx % 4);
        const LabelVariant variant =
            (lv == 3) ? LabelVariant::Warning :
            (lv == 2) ? LabelVariant::Success : LabelVariant::Caption;
        return Box(HStack {
            Label(kLevels[lv]).variant(variant).pill(true),
            Expanded {
                Text("Frame #" + std::to_string(1000 + idx) + " | Tile rasterize completed in 0.12 ms")
                    .font_size(12.0f)
                    .overflow(TextOverflow::Ellipsis)
            }.flex(1.0f),
            Text("0.12 ms")
                .font_size(11.5f)
                .tabular_nums(true)
                .bind(&RenderText::set_color, app.muted_text)
        }
        .align_items(AlignItems::Center)
        .spacing(10.0f))
        .padding(0.0f, 10.0f)
        .on_click([log_status, idx]() {
            log_status->set("输出：已选中日志帧 #" + std::to_string(1000 + idx));
        });
    }))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
