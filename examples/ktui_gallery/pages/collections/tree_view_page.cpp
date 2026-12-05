#include "../gallery_pages.hpp"
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

constexpr const char* kFolderSvg =
    "M3 6.75A2.75 2.75 0 0 1 5.75 4h3.58c.7 0 1.37.28 1.86.78l1.03 1.03c.2.2.48.31.76.31h5.27A2.75 2.75 0 0 1 21 8.87v8.38A2.75 2.75 0 0 1 18.25 20H5.75A2.75 2.75 0 0 1 3 17.25V6.75z";
constexpr const char* kFileSvg =
    "M6.75 3h6.5L19 8.75v10.5A1.75 1.75 0 0 1 17.25 21H6.75A1.75 1.75 0 0 1 5 19.25V4.75C5 3.78 5.78 3 6.75 3zm5.75 1.5v4.25h4.25L12.5 4.5z";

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

// ==================== TreeView ====================
WidgetPtr build_tree_view_page(GalleryApp& app) {
    std::vector<TreeViewNode> tree_list_nodes = {
        TreeViewNode("tl_engine", "KerneTile.Core")
            .svg_path(kFolderSvg)
            .is_expanded(true)
            .children({
                TreeViewNode("tl_bin", "tile_binner.cpp").svg_path(kFileSvg).sub_columns({"C++20", "18.4 KB", "0.12 ms"}),
                TreeViewNode("tl_sdf", "sdf_rasterizer.hlsl").svg_path(kFileSvg).sub_columns({"HLSL SM6", "11.2 KB", "0.28 ms"}),
                TreeViewNode("tl_atl", "dynamic_atlas.cpp").svg_path(kFileSvg).sub_columns({"C++20", "9.6 KB", "0.04 ms"})
            })
            .sub_columns({"模块", "39.2 KB", "0.44 ms"}),
        TreeViewNode("tl_ui", "KTUI.Widgets")
            .svg_path(kFolderSvg)
            .is_expanded(true)
            .children({
                TreeViewNode("tl_tv", "tree_view_logic.hpp").svg_path(kFileSvg).sub_columns({"Header", "22.1 KB", "120 FPS"}),
                TreeViewNode("tl_dg", "data_grid_logic.hpp").svg_path(kFileSvg).sub_columns({"Header", "19.8 KB", "120 FPS"})
            })
            .sub_columns({"模块", "41.9 KB", "120 FPS"})
    };

    std::vector<TreeViewNode> project_tree = {
        TreeViewNode("root_kt", "KerneTile").svg_path(kFolderSvg).is_expanded(true).children({
            TreeViewNode("src_ktui", "KTUI").svg_path(kFolderSvg).is_expanded(true).children({
                TreeViewNode("f_auto", "auto_suggest_box_logic.hpp").svg_path(kFileSvg),
                TreeViewNode("f_tree", "tree_view_logic.hpp").svg_path(kFileSvg),
                TreeViewNode("f_dg",   "data_grid_logic.hpp").svg_path(kFileSvg)
            }),
            TreeViewNode("src_hal", "HAL 后端").svg_path(kFolderSvg).is_expanded(false).children({
                TreeViewNode("hal_d3d12",  "d3d12_device.cpp").svg_path(kFileSvg),
                TreeViewNode("hal_vulkan", "ui_compute_vulkan.cpp").svg_path(kFileSvg),
                TreeViewNode("hal_cpu",    "cpu_rasterizer.cpp").svg_path(kFileSvg)
            }),
            TreeViewNode("f_cmake", "CMakeLists.txt").svg_path(kFileSvg)
        })
    };

    std::vector<TreeViewNode> feature_tree = {
        TreeViewNode("pkg_core", "渲染与合成核心").is_expanded(true).children({
            TreeViewNode("feat_tile", "16x16 瓦片分箱引擎").is_checked(true),
            TreeViewNode("feat_mica", "云母动态背景采样").is_checked(true),
            TreeViewNode("feat_hdr",  "广色域合成 (实验)").is_checked(false)
        }),
        TreeViewNode("pkg_platform", "跨平台目标").is_expanded(true).children({
            TreeViewNode("plat_win", "Windows 11 (Win32 + D3D12)").is_checked(true),
            TreeViewNode("plat_lin", "Linux (Wayland / X11)").is_checked(false),
            TreeViewNode("plat_web", "WebAssembly (WebGPU / Canvas)").is_checked(false)
        })
    };

    auto tl_status   = std::make_shared<Property<std::string>>("输出：当前节点 tile_binner.cpp (tl_bin)");
    auto tl_feather  = std::make_shared<Property<bool>>(true);
    auto tl_hairline = std::make_shared<Property<bool>>(false);

    auto single_status = std::make_shared<Property<std::string>>(
        app.tree_single_status.get().empty() ? "输出：点击节点切换选中并双向同步" : "输出：" + app.tree_single_status.get());
    auto single_rubber = std::make_shared<Property<bool>>(true);

    auto multi_status = std::make_shared<Property<std::string>>(
        app.tree_multi_status.get().empty() ? "输出：支持父子三态复选框级联联动" : "输出：" + app.tree_multi_status.get());

    return app.make_scroll_page(VStack {
        page_header(app, "树形视图 (TreeView)",
                    "WinUI 3 层级树形视图，内置平滑展开/折叠与箭头旋转动效、单选/多选父子三态复选联动，以及支持表头拖拽调列宽的多列 TreeListView 模式。"),

        ControlExample {
            .title = "多列树形表格 (TreeListView)",
            .content = TreeView(std::move(tree_list_nodes))
                .selection_mode(TreeViewSelectionMode::Single)
                .selected_id("tl_bin")
                .height(230.0f)
                .columns({
                    TreeListColumn("名称", 230.0f),
                    TreeListColumn("类型", 110.0f),
                    TreeListColumn("体积", 100.0f),
                    TreeListColumn("耗时 / 帧率", 0.0f)
                })
                .on_change([tl_status](const std::string& id, const std::string& label) {
                    tl_status->set("输出：当前节点 " + label + " (" + id + ")");
                })
                .bind(tl_feather, [](RenderTreeView& n, bool on) { n.set_edge_feather(on); })
                .bind(tl_hairline, [](RenderTreeView& n, bool on) { n.set_scroll_hairline(on); }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, tl_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Checkbox("边缘羽化").bind_two_way(tl_feather),
                Checkbox("滚动细线").bind_two_way(tl_hairline)
            }
            .align_items(AlignItems::Center)
            .spacing(14.0f),
            .stacked_layout = true,
            .source_code = R"ktui(TreeView {
    TreeViewNode("tl_engine", "KerneTile.Core")
        .svg_path(kFolderSvg)
        .is_expanded(true)
        .children({
            TreeViewNode("tl_bin", "tile_binner.cpp").svg_path(kFileSvg).sub_columns({"C++20", "18.4 KB", "0.12 ms"}),
            TreeViewNode("tl_sdf", "sdf_rasterizer.hlsl").svg_path(kFileSvg).sub_columns({"HLSL SM6", "11.2 KB", "0.28 ms"}),
            TreeViewNode("tl_atl", "dynamic_atlas.cpp").svg_path(kFileSvg).sub_columns({"C++20", "9.6 KB", "0.04 ms"})
        })
        .sub_columns({"模块", "39.2 KB", "0.44 ms"}),
    TreeViewNode("tl_ui", "KTUI.Widgets")
        .svg_path(kFolderSvg)
        .is_expanded(true)
        .children({
            TreeViewNode("tl_tv", "tree_view_logic.hpp").svg_path(kFileSvg).sub_columns({"Header", "22.1 KB", "120 FPS"}),
            TreeViewNode("tl_dg", "data_grid_logic.hpp").svg_path(kFileSvg).sub_columns({"Header", "19.8 KB", "120 FPS"})
        })
        .sub_columns({"模块", "41.9 KB", "120 FPS"})
}
.selection_mode(TreeViewSelectionMode::Single)
.selected_id("tl_bin")
.height(230.0f)
.columns({
    TreeListColumn("名称", 230.0f),
    TreeListColumn("类型", 110.0f),
    TreeListColumn("体积", 100.0f),
    TreeListColumn("耗时 / 帧率", 0.0f)
})
.on_change([tl_status](const std::string& id, const std::string& label) {
    tl_status->set("输出：当前节点 " + label + " (" + id + ")");
})
.bind(tl_feather, [](RenderTreeView& n, bool on) { n.set_edge_feather(on); })
.bind(tl_hairline, [](RenderTreeView& n, bool on) { n.set_scroll_hairline(on); }))ktui"
        },

        ControlExample {
            .title = "单选文件目录树 (SelectionMode::Single)",
            .content = TreeView(std::move(project_tree))
                .selection_mode(TreeViewSelectionMode::Single)
                .height(210.0f)
                .on_change([&app, single_status](const std::string& id, const std::string& label) {
                    const std::string info = "当前选中节点: " + label + " (" + id + ")";
                    app.tree_single_status.set(info);
                    single_status->set("输出：" + info);
                })
                .bind_two_way(app.tree_single_selected)
                .bind(&RenderTreeView::set_rubber_band_enabled, single_rubber),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, single_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("越界回弹").bind_two_way(single_rubber),
            .stacked_layout = true,
            .source_code = R"ktui(TreeView {
    TreeViewNode("root_kt", "KerneTile").svg_path(kFolderSvg).is_expanded(true).children({
        TreeViewNode("src_ktui", "KTUI").svg_path(kFolderSvg).is_expanded(true).children({
            TreeViewNode("f_auto", "auto_suggest_box_logic.hpp").svg_path(kFileSvg),
            TreeViewNode("f_tree", "tree_view_logic.hpp").svg_path(kFileSvg),
            TreeViewNode("f_dg",   "data_grid_logic.hpp").svg_path(kFileSvg)
        }),
        TreeViewNode("src_hal", "HAL 后端").svg_path(kFolderSvg).is_expanded(false).children({
            TreeViewNode("hal_d3d12",  "d3d12_device.cpp").svg_path(kFileSvg),
            TreeViewNode("hal_vulkan", "ui_compute_vulkan.cpp").svg_path(kFileSvg),
            TreeViewNode("hal_cpu",    "cpu_rasterizer.cpp").svg_path(kFileSvg)
        }),
        TreeViewNode("f_cmake", "CMakeLists.txt").svg_path(kFileSvg)
    })
}
.selection_mode(TreeViewSelectionMode::Single)
.height(210.0f)
.on_change([&app, single_status](const std::string& id, const std::string& label) {
    const std::string info = "当前选中节点: " + label + " (" + id + ")";
    app.tree_single_status.set(info);
    single_status->set("输出：" + info);
})
.bind_two_way(app.tree_single_selected)
.bind(&RenderTreeView::set_rubber_band_enabled, single_rubber))ktui"
        },

        ControlExample {
            .title = "多选三态勾选树 (SelectionMode::Multiple)",
            .content = TreeView(std::move(feature_tree))
                .selection_mode(TreeViewSelectionMode::Multiple)
                .height(210.0f)
                .on_checked_changed([&app, multi_status](const std::vector<std::string>& ids) {
                    const std::string info = "当前已勾选 " + std::to_string(ids.size()) + " 项";
                    app.tree_multi_status.set(info);
                    multi_status->set("输出：" + info);
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, multi_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(TreeView {
    TreeViewNode("pkg_core", "渲染与合成核心").is_expanded(true).children({
        TreeViewNode("feat_tile", "16x16 瓦片分箱引擎").is_checked(true),
        TreeViewNode("feat_mica", "云母动态背景采样").is_checked(true),
        TreeViewNode("feat_hdr",  "广色域合成 (实验)").is_checked(false)
    }),
    TreeViewNode("pkg_platform", "跨平台目标").is_expanded(true).children({
        TreeViewNode("plat_win", "Windows 11 (Win32 + D3D12)").is_checked(true),
        TreeViewNode("plat_lin", "Linux (Wayland / X11)").is_checked(false),
        TreeViewNode("plat_web", "WebAssembly (WebGPU / Canvas)").is_checked(false)
    })
}
.selection_mode(TreeViewSelectionMode::Multiple)
.height(210.0f)
.on_checked_changed([&app, multi_status](const std::vector<std::string>& ids) {
    const std::string info = "当前已勾选 " + std::to_string(ids.size()) + " 项";
    app.tree_multi_status.set(info);
    multi_status->set("输出：" + info);
}))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
