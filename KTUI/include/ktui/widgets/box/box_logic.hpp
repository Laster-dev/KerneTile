#pragma once

#include "box_data.hpp"
#include "box_style.hpp"
#include <ktui/animation/tactile_press.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <algorithm>
#include <array>
#include <functional>
#include <optional>

namespace ktui {


// 万能装饰与尺寸修饰渲染盒 (RenderDecoratedBox)
class RenderDecoratedBox : public RenderBox {
public:
    RenderDecoratedBox() noexcept = default;
    ~RenderDecoratedBox() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(float w, float h, Color bg, Color border, float border_w, float radius, EdgeInsets pad, bool clip = true);

    void set_layout_bounds(float min_w, float max_w, float min_h, float max_h,
                           std::optional<Alignment> alignment = std::nullopt);

    void set_child_box(std::shared_ptr<RenderBox> child);

    void perform_layout() override;

    void set_theme_card(bool v) {
        if (m_theme_card != v) { m_theme_card = v; mark_needs_paint(); }
    }

    void set_directional_rim(bool enabled, Vec2 light_dir = Vec2{-0.18f, -0.98f},
                             float intensity = 1.0f, float inner_glow = 0.35f) {
        if (m_directional_rim != enabled || m_rim_light_dir != light_dir ||
            m_rim_intensity != intensity || m_rim_inner_glow != inner_glow) {
            m_directional_rim = enabled;
            m_rim_light_dir = light_dir;
            m_rim_intensity = intensity;
            m_rim_inner_glow = inner_glow;
            mark_needs_paint();
        }
    }

    void set_acrylic_grain(bool enabled, float grain_amount = 0.028f, float grain_scale = 1.0f) {
        if (m_acrylic_grain != enabled || m_grain_amount != grain_amount || m_grain_scale != grain_scale) {
            m_acrylic_grain = enabled;
            m_grain_amount = grain_amount;
            m_grain_scale = grain_scale;
            mark_needs_paint();
        }
    }

    void set_inset_shadow(bool enabled, float blur = 6.0f, float spread = 0.0f,
                          Vec2 offset = Vec2{0.0f, 2.0f}, Color color = Color::transparent()) {
        if (m_inset_shadow != enabled || m_inset_blur != blur || m_inset_spread != spread ||
            m_inset_offset != offset || m_inset_color != color) {
            m_inset_shadow = enabled;
            m_inset_blur = blur;
            m_inset_spread = spread;
            m_inset_offset = offset;
            m_inset_color = color;
            mark_needs_paint();
        }
    }

    void set_tactile_press(bool enabled, float press_scale = 0.968f, float tilt_shift = 3.5f);
    [[nodiscard]] bool tactile_press_enabled() const noexcept { return m_tactile_press.enabled(); }

    void set_pointer_reveal(bool enabled);
    [[nodiscard]] bool pointer_reveal_enabled() const noexcept { return m_pointer_reveal; }

    void set_on_click(std::function<void()> cb);

    void set_concentric_inner(bool enabled, float min_radius = 2.0f) noexcept {
        const float mr = std::max(0.0f, min_radius);
        if (m_concentric_inner != enabled || std::abs(m_concentric_min_radius - mr) > 0.01f) {
            m_concentric_inner = enabled;
            m_concentric_min_radius = mr;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool concentric_inner_enabled() const noexcept { return m_concentric_inner; }

    [[nodiscard]] float surface_corner_radius() const noexcept override {
        return resolve_effective_corner_radius();
    }

    [[nodiscard]] float resolve_effective_corner_radius() const noexcept;

    void paint(PaintContext& context) override;

    void set_width(float w) { if (m_width != w) { m_width = w; mark_needs_layout(); } }
    void set_height(float h) { if (m_height != h) { m_height = h; mark_needs_layout(); } }
    void set_background_color(Color bg) { if (m_background_color != bg) { m_background_color = bg; mark_needs_paint(); } }
    void set_border_color(Color c) { if (m_border_color != c) { m_border_color = c; mark_needs_paint(); } }
    void set_border_width(float bw) { if (m_border_width != bw) { m_border_width = bw; mark_needs_paint(); } }
    void set_corner_radius(float r) { if (m_corner_radius != r) { m_corner_radius = r; mark_needs_paint(); } }
    void set_corner_radii(std::optional<std::array<float, 4>> radii) {
        if (m_corner_radii != radii) {
            m_corner_radii = radii;
            mark_needs_paint();
        }
    }
    void set_draw_bottom_border(bool draw) {
        if (m_draw_bottom_border != draw) {
            m_draw_bottom_border = draw;
            mark_needs_paint();
        }
    }
    void set_padding(EdgeInsets pad) { if (!(m_padding == pad)) { m_padding = pad; mark_needs_layout(); } }
    void set_clip_content(bool clip) { if (m_clip_content != clip) { m_clip_content = clip; mark_needs_paint(); } }
    void set_alignment(std::optional<Alignment> a) { if (m_alignment != a) { m_alignment = a; mark_needs_layout(); } }

private:
    void setup_tactile_handlers();

    float m_width{-1.0f};
    float m_height{-1.0f};
    float m_min_width{-1.0f};
    float m_max_width{-1.0f};
    float m_min_height{-1.0f};
    float m_max_height{-1.0f};
    std::optional<Alignment> m_alignment{std::nullopt};
    Color m_background_color{Color::transparent()};
    Color m_border_color{Color::transparent()};
    float m_border_width{0.0f};
    float m_corner_radius{0.0f};
    std::optional<std::array<float, 4>> m_corner_radii{std::nullopt};
    bool m_draw_bottom_border{true};
    EdgeInsets m_padding{EdgeInsets::zero()};
    bool m_clip_content{true};
    bool m_theme_card{false};
    bool m_directional_rim{false};
    Vec2 m_rim_light_dir{-0.18f, -0.98f};
    float m_rim_intensity{1.0f};
    float m_rim_inner_glow{0.35f};
    bool m_acrylic_grain{false};
    float m_grain_amount{0.028f};
    float m_grain_scale{1.0f};
    bool m_inset_shadow{false};
    float m_inset_blur{6.0f};
    float m_inset_spread{0.0f};
    Vec2 m_inset_offset{0.0f, 2.0f};
    Color m_inset_color{Color::transparent()};
    TactilePressPhysics m_tactile_press;
    TapGestureRecognizer m_tactile_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_tactile_handlers_ready{false};
    bool m_concentric_inner{false};
    float m_concentric_min_radius{2.0f};
    bool m_pointer_reveal{false};
    bool m_is_hovered{false};
    PointF m_hover_pos{0.0f, 0.0f};
    SpringSolver m_hover_spring{0.0f, SpringConfig(260.0f, 34.0f)};
    bool m_has_hover_tick{false};
    std::chrono::steady_clock::time_point m_last_hover_tick{};
    std::function<void()> m_on_click{nullptr};
    std::shared_ptr<RenderBox> m_child_box{nullptr};
};

class BoxWidget;

struct BoxProps {
    float width{-1.0f};
    float height{-1.0f};
    Color background_color{Color::transparent()};
    Color border_color{Color::transparent()};
    float border_width{0.0f};
    float corner_radius{0.0f};
    EdgeInsets padding{EdgeInsets::zero()};
    bool theme_card{false};
    bool directional_rim{false};
    Vec2 rim_light_dir{-0.18f, -0.98f};
    float rim_intensity{1.0f};
    float rim_inner_glow{0.35f};
    bool acrylic_grain{false};
    float grain_amount{0.028f};
    float grain_scale{1.0f};
    bool inset_shadow{false};
    float inset_shadow_blur{6.0f};
    float inset_shadow_spread{0.0f};
    Vec2 inset_shadow_offset{0.0f, 2.0f};
    Color inset_shadow_color{Color::transparent()};
    bool tactile_press{false};
    float tactile_press_scale{0.968f};
    float tactile_tilt_shift{3.5f};
    bool concentric_inner{false};
    float concentric_min_radius{2.0f};
    bool clip_content{true};
    float min_width{-1.0f};
    float max_width{-1.0f};
    float min_height{-1.0f};
    float max_height{-1.0f};
    std::optional<Alignment> alignment{std::nullopt};
    WidgetPtr child{nullptr};
    bool pointer_reveal{false};
    std::function<void()> on_click{nullptr};
    std::optional<std::array<float, 4>> corner_radii{std::nullopt};
    bool draw_bottom_border{true};
};

// SwiftUI / Flutter 风格流式链式装饰盒容器 (Box)
// 支持 Box { child }.theme_card(true).padding(16) 或空盒 Box().size(12, 10).background(...)
class Box : public FluentMixin<Box, RenderDecoratedBox> {
public:
    Box() = default;
    explicit Box(WidgetPtr child) { m_props.child = std::move(child); }
    Box(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.background_color, background_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.background_color, background, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.border_color, border_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.border_width, border_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.corner_radius, corner_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.theme_card, theme_card, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.directional_rim, directional_rim, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.rim_light_dir, rim_light_dir, Vec2)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.rim_intensity, rim_intensity, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.rim_inner_glow, rim_inner_glow, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.acrylic_grain, acrylic_grain, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.grain_amount, grain_amount, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.grain_scale, grain_scale, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow, inset_shadow, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_blur, inset_shadow_blur, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_spread, inset_shadow_spread, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_offset, inset_shadow_offset, Vec2)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_color, inset_shadow_color, Color)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.tactile_press, tactile_press, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.tactile_press_scale, tactile_press_scale, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.tactile_tilt_shift, tactile_tilt_shift, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.concentric_inner, concentric_inner, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.concentric_min_radius, concentric_min_radius, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.clip_content, clip_content, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.min_width, min_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.max_width, max_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.min_height, min_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.max_height, max_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.alignment, alignment, std::optional<Alignment>)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.alignment, align, std::optional<Alignment>)
    KTUI_FLUENT_PROP(Box, m_props.child, child, WidgetPtr)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.pointer_reveal, pointer_reveal, bool)
    KTUI_FLUENT_PROP(Box, m_props.on_click, on_click, std::function<void()>)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.corner_radii, corner_radii, std::optional<std::array<float, 4>>)
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.draw_bottom_border, draw_bottom_border, bool)

    Box& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    Box&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }
    Box& border(Color c, float w = 1.0f) & noexcept { m_props.border_color = c; m_props.border_width = w; return *this; }
    Box&& border(Color c, float w = 1.0f) && noexcept { m_props.border_color = c; m_props.border_width = w; return std::move(*this); }

    Box& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; }
    Box&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    Box& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; }
    Box&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    Box& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; }
    Box&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }
    Box& padding(float t, float r, float b, float l) & noexcept { m_props.padding = EdgeInsets(t, r, b, l); return *this; }
    Box&& padding(float t, float r, float b, float l) && noexcept { m_props.padding = EdgeInsets(t, r, b, l); return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    BoxProps m_props;
};

class BoxWidget : public Widget {
public:
    explicit BoxWidget(const BoxProps& desc) : m_desc(desc) {}
    explicit BoxWidget(BoxProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~BoxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderDecoratedBox>();
        m_child_render_box = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && m_child_render_box) {
            m_desc.child->set_render_node(m_child_render_box);
        }
        node->set_child_box(m_child_render_box);
        apply_props(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto dec_box = std::static_pointer_cast<RenderDecoratedBox>(node)) {
            if (m_desc.child) {
                if (!m_child_render_box) {
                    m_child_render_box = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(m_child_render_box);
                    dec_box->set_child_box(m_child_render_box);
                } else {
                    m_desc.child->update_render_node(m_child_render_box);
                }
            } else if (m_child_render_box) {
                m_child_render_box = nullptr;
                dec_box->set_child_box(nullptr);
            }

            apply_props(dec_box);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const BoxProps& desc() const noexcept { return m_desc; }

private:
    void apply_props(const std::shared_ptr<RenderDecoratedBox>& dec_box) const {
        dec_box->set_properties(
            m_desc.width, m_desc.height, m_desc.background_color,
            m_desc.border_color, m_desc.border_width,
            m_desc.corner_radius, m_desc.padding, m_desc.clip_content);
        dec_box->set_layout_bounds(
            m_desc.min_width, m_desc.max_width,
            m_desc.min_height, m_desc.max_height,
            m_desc.alignment);
        dec_box->set_theme_card(m_desc.theme_card);
        dec_box->set_directional_rim(m_desc.directional_rim, m_desc.rim_light_dir,
                                     m_desc.rim_intensity, m_desc.rim_inner_glow);
        dec_box->set_acrylic_grain(m_desc.acrylic_grain, m_desc.grain_amount, m_desc.grain_scale);
        dec_box->set_inset_shadow(m_desc.inset_shadow, m_desc.inset_shadow_blur,
                                    m_desc.inset_shadow_spread, m_desc.inset_shadow_offset,
                                    m_desc.inset_shadow_color);
        dec_box->set_tactile_press(m_desc.tactile_press, m_desc.tactile_press_scale, m_desc.tactile_tilt_shift);
        dec_box->set_concentric_inner(m_desc.concentric_inner, m_desc.concentric_min_radius);
        dec_box->set_pointer_reveal(m_desc.pointer_reveal);
        dec_box->set_on_click(m_desc.on_click);
        dec_box->set_corner_radii(m_desc.corner_radii);
        dec_box->set_draw_bottom_border(m_desc.draw_bottom_border);
    }

    BoxProps m_desc;
    std::shared_ptr<RenderBox> m_child_render_box{nullptr};
};

KTUI_NOINLINE inline Box::operator WidgetPtr() const& {
    return finalize_widget(make_widget<BoxWidget>(m_props));
}
KTUI_NOINLINE inline Box::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<BoxWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
