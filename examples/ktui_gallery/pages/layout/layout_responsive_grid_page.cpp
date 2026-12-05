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
        Text(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

WidgetPtr make_resp_demo_card(const char* title, const char* subtitle, Color accent) {
    return Box(HStack {
        Box()
            .size(10.0f, 38.0f)
            .background_color(accent)
            .corner_radius(5.0f),
        Expanded(VStack {
            Text(title)
                .font_size(13.5f)
                .font_weight(FontWeight::SemiBold)
                .overflow(TextOverflow::Ellipsis),
            Text(subtitle)
                .font_size(11.5f)
                .overflow(TextOverflow::Wrap)
                .role(TextRole::Secondary)
                .max_lines(3)
        }
        .align_items(AlignItems::Stretch)
        .spacing(4.0f))
    }
    .align_items(AlignItems::Center)
    .spacing(12.0f))
    .border_width(1.0f)
    .corner_radius(8.0f)
    .padding(14.0f, 16.0f)
    .theme_card(true)
    .pointer_reveal(true);
}

} // namespace

// ==================== ResponsiveGrid 响应式自适应网格 ====================
WidgetPtr build_layout_responsive_grid_page(GalleryApp& app) {
    struct PageState {
        Property<float> max_item_w{280.0f};
        Property<int> min_cols_idx{1};
        Property<uint32_t> min_cols{2};
        Property<float> spacing{12.0f};
        Property<std::string> output{"输出：min_columns = 2 | max_item_width = 280 px | spacing = 12 px"};
    };
    auto st = std::make_shared<PageState>();
    auto refresh_output = [st]() {
        st->output.set(
            "输出：min_columns = " + std::to_string(st->min_cols.get()) +
            " | max_item_width = " + std::to_string(static_cast<int>(std::lround(st->max_item_w.get()))) + " px" +
            " | spacing = " + std::to_string(static_cast<int>(std::lround(st->spacing.get()))) + " px");
    };

    std::vector<WidgetPtr> demo_cards;
    const struct { const char* t; const char* d; Color c; } specs[] = {
        {"卡片 01 | 自动等宽", "始终 100% 铺满可用行宽，不留右侧空白",   Color{0.16f, 0.60f, 0.98f, 1.0f}},
        {"卡片 02 | 超宽增列", "当列宽超过 max_item_width 自动加一列",   Color{0.10f, 0.72f, 0.64f, 1.0f}},
        {"卡片 03 | 比例收缩", "增列后所有卡片按新列数平滑等比收窄",     Color{0.44f, 0.52f, 0.96f, 1.0f}},
        {"卡片 04 | 最小列数", "窄屏下仍至少保留 min_columns 列显示",    Color{0.92f, 0.62f, 0.18f, 1.0f}},
        {"卡片 05 | 同行等高", "cell_height <= 0 时自动对齐同行最高项",  Color{0.92f, 0.36f, 0.54f, 1.0f}},
        {"卡片 06 | 零自绘",   "框架默认内置布局，直接声明即可使用",     Color{0.20f, 0.74f, 0.40f, 1.0f}}
    };
    for (const auto& s : specs) {
        demo_cards.push_back(make_resp_demo_card(s.t, s.d, s.c));
    }

    return app.make_scroll_page(VStack {
        page_header(app, "无留白响应式网格 (ResponsiveGrid)",
                    "根据容器宽度动态增减列数：每行至少保留 min_columns 列；当单列宽度超过 max_item_width 时自动增加一列并等比收窄，始终 100% 铺满行宽、无右侧留白。"),

        ControlExample {
            .title = "max_item_width + min_columns 交互调节",
            .content = VStack {
                HStack {
                    Expanded(VStack {
                        Text("单卡最大宽度 (max_item_width)").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                        Slider()
                            .range(160.0f, 420.0f)
                            .step(10.0f)
                            .on_change([refresh_output](float) { refresh_output(); })
                            .bind_two_way(st->max_item_w)
                    }
                    .align_items(AlignItems::Stretch)
                    .spacing(4.0f)),
                    Expanded(VStack {
                        Text("行列间距 (spacing)").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                        Slider()
                            .range(4.0f, 24.0f)
                            .step(2.0f)
                            .on_change([refresh_output](float) { refresh_output(); })
                            .bind_two_way(st->spacing)
                    }
                    .align_items(AlignItems::Stretch)
                    .spacing(4.0f))
                }
                .align_items(AlignItems::Center)
                .spacing(16.0f),
                ResponsiveGrid(std::move(demo_cards))
                    .max_item_width(st->max_item_w.get())
                    .min_columns(st->min_cols.get())
                    .spacing(st->spacing.get())
                    .cell_height(84.0f)
                    .bind(&RenderGrid::set_max_item_width, st->max_item_w)
                    .bind(&RenderGrid::set_min_columns, st->min_cols)
                    .bind(&RenderGrid::set_column_spacing, st->spacing)
                    .bind(&RenderGrid::set_row_spacing, st->spacing)
            }
            .align_items(AlignItems::Stretch)
            .spacing(14.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, st->output)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {
                SegmentedItem("至少 1 列"),
                SegmentedItem("至少 2 列"),
                SegmentedItem("至少 3 列")
            }
            .on_change([st, refresh_output](int idx) {
                st->min_cols.set(static_cast<uint32_t>(idx + 1));
                refresh_output();
            })
            .bind_two_way(st->min_cols_idx),
            .stacked_layout = true,
            .source_code = R"(auto card = [](const char* title, const char* desc, Color accent) {
    return Box(HStack {
        Box().size(10.0f, 38.0f).background_color(accent).corner_radius(5.0f),
        Expanded(VStack {
            Text(title).font_size(13.5f).font_weight(FontWeight::SemiBold),
            Text(desc).font_size(11.5f).overflow(TextOverflow::Wrap).role(TextRole::Secondary).max_lines(3)
        }.align_items(AlignItems::Stretch).spacing(4.0f))
    }.align_items(AlignItems::Center).spacing(12.0f))
    .border_width(1.0f).corner_radius(8.0f).padding(14.0f, 16.0f).theme_card(true).pointer_reveal(true);
};

ResponsiveGrid {
    card("卡片 01 | 自动等宽", "始终 100% 铺满可用行宽，不留右侧空白", Color{0.16f, 0.60f, 0.98f, 1.0f}),
    card("卡片 02 | 超宽增列", "当列宽超过 max_item_width 自动加一列", Color{0.10f, 0.72f, 0.64f, 1.0f}),
    card("卡片 03 | 比例收缩", "增列后所有卡片按新列数平滑等比收窄",   Color{0.44f, 0.52f, 0.96f, 1.0f}),
    card("卡片 04 | 最小列数", "窄屏下仍至少保留 min_columns 列显示",  Color{0.92f, 0.62f, 0.18f, 1.0f}),
    card("卡片 05 | 同行等高", "cell_height <= 0 时自动对齐同行最高项", Color{0.92f, 0.36f, 0.54f, 1.0f}),
    card("卡片 06 | 零自绘",   "框架默认内置布局，直接声明即可使用",   Color{0.20f, 0.74f, 0.40f, 1.0f})
}
.max_item_width(st->max_item_w.get())
.min_columns(st->min_cols.get())
.spacing(st->spacing.get())
.cell_height(84.0f)
.bind(&RenderGrid::set_max_item_width, st->max_item_w)
.bind(&RenderGrid::set_min_columns, st->min_cols)
.bind(&RenderGrid::set_column_spacing, st->spacing)
.bind(&RenderGrid::set_row_spacing, st->spacing))"
        },

        ControlExample {
            .title = "自适应同行等高卡片 (cell_height = 0)",
            .content = ResponsiveGrid {
                make_resp_demo_card("短文本卡片", "单行简介。", Color{0.16f, 0.60f, 0.98f, 1.0f}),
                make_resp_demo_card("多行内容卡片", "当同处一行的卡片内容行数不一致时，ResponsiveGrid 在 cell_height <= 0 时自动对齐同行最高项高度。", Color{0.10f, 0.72f, 0.64f, 1.0f}),
                make_resp_demo_card("中等卡片", "自动统一整行视觉高度，告别参差不齐。", Color{0.62f, 0.44f, 0.96f, 1.0f})
            }
            .max_item_width(260.0f)
            .min_columns(2)
            .spacing(12.0f)
            .cell_height(0.0f),
            .output = TextBlock("输出：cell_height = 0.0f 自动测量每行最大高度并统一拉伸对齐")
                .font_size(12.5f)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"(auto card = [](const char* title, const char* desc, Color accent) {
    return Box(HStack {
        Box().size(10.0f, 38.0f).background_color(accent).corner_radius(5.0f),
        Expanded(VStack {
            Text(title).font_size(13.5f).font_weight(FontWeight::SemiBold),
            Text(desc).font_size(11.5f).overflow(TextOverflow::Wrap).role(TextRole::Secondary).max_lines(3)
        }.align_items(AlignItems::Stretch).spacing(4.0f))
    }.align_items(AlignItems::Center).spacing(12.0f))
    .border_width(1.0f).corner_radius(8.0f).padding(14.0f, 16.0f).theme_card(true).pointer_reveal(true);
};

ResponsiveGrid {
    card("短文本卡片", "单行简介。", Color{0.16f, 0.60f, 0.98f, 1.0f}),
    card("多行内容卡片", "当同处一行的卡片内容行数不一致时，ResponsiveGrid 在 cell_height <= 0 时自动对齐同行最高项高度。", Color{0.10f, 0.72f, 0.64f, 1.0f}),
    card("中等卡片", "自动统一整行视觉高度，告别参差不齐。", Color{0.62f, 0.44f, 0.96f, 1.0f})
}
.max_item_width(260.0f)
.min_columns(2)
.spacing(12.0f)
.cell_height(0.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
