#pragma once

#include "tree_view_data.hpp"
#include <ktui/core/fn.hpp>
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace ktui {

class RenderCheckbox;
class ScrollableController;

// TreeView 通用样式配置 (Style Layer)
struct TreeViewStyleConfig {
    float width{0.0f};
    float height{0.0f};
    float row_height{0.0f};    ///< 0.0f 表示使用样式默认行高
    float header_height{0.0f}; ///< 0.0f 表示使用样式默认表头高度
    bool edge_feather{true};
    float feather_size{20.0f};
    std::optional<Color> header_background{};
    std::optional<Color> header_text_color{};
    float header_font_size{0.0f};
    std::optional<FontWeight> header_font_weight{};
    std::string header_font_family{};
};

struct ResolvedTreeViewStyle {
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

class TreeViewStyleResolver {
public:
    [[nodiscard]] static ResolvedTreeViewStyle resolve(const Theme& theme) noexcept;
};

// TreeView 绘制快照参数（由 RenderTreeView 组装传给 ITreeViewStyle::paint）
struct TreeViewPaintState {
    const std::vector<TreeListColumn>* columns{nullptr};
    const std::vector<float>* col_widths{nullptr};
    const std::vector<TreeViewFlatRow>* rows{nullptr};
    TreeViewSelectionMode selection_mode{TreeViewSelectionMode::Single};
    const std::string* selected_id{nullptr};
    TreeViewInteractiveState interactive{};
    Rect body_rect{};
    float total_rows_height{0.0f};
    bool expand_anim_active{false};
    bool expand_anim_changed{false};
    ScrollableController* scroll{nullptr};
    Fn<RenderCheckbox*(const std::string&)> find_checkbox{nullptr};
};

// ==============================================================================
// ITreeViewStyle — 可插拔树形视图样式抽象接口
// 掌管：行高/表头高/缩进度量、面板底色边框、表头列分隔、平滑选中条动画、折叠箭头与行绘制
// ==============================================================================
class ITreeViewStyle {
public:
    virtual ~ITreeViewStyle() = default;

    [[nodiscard]] virtual float row_height() const noexcept { return 34.0f; }
    [[nodiscard]] virtual float header_height(bool has_columns) const noexcept { return has_columns ? 32.0f : 0.0f; }
    [[nodiscard]] virtual float indent_width() const noexcept { return 20.0f; }
    [[nodiscard]] float effective_row_height(const TreeViewStyleConfig& cfg) const noexcept {
        return (cfg.row_height > 0.0f) ? std::max(24.0f, cfg.row_height) : row_height();
    }
    [[nodiscard]] float effective_header_height(const TreeViewStyleConfig& cfg, bool has_columns) const noexcept {
        if (!has_columns) return 0.0f;
        return (cfg.header_height > 0.0f) ? std::max(20.0f, cfg.header_height) : header_height(true);
    }

    [[nodiscard]] virtual Vec2 measure(const TreeViewStyleConfig& cfg,
                                       float total_rows_h,
                                       bool has_columns,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void paint(PaintContext& ctx,
                       const Rect& bounds,
                       const TreeViewPaintState& ps,
                       const TreeViewStyleConfig& cfg,
                       const Theme& theme,
                       StyleHost& host) = 0;

    virtual void on_selection_changed(StyleHost& host) { host.request_paint(); }
};

// ==============================================================================
// FluentTreeViewStyle — 框架内置默认 WinUI 3 / Fluent 2 树形视图样式
// ==============================================================================
class FluentTreeViewStyle : public ITreeViewStyle {
public:
    FluentTreeViewStyle() = default;
    ~FluentTreeViewStyle() override = default;

    [[nodiscard]] Vec2 measure(const TreeViewStyleConfig& cfg,
                               float total_rows_h,
                               bool has_columns,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void paint(PaintContext& ctx,
               const Rect& bounds,
               const TreeViewPaintState& ps,
               const TreeViewStyleConfig& cfg,
               const Theme& theme,
               StyleHost& host) override;

    void on_selection_changed(StyleHost& host) override;

private:
    float m_sel_anim_y{0.0f};
    bool m_sel_anim_init{false};
    bool m_has_sel_time{false};
    std::chrono::steady_clock::time_point m_last_sel_time{};
};

} // namespace ktui
