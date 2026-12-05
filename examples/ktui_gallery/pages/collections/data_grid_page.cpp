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
    auto dg_hairline = std::make_shared<Property<bool>>(true);
    auto dg_status   = std::make_shared<Property<std::string>>(
        app.datagrid_status.get().empty() ? "输出：点击表头排序或点击行查看选中索引（支持 Ctrl / Shift / 框选）"
                                          : "输出：" + app.datagrid_status.get());

    auto metric_tabular = std::make_shared<Property<bool>>(true);
    auto metric_rubber  = std::make_shared<Property<bool>>(true);
    auto metric_status  = std::make_shared<Property<std::string>>("输出：点击任意行查看性能指标明细");

    return app.make_scroll_page(VStack {
        page_header(app, "数据表格 (DataGrid)",
                    "WinUI 3 高性能虚拟化数据表格，支持 5,000+ 行视口虚拟化渲染、表头点击排序、拖拽调列宽与换列、多选框选、省略号/裁剪切换与等宽数字对齐。"),

        ControlExample {
            .title = "5,000 行高性能排序与多选数据表格",
            .content = DataGrid(kCols, kRows)
                .row_height(34.0f)
                .height(320.0f)
                .scroll_hairline(true)
                .on_row_selected([&app, dg_status](size_t orig_idx) {
                    const std::string info = "已选中原始行 #" + std::to_string(orig_idx + 1) +
                                             " (" + kRows[orig_idx][1] + " | " + kRows[orig_idx][3] + " ms)";
                    app.datagrid_status.set(info);
                    dg_status->set("输出：" + info);
                })
                .bind(&RenderDataGrid::set_cell_overflow, dg_overflow)
                .bind(&RenderDataGrid::set_tabular_nums, dg_tabular)
                .bind(dg_hairline, [](RenderDataGrid& n, bool on) { n.set_scroll_hairline(on); }),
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
                Checkbox("等宽数字").bind_two_way(dg_tabular),
                Checkbox("滚动细线").bind_two_way(dg_hairline)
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
    .scroll_hairline(true)
    .on_row_selected([&app, dg_status](size_t orig_idx) {
        const std::string info = "已选中原始行 #" + std::to_string(orig_idx + 1) +
                                 " (" + rows[orig_idx][1] + " | " + rows[orig_idx][3] + " ms)";
        app.datagrid_status.set(info);
        dg_status->set("输出：" + info);
    })
    .bind(&RenderDataGrid::set_cell_overflow, dg_overflow)
    .bind(&RenderDataGrid::set_tabular_nums, dg_tabular)
    .bind(dg_hairline, [](RenderDataGrid& n, bool on) { n.set_scroll_hairline(on); }))ktui"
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
