#include "../gallery_pages.hpp"
#include <ktui/pal/clipboard.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <cstdio>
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

} // namespace

// ==================== DataGrid ====================
WidgetPtr build_data_grid_page(GalleryApp& app) {
    static const std::vector<DataGridColumn> kCols = {
        DataGridColumn("ID", 72.0f).sortable(true).numeric(true),
        DataGridColumn("模块名称", 180.0f).sortable(true).numeric(false),
        DataGridColumn("渲染后端", 145.0f).sortable(true).numeric(false),
        DataGridColumn("耗时 (ms)", 100.0f).sortable(true).numeric(true),
        DataGridColumn("状态", 0.0f).sortable(true).numeric(false)
    };

    static const std::vector<std::vector<std::string>> kRows = []() {
        static constexpr const char* kMods[] = {
            "TileBinning", "GaussianShadow", "MicaBackdrop", "ThemeRipple",
            "NanoSVG", "FlexLayout", "TextShaper", "Compositor"
        };
        static constexpr const char* kBackends[] = {
            "D3D12 Compute", "Vulkan Compute", "CPU AVX2", "WebGPU / WASM"
        };
        static constexpr const char* kStatus[] = {"120 FPS 就绪", "GPU 加速", "缓存命中", "活跃"};
        std::vector<std::vector<std::string>> r;
        r.reserve(5000);
        for (int i = 0; i < 5000; ++i) {
            char ms_buf[16];
            std::snprintf(ms_buf, sizeof(ms_buf), "%.2f",
                          0.15 + static_cast<double>((i * 37) % 450) / 100.0);
            r.push_back({
                std::to_string(i + 1),
                std::string(kMods[i % 8]) + " #" + std::to_string((i / 8) + 1),
                kBackends[i % 4],
                ms_buf,
                kStatus[i % 4]
            });
        }
        return r;
    }();

    static const std::vector<DataGridColumn> kMetricCols = {
        DataGridColumn("指标项", 170.0f).sortable(true).numeric(false),
        DataGridColumn("采样数", 96.0f).sortable(true).numeric(true),
        DataGridColumn("P50 (ms)", 96.0f).sortable(true).numeric(true),
        DataGridColumn("P99 (ms)", 96.0f).sortable(true).numeric(true),
        DataGridColumn("说明", 0.0f).sortable(false).numeric(false)
    };

    static const std::vector<std::vector<std::string>> kMetricRows = {
        {"16x16 瓦片分箱",   "1024", "0.08", "0.14", "多线程并行分箱，零锁竞争"},
        {"SDF 圆角矩形光栅", "4096", "0.19", "0.31", "欧氏精确圆角与四边抗锯齿"},
        {"字形图集按需合成", "2048", "0.11", "0.22", "线性空间伽马校正与亚像素对齐"},
        {"高斯阴影 & 模糊",  "512",  "0.26", "0.42", "解析高斯内阴影与双边背景模糊"},
        {"脏区局部回写提交", "128",  "0.05", "0.09", "仅合成受影响瓦片，静止零功耗"}
    };

    auto dg_overflow = std::make_shared<Property<DataGridCellOverflow>>(DataGridCellOverflow::Ellipsis);
    auto dg_tabular  = std::make_shared<Property<bool>>(false);
    auto dg_status   = std::make_shared<Property<std::string>>(
        app.datagrid_status.get().empty() ? "输出：点击表头排序或点击行查看选中索引（支持 Ctrl / Shift / 框选）"
                                          : "输出：" + app.datagrid_status.get());

    auto metric_tabular = std::make_shared<Property<bool>>(true);
    auto metric_rubber  = std::make_shared<Property<bool>>(true);
    auto metric_status  = std::make_shared<Property<std::string>>("输出：点击任意行查看性能指标明细");

    static constexpr const char* kLeafSvg =
        "M17 8C8 10 5.9 16.17 3.82 21.34L5.71 22l1-2.3A4.49 4.49 0 0 0 8 20C19 20 22 3 22 3c-1 2-8 2.25-13 3.25S2 11.5 2 13.5s1.75 3.75 1.75 3.75C7 8 17 8 17 8z";
    const Color kLeafGreen{0.34f, 0.78f, 0.42f, 1.0f};

    static const std::vector<DataGridColumn> kTaskCols = {
        DataGridColumn("名称", 220.0f).sortable(true).numeric(false),
        DataGridColumn("状态", 96.0f).sortable(true).numeric(false),
        DataGridColumn("CPU", 74.0f).sortable(true).numeric(true).summary("5%"),
        DataGridColumn("内存", 108.0f).sortable(true).numeric(true).summary("66%"),
        DataGridColumn("磁盘", 92.0f).sortable(true).numeric(true).summary("1%"),
        DataGridColumn("GPU", 74.0f).sortable(true).numeric(true).summary("13%")
    };

    const std::vector<DataGridRow> task_rows = {
        DataGridRow({"应用 (4)"})
            .id("group_apps")
            .is_group_header(true)
            .is_expanded(true)
            .children({
                DataGridRow({"Antigravity (4)", "", "0.2%", "1,341.7 MB", "0.1 MB/秒", "0.7%"})
                    .id("antigravity")
                    .is_expanded(true)
                    .cell_meta({
                        {},
                        {.icon_svg = kLeafSvg, .icon_tint = kLeafGreen},
                        {.heat = 0.08f},
                        {.heat = 0.88f},
                        {.heat = 0.12f},
                        {.heat = 0.14f}
                    })
                    .children({
                        DataGridRow({"Antigravity", "", "0%", "531.0 MB", "0 MB/秒", "0.7%"})
                            .cell_meta({{}, {}, {.heat = 0.05f}, {.heat = 0.58f}, {.heat = 0.05f}, {.heat = 0.14f}}),
                        DataGridRow({"Antigravity", "", "0%", "312.6 MB", "0.1 MB/秒", "0%"})
                            .cell_meta({{}, {}, {.heat = 0.05f}, {.heat = 0.42f}, {.heat = 0.10f}, {.heat = 0.05f}}),
                        DataGridRow({"language_server.exe", "", "0.2%", "189.1 MB", "0 MB/秒", "0%"})
                            .cell_meta({{}, {}, {.heat = 0.08f}, {.heat = 0.28f}, {.heat = 0.05f}, {.heat = 0.05f}}),
                        DataGridRow({"Antigravity", "效率模式", "0%", "14.9 MB", "0 MB/秒", "0%"})
                            .cell_meta({{}, {.icon_svg = kLeafSvg, .icon_tint = kLeafGreen}, {.heat = 0.05f}, {.heat = 0.08f}, {.heat = 0.05f}, {.heat = 0.05f}})
                    }),
                DataGridRow({"Microsoft Edge (3)", "", "0.1%", "1,320.9 MB", "0.3 MB/秒", "0%"})
                    .id("msedge")
                    .is_expanded(false)
                    .cell_meta({
                        {},
                        {.icon_svg = kLeafSvg, .icon_tint = kLeafGreen},
                        {.heat = 0.06f},
                        {.heat = 0.85f},
                        {.heat = 0.20f},
                        {.heat = 0.05f}
                    })
                    .children({
                        DataGridRow({"Edge GPU Process", "", "0.1%", "412.4 MB", "0.2 MB/秒", "0%"})
                            .cell_meta({{}, {}, {.heat = 0.06f}, {.heat = 0.46f}, {.heat = 0.14f}, {.heat = 0.05f}}),
                        DataGridRow({"Edge Renderer (Docs)", "", "0%", "168.0 MB", "0 MB/秒", "0%"})
                            .cell_meta({{}, {}, {.heat = 0.05f}, {.heat = 0.24f}, {.heat = 0.05f}, {.heat = 0.05f}}),
                        DataGridRow({"Edge Utility", "效率模式", "0%", "28.3 MB", "0.1 MB/秒", "0%"})
                            .cell_meta({{}, {.icon_svg = kLeafSvg, .icon_tint = kLeafGreen}, {.heat = 0.05f}, {.heat = 0.08f}, {.heat = 0.08f}, {.heat = 0.05f}})
                    }),
                DataGridRow({"Visual Studio Code (2)", "", "0.3%", "870.5 MB", "0 MB/秒", "0%"})
                    .id("vscode")
                    .is_expanded(false)
                    .cell_meta({{}, {}, {.heat = 0.12f}, {.heat = 0.62f}, {.heat = 0.05f}, {.heat = 0.05f}})
                    .children({
                        DataGridRow({"Code.exe", "", "0.2%", "520.0 MB", "0 MB/秒", "0%"})
                            .cell_meta({{}, {}, {.heat = 0.10f}, {.heat = 0.48f}, {.heat = 0.05f}, {.heat = 0.05f}}),
                        DataGridRow({"clangd.exe", "", "0.1%", "350.5 MB", "0 MB/秒", "0%"})
                            .cell_meta({{}, {}, {.heat = 0.08f}, {.heat = 0.36f}, {.heat = 0.05f}, {.heat = 0.05f}})
                    }),
                DataGridRow({"KerneTile Gallery", "", "0%", "8.2 MB", "0 MB/秒", "0%"})
                    .id("kernetile")
                    .cell_meta({{}, {}, {.heat = 0.04f}, {.heat = 0.06f}, {.heat = 0.04f}, {.heat = 0.04f}})
            })
    };

    State<std::string> task_status{"输出：点击“应用 (4)”或子进程箭头可平滑折叠/展开；右键任意行可打开上下文菜单，右键表头可显隐列"};

    static const std::vector<DataGridColumn> kCustomCols = {
        DataGridColumn("服务名称", 190.0f).sortable(true).icon(fluent_icons::kSearch).icon_tint(Color{0.42f, 0.72f, 1.0f, 1.0f}),
        DataGridColumn("状态", 115.0f).sortable(true).icon(fluent_icons::kEye),
        DataGridColumn("CPU", 86.0f).sortable(true).numeric(true),
        DataGridColumn("更新周期", 0.0f).sortable(true).icon(fluent_icons::kCalendar)
    };
    const std::vector<DataGridRow> custom_tree_rows = {
        DataGridRow({"系统服务 (3)"})
            .id("grp_svc")
            .is_group_header(true)
            .is_expanded(true)
            .children({
                DataGridRow({"RenderPipeline", "运行中", "1.4%", "8 ms"})
                    .id("svc_render")
                    .is_expanded(true)
                    .children({
                        DataGridRow({"TileBinner", "活跃", "0.6%", "2 ms"}).id("svc_binner"),
                        DataGridRow({"GlyphAtlas", "活跃", "0.8%", "4 ms"}).id("svc_atlas")
                    }),
                DataGridRow({"ThemeWatcher", "空闲", "0.1%", "16 ms"}).id("svc_theme")
            })
    };
    State<int> hdr_theme_idx{0};
    State<int> density_idx{1};
    State<int> rename_tick{0};
    State<bool> extra_col_on{false};
    State<std::string> custom_status{"输出：可动态切换行高、表头高度、背景/字体、列图标及增删列"};

    return app.make_scroll_page(VStack {
        page_header(app, "数据表格 (DataGrid / TreeDataGrid)",
                    "WinUI 3 高性能虚拟化数据表格，支持 5,000+ 行视口虚拟化渲染、Windows 11 任务管理器级双行汇总表头、热力图单元格着色、可折叠分组与子进程平滑动画、自定义表头样式/图标及动态改列。"),

        ControlExample {
            .title = "任务管理器多列树表 (TreeDataGrid：分组折叠动画 + 右键菜单 + 双行汇总表头 + 热力图)",
            .content = TreeDataGrid()
                .columns(kTaskCols)
                .tree_rows(task_rows)
                .row_height(32.0f)
                .height(340.0f)
                .tabular_nums(true)
                .on_row_expanded([task_status](const std::string& id, bool expanded) mutable {
                    task_status.set("输出：进程组 [" + id + "] 已" + (expanded ? "展开" : "折叠"));
                })
                .on_row_selected([task_status](size_t idx) mutable {
                    task_status.set("输出：已选中当前可见树表行 #" + std::to_string(idx + 1));
                })
                .context_menu_builder([task_status](const DataGridContextMenuEvent& ev) mutable -> std::vector<MenuFlyoutItem> {
                    if (!ev.grid || ev.orig_row < 0 || static_cast<size_t>(ev.orig_row) >= ev.grid->rows().size()) {
                        return {};
                    }
                    RenderDataGrid* grid = ev.grid;
                    auto alive = grid->alive_token();
                    const size_t orig = static_cast<size_t>(ev.orig_row);
                    const auto& row_cells = grid->rows()[orig];
                    const std::string row_name = row_cells.empty() ? std::string("行") : row_cells[0];

                    std::vector<MenuFlyoutItem> items;
                    if (orig < grid->row_visuals().size() && grid->row_visuals()[orig].has_children) {
                        const bool is_exp = grid->row_visuals()[orig].is_expanded;
                        items.push_back(MenuFlyoutItem(is_exp ? "折叠分组/子进程" : "展开分组/子进程")
                            .on_click([grid, alive, orig]() {
                                if (alive.expired()) return;
                                grid->toggle_row_expanded(orig);
                            }));
                        items.push_back(MenuFlyoutItem::separator());
                    }

                    items.push_back(MenuFlyoutItem("复制名称: " + row_name)
                        .shortcut("Ctrl+C")
                        .on_click([task_status, row_name]() mutable {
                            Clipboard::set_text(row_name);
                            task_status.set("输出：已复制名称「" + row_name + "」到剪贴板");
                        }));

                    std::string full_line;
                    for (size_t i = 0; i < row_cells.size(); ++i) {
                        if (i > 0) full_line += " | ";
                        full_line += row_cells[i];
                    }
                    items.push_back(MenuFlyoutItem("复制整行数据")
                        .on_click([task_status, full_line, row_name]() mutable {
                            Clipboard::set_text(full_line);
                            task_status.set("输出：已复制「" + row_name + "」整行 -> " + full_line);
                        }));

                    if (ev.col >= 0 && static_cast<size_t>(ev.col) < grid->columns().size()) {
                        const size_t c = static_cast<size_t>(ev.col);
                        const std::string col_title = grid->columns()[c].title();
                        items.push_back(MenuFlyoutItem::separator());
                        items.push_back(MenuFlyoutItem("按「" + col_title + "」排序")
                            .on_click([grid, alive, c, task_status, col_title]() mutable {
                                if (alive.expired()) return;
                                grid->sort_by_column(c);
                                task_status.set("输出：已按列「" + col_title + "」切换排序");
                            }));
                        if (c > 0) {
                            items.push_back(MenuFlyoutItem("隐藏列「" + col_title + "」")
                                .on_click([grid, alive, c, task_status, col_title]() mutable {
                                    if (alive.expired()) return;
                                    grid->set_column_visible(c, false);
                                    task_status.set("输出：已隐藏列「" + col_title + "」（右键表头可恢复显示）");
                                }));
                        }
                    }

                    items.push_back(MenuFlyoutItem::separator());
                    items.push_back(MenuFlyoutItem("结束任务 (演示)")
                        .shortcut("Del")
                        .on_click([task_status, row_name]() mutable {
                            task_status.set("输出：右键菜单触发「结束任务」-> " + row_name);
                        }));
                    return items;
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .bind(&RenderTextBlock::set_text, task_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(TreeDataGrid()
    .columns({
        DataGridColumn("名称", 220.0f).sortable(true),
        DataGridColumn("状态", 96.0f).sortable(true),
        DataGridColumn("CPU", 74.0f).sortable(true).numeric(true).summary("5%"),
        DataGridColumn("内存", 108.0f).sortable(true).numeric(true).summary("66%"),
        DataGridColumn("磁盘", 92.0f).sortable(true).numeric(true).summary("1%"),
        DataGridColumn("GPU", 74.0f).sortable(true).numeric(true).summary("13%")
    })
    .tree_rows({
        DataGridRow({"应用 (4)"})
            .is_group_header(true)
            .is_expanded(true)
            .children({
                DataGridRow({"Antigravity (4)", "", "0.2%", "1,341.7 MB", "0.1 MB/秒", "0.7%"})
                    .id("antigravity")
                    .is_expanded(true)
                    .cell_meta({
                        {},
                        {.icon_svg = kLeafSvg, .icon_tint = Color{0.34f, 0.78f, 0.42f, 1.0f}},
                        {.heat = 0.08f}, {.heat = 0.88f}, {.heat = 0.12f}, {.heat = 0.14f}
                    })
                    .children({
                        DataGridRow({"Antigravity", "", "0%", "531.0 MB", "0 MB/秒", "0.7%"})
                            .cell_meta({{}, {}, {.heat = 0.05f}, {.heat = 0.58f}, {.heat = 0.05f}, {.heat = 0.14f}}),
                        DataGridRow({"language_server.exe", "", "0.2%", "189.1 MB", "0 MB/秒", "0%"})
                            .cell_meta({{}, {}, {.heat = 0.08f}, {.heat = 0.28f}, {.heat = 0.05f}, {.heat = 0.05f}})
                    })
            })
    })
    .row_height(32.0f)
    .height(340.0f)
    .tabular_nums(true)
    .on_row_expanded([task_status](const std::string& id, bool expanded) mutable {
        task_status.set("输出：进程组 [" + id + "] 已" + (expanded ? "展开" : "折叠"));
    })
    .context_menu_builder([task_status](const DataGridContextMenuEvent& ev) mutable -> std::vector<MenuFlyoutItem> {
        if (!ev.grid || ev.orig_row < 0) return {};
        const auto& cells = ev.grid->rows()[static_cast<size_t>(ev.orig_row)];
        const std::string name = cells.empty() ? "" : cells[0];
        return {
            MenuFlyoutItem("复制名称: " + name).on_click([task_status, name]() mutable {
                Clipboard::set_text(name);
                task_status.set("输出：已复制「" + name + "」");
            }),
            MenuFlyoutItem("按当前列排序").on_click([grid = ev.grid, alive = ev.grid->alive_token(), c = ev.col]() {
                if (!alive.expired() && c >= 0) grid->sort_by_column(static_cast<size_t>(c));
            })
        };
    }))ktui"
        },

        ControlExample {
            .title = "自定义行高、表头样式/图标与运行时动态改列",
            .content = TreeDataGrid()
                .columns(kCustomCols)
                .tree_rows(custom_tree_rows)
                .row_height(36.0f)
                .header_height(44.0f)
                .height(235.0f)
                .tabular_nums(true)
                .on_row_expanded([custom_status](const std::string& id, bool expanded) mutable {
                    custom_status.set("输出：节点 [" + id + "] 已" + (expanded ? "展开" : "折叠"));
                })
                .bind(hdr_theme_idx, [](RenderDataGrid& n, int mode) {
                    if (mode == 0) {
                        n.set_header_background(std::nullopt);
                        n.set_header_text_color(std::nullopt);
                        n.set_header_font_size(0.0f);
                        n.set_header_font_weight(std::nullopt);
                        n.set_header_font_family("");
                    } else if (mode == 1) {
                        n.set_header_background(Color{0.10f, 0.22f, 0.38f, 0.92f});
                        n.set_header_text_color(Color{0.88f, 0.95f, 1.0f, 1.0f});
                        n.set_header_font_size(13.5f);
                        n.set_header_font_weight(FontWeight::SemiBold);
                        n.set_header_font_family("Segoe UI");
                    } else {
                        n.set_header_background(Color{0.30f, 0.20f, 0.08f, 0.92f});
                        n.set_header_text_color(Color{1.0f, 0.88f, 0.62f, 1.0f});
                        n.set_header_font_size(14.0f);
                        n.set_header_font_weight(FontWeight::Bold);
                        n.set_header_font_family("Consolas");
                    }
                })
                .bind(density_idx, [](RenderDataGrid& n, int idx) {
                    if (idx == 0) {
                        n.set_row_height(28.0f);
                        n.set_header_height(32.0f);
                    } else if (idx == 1) {
                        n.set_row_height(36.0f);
                        n.set_header_height(44.0f);
                    } else {
                        n.set_row_height(44.0f);
                        n.set_header_height(54.0f);
                    }
                })
                .bind(rename_tick, [](RenderDataGrid& n, int tick) {
                    const bool alt = (tick % 2) != 0;
                    n.set_column_title(0, alt ? "核心进程" : "服务名称");
                    n.set_column_icon(1, alt ? fluent_icons::kCalendar : fluent_icons::kEye,
                                      alt ? std::optional<Color>{Color{0.96f, 0.68f, 0.28f, 1.0f}} : std::nullopt);
                })
                .bind(extra_col_on, [](RenderDataGrid& n, bool on) {
                    if (on && n.columns().size() == 4) {
                        n.insert_column(4, DataGridColumn("GPU", 82.0f).numeric(true).icon(fluent_icons::kSearch));
                    } else if (!on && n.columns().size() > 4) {
                        n.erase_column(4);
                    }
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .bind(&RenderTextBlock::set_text, custom_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    SegmentedControl {
                        SegmentedItem("默认表头"),
                        SegmentedItem("深蓝强调"),
                        SegmentedItem("琥珀粗体")
                    }
                    .selected_index(0)
                    .on_change([hdr_theme_idx, custom_status](int idx) mutable {
                        hdr_theme_idx.set(idx);
                        custom_status.set("输出：已切换表头背景与字体样式 #" + std::to_string(idx + 1));
                    }),
                    SegmentedControl {
                        SegmentedItem("紧凑 28/32"),
                        SegmentedItem("标准 36/44"),
                        SegmentedItem("宽松 44/54")
                    }
                    .selected_index(1)
                    .on_change([density_idx, custom_status](int idx) mutable {
                        density_idx.set(idx);
                        custom_status.set("输出：已动态调整行高 / 表头高度");
                    })
                }
                .align_items(AlignItems::Center)
                .spacing(12.0f),
                HStack {
                    Button("切换列名与图标")
                        .on_click([rename_tick, custom_status]() mutable {
                            rename_tick.set(rename_tick.get() + 1);
                            custom_status.set("输出：已动态更新列标题与列图标");
                        }),
                    Checkbox("动态插入 GPU 列").bind_two_way(extra_col_on)
                }
                .align_items(AlignItems::Center)
                .spacing(12.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(TreeDataGrid()
    .columns({
        DataGridColumn("服务名称", 190.0f).icon(fluent_icons::kSearch).icon_tint(Color{0.42f, 0.72f, 1.0f, 1.0f}),
        DataGridColumn("状态", 115.0f).icon(fluent_icons::kEye),
        DataGridColumn("CPU", 86.0f).numeric(true),
        DataGridColumn("更新周期", 0.0f).icon(fluent_icons::kCalendar)
    })
    .tree_rows(custom_tree_rows)
    .row_height(36.0f)
    .header_height(44.0f)
    .header_background(Color{0.10f, 0.22f, 0.38f, 0.92f})
    .header_text_color(Color{0.88f, 0.95f, 1.0f, 1.0f})
    .header_font_size(13.5f)
    .header_font_weight(FontWeight::SemiBold)
    .header_font_family("Segoe UI")
    .height(235.0f);

// 运行时动态修改表头：
// grid.set_column_title(0, "核心进程");
// grid.set_column_icon(1, fluent_icons::kCalendar, Color{...});
// grid.insert_column(4, DataGridColumn("GPU", 82.0f).icon(fluent_icons::kSearch));
// grid.set_header_height(54.0f);)ktui"
        },

        ControlExample {
            .title = "5,000 行高性能排序与多选数据表格",
            .content = DataGrid(kCols, kRows)
                .row_height(34.0f)
                .height(320.0f)
                .on_row_selected([&app, dg_status](size_t orig_idx) {
                    const std::string info = "已选中原始行 #" + std::to_string(orig_idx + 1) +
                                             " (" + kRows[orig_idx][1] + " | " + kRows[orig_idx][3] + " ms)";
                    app.datagrid_status.set(info);
                    dg_status->set("输出：" + info);
                })
                .bind(&RenderDataGrid::set_cell_overflow, dg_overflow)
                .bind(&RenderDataGrid::set_tabular_nums, dg_tabular),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .bind(&RenderTextBlock::set_text, dg_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                SegmentedControl {
                    SegmentedItem("省略号 (...)"),
                    SegmentedItem("直接裁剪")
                }
                .selected_index(0)
                .on_change([dg_overflow](int idx) {
                    dg_overflow->set(idx == 0 ? DataGridCellOverflow::Ellipsis : DataGridCellOverflow::Clip);
                }),
                Checkbox("等宽数字").bind_two_way(dg_tabular)
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"ktui(std::vector<DataGridColumn> cols = {
    DataGridColumn("ID", 72.0f).sortable(true).numeric(true),
    DataGridColumn("模块名称", 180.0f).sortable(true),
    DataGridColumn("渲染后端", 145.0f).sortable(true),
    DataGridColumn("耗时 (ms)", 100.0f).sortable(true).numeric(true),
    DataGridColumn("状态", 0.0f).sortable(true)
};

DataGrid(cols, rows) // rows 包含 5000 条模拟性能记录
    .row_height(34.0f)
    .height(320.0f)
    .on_row_selected([&app, dg_status](size_t orig_idx) {
        const std::string info = "已选中原始行 #" + std::to_string(orig_idx + 1) +
                                 " (" + rows[orig_idx][1] + " | " + rows[orig_idx][3] + " ms)";
        app.datagrid_status.set(info);
        dg_status->set("输出：" + info);
    })
    .bind(&RenderDataGrid::set_cell_overflow, dg_overflow)
    .bind(&RenderDataGrid::set_tabular_nums, dg_tabular))ktui"
        },

        ControlExample {
            .title = "等宽数值统计明细表 (tabular_nums + 越界回弹)",
            .content = DataGrid(kMetricCols, kMetricRows)
                .row_height(32.0f)
                .height(210.0f)
                .tabular_nums(true)
                .rubber_band(true)
                .on_row_selected([metric_status](size_t orig_idx) {
                    metric_status->set("输出：" + kMetricRows[orig_idx][0] +
                                       " - P50 " + kMetricRows[orig_idx][2] +
                                       " ms / P99 " + kMetricRows[orig_idx][3] + " ms");
                })
                .bind(&RenderDataGrid::set_tabular_nums, metric_tabular)
                .bind(&RenderDataGrid::set_rubber_band_enabled, metric_rubber),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, metric_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Checkbox("等宽数字 (tabular_nums)").bind_two_way(metric_tabular),
                Checkbox("越界回弹").bind_two_way(metric_rubber)
            }
            .align_items(AlignItems::Center)
            .spacing(14.0f),
            .stacked_layout = true,
            .source_code = R"ktui(std::vector<DataGridColumn> metric_cols = {
    DataGridColumn("指标项", 170.0f).sortable(true),
    DataGridColumn("采样数", 96.0f).sortable(true).numeric(true),
    DataGridColumn("P50 (ms)", 96.0f).sortable(true).numeric(true),
    DataGridColumn("P99 (ms)", 96.0f).sortable(true).numeric(true),
    DataGridColumn("说明", 0.0f).sortable(false)
};
std::vector<std::vector<std::string>> metric_rows = {
    {"16x16 瓦片分箱",   "1024", "0.08", "0.14", "多线程并行分箱，零锁竞争"},
    {"SDF 圆角矩形光栅", "4096", "0.19", "0.31", "欧氏精确圆角与四边抗锯齿"},
    {"字形图集按需合成", "2048", "0.11", "0.22", "线性空间伽马校正与亚像素对齐"},
    {"高斯阴影 & 模糊",  "512",  "0.26", "0.42", "解析高斯内阴影与双边背景模糊"},
    {"脏区局部回写提交", "128",  "0.05", "0.09", "仅合成受影响瓦片，静止零功耗"}
};

DataGrid(metric_cols, metric_rows)
    .row_height(32.0f)
    .height(210.0f)
    .tabular_nums(true)
    .rubber_band(true)
    .on_row_selected([metric_status](size_t orig_idx) {
        metric_status->set("输出：" + metric_rows[orig_idx][0] +
                           " - P50 " + metric_rows[orig_idx][2] +
                           " ms / P99 " + metric_rows[orig_idx][3] + " ms");
    })
    .bind(&RenderDataGrid::set_tabular_nums, metric_tabular)
    .bind(&RenderDataGrid::set_rubber_band_enabled, metric_rubber))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
