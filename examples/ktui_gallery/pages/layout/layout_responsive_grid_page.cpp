#include "../gallery_pages.hpp"
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr make_resp_demo_card(const char* title, const char* subtitle, Color accent) {
    return Box {
        .border_width = 1.0f,
        .corner_radius = 8.0f,
        .padding = EdgeInsets(14.0f, 16.0f),
        .theme_card = true,
        .child = HStack {
            .align_items = AlignItems::Center,
            .spacing = 12.0f,
            .children = {
                Box {
                    .width = 10.0f,
                    .height = 38.0f,
                    .background_color = accent,
                    .corner_radius = 5.0f
                },
                Expanded {
                    .child = VStack {
                        .align_items = AlignItems::Stretch,
                        .spacing = 4.0f,
                        .children = {
                            Text {
                                .text = title,
                                .font_size = 13.5f,
                                .font_weight = FontWeight::SemiBold,
                                .overflow = TextOverflow::Ellipsis
                            },
                            Text {
                                .text = subtitle,
                                .font_size = 11.5f,
                                .overflow = TextOverflow::Wrap,
                                .role = TextRole::Secondary,
                                .max_lines = 2
                            }
                        }
                    }
                }
            }
        },
        .pointer_reveal = true
    };
}

} // namespace

// ==================== ResponsiveGrid 无留白响应式自适应网格独立展示页 ====================
WidgetPtr build_layout_responsive_grid_page(GalleryApp& app) {
    struct PageState {
        Property<float> max_item_w{280.0f};
        Property<std::string> max_item_w_label{"单卡最大宽度 (max_item_width): 280 px"};
        Property<int> min_cols_idx{1};
        Property<uint32_t> min_cols{2};
        Property<float> spacing{12.0f};
        Property<std::string> spacing_label{"行列间距: 12 px"};
    };
    auto st = std::make_shared<PageState>();

    std::vector<WidgetPtr> demo_cards;
    const struct { const char* t; const char* d; Color c; } specs[] = {
        {"卡片 01 · 自动等宽", "始终 100% 铺满可用行宽，不留右侧空白",   Color{0.16f, 0.60f, 0.98f, 1.0f}},
        {"卡片 02 · 超宽增列", "当列宽超过 max_item_width 自动加一列",   Color{0.10f, 0.72f, 0.64f, 1.0f}},
        {"卡片 03 · 比例收缩", "增列后所有卡片按新列数平滑等比收窄",     Color{0.44f, 0.52f, 0.96f, 1.0f}},
        {"卡片 04 · 最小列数", "窄屏下仍至少保留 min_columns 列显示",    Color{0.92f, 0.62f, 0.18f, 1.0f}},
        {"卡片 05 · 同行等高", "cell_height <= 0 时自动对齐同行最高项",  Color{0.92f, 0.36f, 0.54f, 1.0f}},
        {"卡片 06 · 零自绘",   "框架默认内置布局，直接声明即可使用",     Color{0.20f, 0.74f, 0.40f, 1.0f}},
        {"卡片 07 · 拖拽窗口", "拉宽或缩窄窗口即可实时观察列数切换",     Color{0.94f, 0.52f, 0.24f, 1.0f}},
        {"卡片 08 · Fluent 2", "配合 theme_card + pointer_reveal 效果",  Color{0.62f, 0.44f, 0.96f, 1.0f}}
    };
    for (const auto& s : specs) {
        demo_cards.push_back(make_resp_demo_card(s.t, s.d, s.c));
    }

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 14.0f,
        .children = {
            app.make_page_title("ResponsiveGrid 响应式自适应网格", 22.0f),
            app.make_muted("框架默认内置布局：根据容器宽度动态计算列数，每行至少保留 min_columns 列；当单列宽度超过 max_item_width 时自动增加一列并等比收窄，始终 100% 铺满行宽、无右侧留白。", 12.5f),

            // 交互参数调节面板
            app.make_card(VStack {
                .align_items = AlignItems::Stretch,
                .spacing = 12.0f,
                .children = {
                    HStack {
                        .align_items = AlignItems::Center,
                        .spacing = 12.0f,
                        .children = {
                            Text { .text = "最小列数 (min_columns):", .font_size = 12.5f, .font_weight = FontWeight::Medium },
                            SegmentedControl {
                                .items = {
                                    SegmentedItem{ .label = "至少 1 列" },
                                    SegmentedItem{ .label = "至少 2 列" },
                                    SegmentedItem{ .label = "至少 3 列" }
                                },
                                .on_change = [st](int idx) {
                                    st->min_cols.set(static_cast<uint32_t>(idx + 1));
                                }
                            }.bind_two_way(st->min_cols_idx),
                            Spacer {},
                            Text { .font_size = 12.0f }.bind(&RenderText::set_text, st->spacing_label).bind(&RenderText::set_color, app.muted_text)
                        }
                    },
                    HStack {
                        .align_items = AlignItems::Center,
                        .spacing = 16.0f,
                        .children = {
                            Expanded {
                                .child = VStack {
                                    .align_items = AlignItems::Stretch,
                                    .spacing = 4.0f,
                                    .children = {
                                        Text { .font_size = 12.0f }.bind(&RenderText::set_text, st->max_item_w_label).bind(&RenderText::set_color, app.muted_text),
                                        Slider {
                                            .min_value = 160.0f,
                                            .max_value = 420.0f,
                                            .step = 10.0f,
                                            .on_change = [st](float v) {
                                                st->max_item_w_label.set("单卡最大宽度 (max_item_width): " + std::to_string(static_cast<int>(std::lround(v))) + " px");
                                            }
                                        }.bind_two_way(st->max_item_w)
                                    }
                                }
                            },
                            Expanded {
                                .child = VStack {
                                    .align_items = AlignItems::Stretch,
                                    .spacing = 4.0f,
                                    .children = {
                                        Text { .text = "行列间距 (column_spacing / row_spacing)", .font_size = 12.0f, .role = TextRole::Muted },
                                        Slider {
                                            .min_value = 4.0f,
                                            .max_value = 24.0f,
                                            .step = 2.0f,
                                            .on_change = [st](float v) {
                                                st->spacing_label.set("行列间距: " + std::to_string(static_cast<int>(std::lround(v))) + " px");
                                            }
                                        }.bind_two_way(st->spacing)
                                    }
                                }
                            }
                        }
                    }
                }
            }),

            // 实时 ResponsiveGrid 展示区
            ResponsiveGrid {
                .max_item_width = st->max_item_w.get(),
                .min_columns = st->min_cols.get(),
                .column_spacing = st->spacing.get(),
                .row_spacing = st->spacing.get(),
                .cell_height = 84.0f,
                .children = std::move(demo_cards)
            }.bind(&RenderGrid::set_max_item_width, st->max_item_w)
             .bind(&RenderGrid::set_min_columns, st->min_cols)
             .bind(&RenderGrid::set_column_spacing, st->spacing)
             .bind(&RenderGrid::set_row_spacing, st->spacing)
        }
    });
}

} // namespace gallery::pages
