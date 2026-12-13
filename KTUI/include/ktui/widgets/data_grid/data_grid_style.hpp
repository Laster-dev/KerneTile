#pragma once

#include "data_grid_data.hpp"
#include <ktui/pal/font_resolver.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>
#include <ktui/widgets/scroll/scrollbar.hpp>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace ktui {

class PaintContext;
class ScrollableController;
class WinUIScrollBar;
struct BoxConstraints;

// DataGrid 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedDataGridStyle {
    Color background{Color::transparent()};
    Color surface{Color::transparent()};
    Color border{Color::transparent()};
    Color text_primary{Color::white()};
    Color text_secondary{Color::white()};
    Color accent{Color::transparent()};
    Color hover_overlay{Color::transparent()};
    Color active_overlay{Color::transparent()};
    Color focus_ring{Color::transparent()};
    float corner_radius{4.0f};
    float font_size{13.0f};
    EdgeInsets padding{EdgeInsets(4.0f, 8.0f)};
};

// DataGrid 主题样式解析器 (Style Layer)
class DataGridStyleResolver {
public:
    [[nodiscard]] static ResolvedDataGridStyle resolve(const Theme& theme) noexcept;
};

// DataGrid 视觉样式配置 (Style Layer)
struct DataGridStyleConfig {
    float row_height{34.0f};
    float header_height{0.0f}; ///< 0.0f 表示使用样式默认表头高度
    float width{0.0f};
    float height{320.0f};
    DataGridCellOverflow cell_overflow{DataGridCellOverflow::Ellipsis};
    bool edge_feather{true};
    float feather_size{20.0f};
    ScrollBarLayoutMode scrollbar_mode{ScrollBarLayoutMode::Overlay};
    bool tabular_nums{false};
    bool show_border{true};
    std::optional<Color> header_background{};
    std::optional<Color> header_text_color{};
    float header_font_size{0.0f};
    std::optional<FontWeight> header_font_weight{};
    std::string header_font_family{};
};

// DataGrid 绘制期状态快照 (由逻辑层构造并传给样式层)
struct DataGridPaintState {
    const std::vector<DataGridColumn>& columns;
    const std::vector<std::vector<std::string>>& rows;
    const std::vector<size_t>& order;
    const std::vector<size_t>& vis_cols;
    const std::vector<float>& col_widths;
    const std::vector<bool>& selected_mask;
    size_t selected_count{0};
    int primary_vis_row{-1};
    int sort_col{-1};
    DataGridSortDirection sort_dir{DataGridSortDirection::None};
    DataGridInteractiveState interactive{};
    Rect body_rect{};
    ScrollableController* scroll{nullptr};
    size_t* out_visible_count{nullptr};
    const std::vector<DataGridRowVisual>* row_visuals{nullptr};
    const std::vector<float>* row_tops{nullptr};
    float total_content_height{0.0f};
    bool expand_anim_active{false};
    bool has_summary_header{false};
    float scroll_x{0.0f};
    float max_scroll_x{0.0f};
    float total_content_width{0.0f};
    WinUIScrollBar* hscrollbar{nullptr};
    float reserved_right{0.0f};
    float reserved_bottom{0.0f};
};

// 可插拔 DataGrid 样式接口 (Style Layer)
class IDataGridStyle {
public:
    virtual ~IDataGridStyle() = default;

    [[nodiscard]] virtual float header_height() const noexcept { return 36.0f; }
    [[nodiscard]] virtual float header_height_for(bool has_summary) const noexcept {
        return has_summary ? 54.0f : header_height();
    }
    [[nodiscard]] float effective_header_height(const DataGridStyleConfig& config, bool has_summary) const noexcept {
        return (config.header_height > 0.0f) ? std::max(20.0f, config.header_height) : header_height_for(has_summary);
    }

    [[nodiscard]] virtual Vec2 measure(const DataGridStyleConfig& config,
                                       const BoxConstraints& constraints) const noexcept = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const DataGridStyleConfig& config,
                       const DataGridPaintState& state,
                       const Theme& theme,
                       StyleHost& host) = 0;

    virtual void on_selection_changed(StyleHost& host) { (void)host; }
    virtual void reset_selection_anim() noexcept {}
};

// 默认内置 Fluent 2 / WinUI 3 样式实现
class FluentDataGridStyle : public IDataGridStyle {
public:
    [[nodiscard]] float header_height() const noexcept override { return 36.0f; }

    [[nodiscard]] Vec2 measure(const DataGridStyleConfig& config,
                               const BoxConstraints& constraints) const noexcept override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const DataGridStyleConfig& config,
               const DataGridPaintState& state,
               const Theme& theme,
               StyleHost& host) override;

    void on_selection_changed(StyleHost& host) override;
    void reset_selection_anim() noexcept override;

    // UTF-8 安全省略号截断 (列宽不足时将超出部分替换为 "...")
    static std::string truncate_with_ellipsis(const std::string& text, float max_w, float font_size);

private:
    float m_sel_anim_y{0.0f};
    bool m_sel_anim_init{false};
    bool m_has_sel_time{false};
    std::chrono::steady_clock::time_point m_last_sel_time{};
};

} // namespace ktui
