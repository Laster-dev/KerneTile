#pragma once

#include "box_data.hpp"
#include "box_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>

namespace ktui {

// 万能装饰与尺寸修饰渲染盒 (RenderDecoratedBox)
class RenderDecoratedBox : public RenderBox, public StyleHost {
public:
    RenderDecoratedBox() noexcept = default;
    ~RenderDecoratedBox() override = default;

    // StyleHost 接口
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    // 样式注入接口
    void set_style(std::unique_ptr<IBoxStyle> style) {
        if (style) {
            m_style = std::move(style);
            m_style->set_tactile_press(m_tactile_enabled, m_tactile_press_scale, m_tactile_tilt_shift);
        } else {
            m_style.reset();
        }
        mark_needs_paint();
    }
    void reset_style() { set_style(nullptr); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(float w, float h, Color bg, Color border, float border_w, float radius, EdgeInsets pad, bool clip = true);

    void set_layout_bounds(float min_w, float max_w, float min_h, float max_h,
                           std::optional<Alignment> alignment = std::nullopt);

    void set_child_box(std::shared_ptr<RenderBox> child);
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child_box; }

    void perform_layout() override;

    void set_theme_card(bool v) {
        if (m_data.theme_card != v) { m_data.theme_card = v; mark_needs_paint(); }
    }

    void set_directional_rim(bool enabled, Vec2 light_dir = Vec2{-0.18f, -0.98f},
                             float intensity = 1.0f, float inner_glow = 0.35f) {
        if (m_data.directional_rim != enabled || m_data.rim_light_dir != light_dir ||
            m_data.rim_intensity != intensity || m_data.rim_inner_glow != inner_glow) {
            m_data.directional_rim = enabled;
            m_data.rim_light_dir = light_dir;
            m_data.rim_intensity = intensity;
            m_data.rim_inner_glow = inner_glow;
            mark_needs_paint();
        }
    }

    void set_acrylic_grain(bool enabled, float grain_amount = 0.028f, float grain_scale = 1.0f) {
        if (m_data.acrylic_grain != enabled || m_data.grain_amount != grain_amount || m_data.grain_scale != grain_scale) {
            m_data.acrylic_grain = enabled;
            m_data.grain_amount = grain_amount;
            m_data.grain_scale = grain_scale;
            mark_needs_paint();
        }
    }

    void set_inset_shadow(bool enabled, float blur = 6.0f, float spread = 0.0f,
                          Vec2 offset = Vec2{0.0f, 2.0f}, Color color = Color::transparent()) {
        if (m_data.inset_shadow != enabled || m_data.inset_blur != blur || m_data.inset_spread != spread ||
            m_data.inset_offset != offset || m_data.inset_color != color) {
            m_data.inset_shadow = enabled;
            m_data.inset_blur = blur;
            m_data.inset_spread = spread;
            m_data.inset_offset = offset;
            m_data.inset_color = color;
            mark_needs_paint();
        }
    }

    void set_tactile_press(bool enabled, float press_scale = 0.968f, float tilt_shift = 3.5f);
    [[nodiscard]] bool tactile_press_enabled() const noexcept { return m_tactile_enabled; }

    void set_pointer_reveal(bool enabled);
    [[nodiscard]] bool pointer_reveal_enabled() const noexcept { return m_data.pointer_reveal; }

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
    void set_background_color(Color bg) { if (m_data.background_color != bg) { m_data.background_color = bg; mark_needs_paint(); } }
    void set_border_color(Color c) { if (m_data.border_color != c) { m_data.border_color = c; mark_needs_paint(); } }
    void set_border_width(float bw) { if (m_data.border_width != bw) { m_data.border_width = bw; mark_needs_paint(); } }
    void set_corner_radius(float r) { if (m_data.corner_radius != r) { m_data.corner_radius = r; mark_needs_paint(); } }
    void set_corner_radii(std::optional<std::array<float, 4>> radii) {
        if (m_data.corner_radii != radii) {
            m_data.corner_radii = radii;
            mark_needs_paint();
        }
    }
    void set_draw_bottom_border(bool draw) {
        if (m_data.draw_bottom_border != draw) {
            m_data.draw_bottom_border = draw;
            mark_needs_paint();
        }
    }
    void set_padding(EdgeInsets pad) { if (!(m_padding == pad)) { m_padding = pad; mark_needs_layout(); } }
    void set_clip_content(bool clip) { if (m_data.clip_content != clip) { m_data.clip_content = clip; mark_needs_paint(); } }
    void set_alignment(std::optional<Alignment> a) { if (m_alignment != a) { m_alignment = a; mark_needs_layout(); } }

private:
    IBoxStyle& active_style() const;
    void setup_tactile_handlers();

    float m_width{-1.0f};
    float m_height{-1.0f};
    float m_min_width{-1.0f};
    float m_max_width{-1.0f};
    float m_min_height{-1.0f};
    float m_max_height{-1.0f};
    std::optional<Alignment> m_alignment{std::nullopt};
    EdgeInsets m_padding{EdgeInsets::zero()};

    BoxData m_data;
    BoxInteractiveState m_state;

    bool m_tactile_enabled{false};
    float m_tactile_press_scale{0.968f};
    float m_tactile_tilt_shift{3.5f};

    TapGestureRecognizer m_tactile_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_tactile_handlers_ready{false};
    bool m_concentric_inner{false};
    float m_concentric_min_radius{2.0f};
    std::function<void()> m_on_click{nullptr};
    std::shared_ptr<RenderBox> m_child_box{nullptr};

    mutable std::unique_ptr<IBoxStyle> m_style;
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
    bool pointer_reveal{false};
    std::function<void()> on_click{nullptr};
    std::optional<std::array<float, 4>> corner_radii{std::nullopt};
    bool draw_bottom_border{true};
    WidgetPtr child{nullptr};
    std::function<std::unique_ptr<IBoxStyle>()> style_factory{nullptr};
    uintptr_t style_tag{0};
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

    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.background_color, background_color, Color) ///< 背景填充颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.background_color, background, Color) ///< 背景填充颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.border_color, border_color, Color) ///< 边框颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.border_width, border_width, float) ///< 边框描边宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.corner_radius, corner_radius, float) ///< 统一圆角半径（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.theme_card, theme_card, bool) ///< 是否一键应用 Fluent 2 自适应深浅色卡片材质
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.directional_rim, directional_rim, bool) ///< 是否开启光源方向性高光边框
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.rim_light_dir, rim_light_dir, Vec2) ///< 方向性高光光源入射角度
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.rim_intensity, rim_intensity, float) ///< 方向性高光边框亮度系数
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.rim_inner_glow, rim_inner_glow, float) ///< 方向性高光边框内发光强度
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.acrylic_grain, acrylic_grain, bool) ///< 是否启用亚克力微颗粒噪点质感
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.grain_amount, grain_amount, float) ///< 亚克力微颗粒噪点强度
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.grain_scale, grain_scale, float) ///< 亚克力微颗粒纹理缩放比例
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow, inset_shadow, bool) ///< 是否启用凹槽内阴影质感
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_blur, inset_shadow_blur, float) ///< 凹槽内阴影模糊半径
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_spread, inset_shadow_spread, float) ///< 凹槽内阴影扩散范围
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_offset, inset_shadow_offset, Vec2) ///< 凹槽内阴影偏移量
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.inset_shadow_color, inset_shadow_color, Color) ///< 凹槽内阴影颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.tactile_press, tactile_press, bool) ///< 是否启用触感按压弹簧缩放与倾斜微动效
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.tactile_press_scale, tactile_press_scale, float) ///< 按压瞬间缩放比例
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.tactile_tilt_shift, tactile_tilt_shift, float) ///< 按压点偏移倾斜幅度
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.concentric_inner, concentric_inner, bool) ///< 是否启用同心内圆角计算
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.concentric_min_radius, concentric_min_radius, float) ///< 同心内圆角最小半径下限
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.clip_content, clip_content, bool) ///< 是否按圆角边界裁剪超出容器的子内容
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.min_width, min_width, float) ///< 最小宽度约束（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.max_width, max_width, float) ///< 最大宽度约束（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.min_height, min_height, float) ///< 最小高度约束（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.max_height, max_height, float) ///< 最大高度约束（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.alignment, alignment, std::optional<Alignment>) ///< 内部子内容对齐方式
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.alignment, align, std::optional<Alignment>) ///< 交叉轴对齐方式（align_items 的简写）
    KTUI_FLUENT_PROP(Box, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.pointer_reveal, pointer_reveal, bool) ///< 是否启用鼠标移动光晕跟随效果（Pointer Reveal）
    KTUI_FLUENT_PROP(Box, m_props.on_click, on_click, std::function<void()>) ///< 点击或键盘激活（Space/Enter）时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.corner_radii, corner_radii, std::optional<std::array<float, 4>>) ///< 四角独立圆角半径（左上、右上、右下、左下）
    KTUI_FLUENT_PROP_NOEXCEPT(Box, m_props.draw_bottom_border, draw_bottom_border, bool) ///< 是否绘制底部分割边框

    Box& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Box&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }
    Box& border(Color c, float w = 1.0f) & noexcept { m_props.border_color = c; m_props.border_width = w; return *this; } ///< 同时设置边框颜色与描边宽度
    Box&& border(Color c, float w = 1.0f) && noexcept { m_props.border_color = c; m_props.border_width = w; return std::move(*this); }

    Box& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; } ///< 设置内边距（支持单值、双值及四边）
    Box&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    Box& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; } ///< 设置内边距（支持单值、双值及四边）
    Box&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    Box& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; } ///< 设置内边距（支持单值、双值及四边）
    Box&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }
    Box& padding(float t, float r, float b, float l) & noexcept { m_props.padding = EdgeInsets(t, r, b, l); return *this; } ///< 设置内边距（支持单值、双值及四边）
    Box&& padding(float t, float r, float b, float l) && noexcept { m_props.padding = EdgeInsets(t, r, b, l); return std::move(*this); }

    // 控件级样式覆盖
    template<typename StyleT>
    Box& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        static_assert(std::is_base_of_v<IBoxStyle, StyleT>, "StyleT must derive from IBoxStyle");
        m_props.style_factory = []() -> std::unique_ptr<IBoxStyle> { return std::make_unique<StyleT>(); };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }
    template<typename StyleT>
    Box&& style() && { style<StyleT>(); return std::move(*this); }

    template<typename StyleT, typename = std::enable_if_t<std::is_base_of_v<IBoxStyle, std::decay_t<StyleT>>>>
    Box& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared]() -> std::unique_ptr<IBoxStyle> { return shared->clone(); };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template<typename StyleT, typename = std::enable_if_t<std::is_base_of_v<IBoxStyle, std::decay_t<StyleT>>>>
    Box&& style(StyleT&& proto) && { style(std::forward<StyleT>(proto)); return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }
    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return seq.fetch_add(1, std::memory_order_relaxed) | (uintptr_t{1} << (sizeof(uintptr_t) * 8 - 1));
    }

    BoxProps m_props;
};

class BoxWidget : public Widget {
public:
    explicit BoxWidget(const BoxProps& desc) : m_desc(desc) {}
    explicit BoxWidget(BoxProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~BoxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderDecoratedBox>();
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) {
            m_desc.child->set_render_node(cb);
        }
        node->set_child_box(std::move(cb));
        apply_props(node);
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto dec_box = std::static_pointer_cast<RenderDecoratedBox>(node)) {
            reconcile_single_child(
                m_desc.child, *dec_box,
                [](const RenderDecoratedBox& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderDecoratedBox& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
            apply_props(dec_box);
            if (m_desc.style_tag != m_applied_style_tag) {
                dec_box->set_style(m_desc.style_factory ? m_desc.style_factory() : nullptr);
                m_applied_style_tag = m_desc.style_tag;
            }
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
    uintptr_t m_applied_style_tag{0};
};

KTUI_NOINLINE inline Box::operator WidgetPtr() const& {
    return finalize_widget(make_widget<BoxWidget>(m_props));
}
KTUI_NOINLINE inline Box::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<BoxWidget>(std::move(m_props)));
}
} // namespace ktui
