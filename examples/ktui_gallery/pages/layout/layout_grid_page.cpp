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

WidgetPtr make_demo_tile(const std::string& label, Color bg, float w = -1.0f, float h = 42.0f) {
    return Box(
        Text(label)
            .font_size(12.5f)
            .color(Color::white())
            .font_weight(FontWeight::Medium)
    )
    .size(w, h)
    .background_color(bg)
    .border(Color{1.0f, 1.0f, 1.0f, 0.16f}, 1.0f)
    .corner_radius(6.0f)
    .padding(6.0f, 12.0f)
    .alignment(Alignment::center());
}

WidgetPtr make_stage_box(WidgetPtr child, float height = -1.0f) {
    return Box(std::move(child))
        .height(height)
        .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
        .border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
        .corner_radius(6.0f)
        .padding(10.0f, 10.0f);
}

const Color kBlue   {0.00f, 0.47f, 0.84f, 0.88f};
const Color kTeal   {0.06f, 0.60f, 0.56f, 0.88f};
const Color kPurple {0.48f, 0.36f, 0.86f, 0.88f};
const Color kAmber  {0.82f, 0.52f, 0.10f, 0.88f};
const Color kCoral  {0.84f, 0.30f, 0.36f, 0.88f};
const Color kGreen  {0.16f, 0.62f, 0.34f, 0.88f};

} // namespace

// ==================== Grid 二维网格布局 ====================
WidgetPtr build_layout_grid_page(GalleryApp& app) {
    auto grid_output = std::make_shared<Property<std::string>>(
        "输出：3 列 | " + app.layout_grid_gap_label.get());

    auto weights_idx    = std::make_shared<Property<int>>(0);
    auto weights_status = std::make_shared<Property<std::string>>("输出：当前比例轨道 {1.0, 2.0, 1.0}");

    auto min_w        = std::make_shared<Property<float>>(160.0f);
    auto min_w_status = std::make_shared<Property<std::string>>("输出：min_item_width = 160 px（随宽度自动增减列）");

    return app.make_scroll_page(VStack {
        page_header(app, "二维网格布局 (Grid / GridItem)",
                    "支持固定列数、CSS fr 比例权重轨道 (column_weights)、min_item_width 响应式 auto-fit 列数以及 GridItem 跨列合并。"),

        ControlExample {
            .title = "固定列网格 + GridItem 跨列 (column_span = 2)",
            .content = make_stage_box(
                Grid {
                    GridItem(make_demo_tile("横跨 2 列 (column_span = 2)", kBlue)).column_span(2),
                    make_demo_tile("单元格 2", kTeal),
                    make_demo_tile("单元格 3", kPurple),
                    make_demo_tile("单元格 4", kAmber),
                    make_demo_tile("单元格 5", kGreen),
                    make_demo_tile("单元格 6", kCoral)
                }
                .columns(app.layout_grid_cols.get())
                .spacing(app.layout_grid_gap.get())
                .cell_height(48.0f)
                .bind(&RenderGrid::set_columns, app.layout_grid_cols)
                .bind(&RenderGrid::set_column_spacing, app.layout_grid_gap)
                .bind(&RenderGrid::set_row_spacing, app.layout_grid_gap)
            ),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, grid_output)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                SegmentedControl {
                    SegmentedItem("2 列"),
                    SegmentedItem("3 列"),
                    SegmentedItem("4 列")
                }
                .on_change([&app, grid_output](int idx) {
                    const uint32_t cols = static_cast<uint32_t>(idx + 2);
                    app.layout_grid_cols.set(cols);
                    grid_output->set("输出：" + std::to_string(cols) + " 列 | " + app.layout_grid_gap_label.get());
                })
                .bind_two_way(app.layout_grid_cols_idx),
                Text("间距").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                Slider()
                    .range(4.0f, 20.0f)
                    .step(2.0f)
                    .width(120.0f)
                    .on_change([&app, grid_output](float v) {
                        const std::string s = "网格间距: " + std::to_string(static_cast<int>(std::lround(v))) + " px";
                        app.layout_grid_gap_label.set(s);
                        grid_output->set("输出：" + std::to_string(app.layout_grid_cols.get()) + " 列 | " + s);
                    })
                    .bind_two_way(app.layout_grid_gap)
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"ktui(auto tile = [](const char* text, Color bg) {
    return Box(Text(text).font_size(12.5f).color(Color::white()))
        .background_color(bg).corner_radius(6.0f).alignment(Alignment::center());
};

Box(
    Grid {
        GridItem(tile("横跨 2 列 (column_span = 2)", kBlue)).column_span(2),
        tile("单元格 2", kTeal),
        tile("单元格 3", kPurple),
        tile("单元格 4", kAmber),
        tile("单元格 5", kGreen),
        tile("单元格 6", kCoral)
    }
    .columns(app.layout_grid_cols.get())
    .spacing(app.layout_grid_gap.get())
    .cell_height(48.0f)
    .bind(&RenderGrid::set_columns, app.layout_grid_cols)
    .bind(&RenderGrid::set_column_spacing, app.layout_grid_gap)
    .bind(&RenderGrid::set_row_spacing, app.layout_grid_gap)
).background_color(Color{0.0f, 0.0f, 0.0f, 0.14f}).corner_radius(6.0f).padding(10.0f))ktui"
        },

        ControlExample {
            .title = "比例权重轨道 (column_weights)",
            .content = make_stage_box(Grid {
                make_demo_tile("侧边栏 (A)", kPurple),
                make_demo_tile("主工作区 (B)", kBlue),
                make_demo_tile("检查器 (C)", kTeal)
            }
            .column_weights({1.0f, 2.0f, 1.0f})
            .spacing(8.0f)
            .cell_height(52.0f)
            .bind(weights_idx, [](RenderGrid& n, int idx) {
                if (idx == 1)      n.set_column_weights({1.0f, 1.0f, 2.5f});
                else if (idx == 2) n.set_column_weights({1.0f, 1.0f, 1.0f});
                else               n.set_column_weights({1.0f, 2.0f, 1.0f});
            })),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, weights_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {
                SegmentedItem("1 : 2 : 1"),
                SegmentedItem("1 : 1 : 2.5"),
                SegmentedItem("等分 1 : 1 : 1")
            }
            .on_change([weights_status](int idx) {
                static constexpr const char* kDesc[] = {
                    "{1.0, 2.0, 1.0}", "{1.0, 1.0, 2.5}", "{1.0, 1.0, 1.0}"
                };
                if (idx >= 0 && idx < 3) {
                    weights_status->set(std::string("输出：当前比例轨道 ") + kDesc[idx]);
                }
            })
            .bind_two_way(weights_idx),
            .stacked_layout = true,
            .source_code = R"ktui(auto tile = [](const char* text, Color bg) {
    return Box(Text(text).font_size(12.5f).color(Color::white()))
        .background_color(bg).corner_radius(6.0f).alignment(Alignment::center());
};

Box(
    Grid {
        tile("侧边栏 (A)", kPurple),
        tile("主工作区 (B)", kBlue),
        tile("检查器 (C)", kTeal)
    }
    .column_weights({1.0f, 2.0f, 1.0f})
    .spacing(8.0f)
    .cell_height(52.0f)
    .bind(weights_idx, [](RenderGrid& n, int idx) {
        if (idx == 1)      n.set_column_weights({1.0f, 1.0f, 2.5f});
        else if (idx == 2) n.set_column_weights({1.0f, 1.0f, 1.0f});
        else               n.set_column_weights({1.0f, 2.0f, 1.0f});
    })
).background_color(Color{0.0f, 0.0f, 0.0f, 0.14f}).corner_radius(6.0f).padding(10.0f))ktui"
        },

        ControlExample {
            .title = "响应式 auto-fit 网格 (min_item_width)",
            .content = make_stage_box(Grid {
                make_demo_tile("GPU 帧耗时: 0.42ms", kBlue),
                make_demo_tile("脏瓦片剔除: 99.9%", kGreen),
                make_demo_tile("活跃图集: 2048px", kTeal),
                make_demo_tile("并发帧槽: 2 In-Flight", kPurple),
                make_demo_tile("布局求解: 零堆分配", kAmber),
                make_demo_tile("刷新率: 原生 VSync", kCoral)
            }
            .min_item_width(160.0f)
            .spacing(8.0f)
            .cell_height(56.0f)
            .bind(&RenderGrid::set_min_item_width, min_w)),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, min_w_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Text("最小列宽").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                Slider()
                    .range(110.0f, 240.0f)
                    .step(10.0f)
                    .width(140.0f)
                    .on_change([min_w_status](float v) {
                        min_w_status->set("输出：min_item_width = " +
                            std::to_string(static_cast<int>(std::lround(v))) + " px");
                    })
                    .bind_two_way(min_w)
            }
            .align_items(AlignItems::Center)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"(auto tile = [](const char* text, Color bg) {
    return Box(Text(text).font_size(12.5f).color(Color::white()))
        .background_color(bg).corner_radius(6.0f).alignment(Alignment::center());
};

Box(
    Grid {
        tile("GPU 帧耗时: 0.42ms", kBlue),
        tile("脏瓦片剔除: 99.9%", kGreen),
        tile("活跃图集: 2048px", kTeal),
        tile("并发帧槽: 2 In-Flight", kPurple),
        tile("布局求解: 零堆分配", kAmber),
        tile("刷新率: 原生 VSync", kCoral)
    }
    .min_item_width(160.0f)
    .spacing(8.0f)
    .cell_height(56.0f)
    .bind(&RenderGrid::set_min_item_width, min_w)
).background_color(Color{0.0f, 0.0f, 0.0f, 0.14f}).corner_radius(6.0f).padding(10.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
