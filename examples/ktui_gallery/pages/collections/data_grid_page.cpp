#include "../gallery_pages.hpp"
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

    State<std::string> task_status{"输出：点击行首 > / v 箭头可展开或折叠子进程（双行汇总表头 + 热力图着色 + 效率模式图标）"};

    return app.make_scroll_page(VStack {
        page_header(app, "数据表格 (DataGrid / TreeDataGrid)",
                    "WinUI 3 高性能虚拟化数据表格，支持 5,000+ 行视口虚拟化渲染、Windows 11 任务管理器级双行汇总表头、热力图单元格着色、多列可展开进程树、表头排序、拖拽调列宽与换列。"),

        ControlExample {
            .title = "任务管理器多列树表 (TreeDataGrid：双行汇总表头 + 热力图 + 展开子进程)",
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
    }))ktui"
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
