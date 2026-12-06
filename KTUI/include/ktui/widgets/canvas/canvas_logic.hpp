#pragma once

#include "canvas_data.hpp"
#include "canvas_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/event/gesture_recognizer.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/widget.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

// ============================================================================
// 框架内置自由绘图画布渲染盒 (RenderCanvas)
// 提供可响应鼠标/触控事件的独立裁剪画布区域，供自定义图形、手绘板与实时可视化使用
// ============================================================================
class RenderCanvas : public RenderBox {
public:
    RenderCanvas() noexcept;
    ~RenderCanvas() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_data(const CanvasData& data);
    void set_revision(uint64_t rev) {
        if (m_data.revision != rev) {
            m_data.revision = rev;
            mark_needs_paint();
        }
    }
    void invalidate() { mark_needs_paint(); }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

private:
    void setup_handlers();

    CanvasData m_data;
    bool m_dragging{false};
    PanGestureRecognizer m_pan;
};

struct CanvasProps {
    float width{-1.0f};
    float height{240.0f};
    Color background_color{Color{0.0f, 0.0f, 0.0f, -1.0f}};
    Color border_color{Color{0.0f, 0.0f, 0.0f, -1.0f}};
    float border_width{1.0f};
    float corner_radius{8.0f};
    bool clip_content{true};
    bool auto_repaint_on_input{true};
    CursorShape cursor{CursorShape::Arrow};
    uint64_t revision{0};
    std::function<void(PaintContext&, Vec2)> on_paint{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_down{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_move{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_up{nullptr};
    std::function<void(const PointerEvent&, Vec2)> on_pointer_hover{nullptr};
    std::function<void()> on_pointer_exit{nullptr};
};

// SwiftUI / Flutter 风格流式链式画布控件 (Canvas)
class Canvas : public FluentMixin<Canvas, RenderCanvas> {
public:
    Canvas() = default;
    explicit Canvas(std::function<void(PaintContext&, Vec2)> on_paint) {
        m_props.on_paint = std::move(on_paint);
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.background_color, background_color, Color) ///< 背景填充颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.background_color, background, Color) ///< 背景填充颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.border_color, border_color, Color) ///< 边框颜色
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.border_width, border_width, float) ///< 边框描边宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.corner_radius, corner_radius, float) ///< 统一圆角半径（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.clip_content, clip_content, bool) ///< 是否按圆角边界裁剪超出容器的子内容
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.auto_repaint_on_input, auto_repaint_on_input, bool) ///< 指针输入变化时是否自动触发重绘
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.cursor, cursor, CursorShape) ///< 鼠标悬停时显示的光标形状
    KTUI_FLUENT_PROP_NOEXCEPT(Canvas, m_props.revision, revision, uint64_t) ///< 图像帧版本号（用于原地复用纹理图集槽位防频闪）
    KTUI_FLUENT_PROP(Canvas, m_props.on_paint, on_paint, std::function<void(PaintContext&, Vec2)>) ///< 画布重绘时执行的 2D 矢量绘制回调
    KTUI_FLUENT_PROP(Canvas, m_props.on_pointer_down, on_pointer_down, std::function<void(const PointerEvent&, Vec2)>) ///< 指针（鼠标/触控）按下时触发的回调
    KTUI_FLUENT_PROP(Canvas, m_props.on_pointer_move, on_pointer_move, std::function<void(const PointerEvent&, Vec2)>) ///< 指针在控件内移动时触发的回调
    KTUI_FLUENT_PROP(Canvas, m_props.on_pointer_up, on_pointer_up, std::function<void(const PointerEvent&, Vec2)>) ///< 指针释放时触发的回调
    KTUI_FLUENT_PROP(Canvas, m_props.on_pointer_hover, on_pointer_hover, std::function<void(const PointerEvent&, Vec2)>) ///< 指针在控件内悬停移动时触发的回调
    KTUI_FLUENT_PROP(Canvas, m_props.on_pointer_exit, on_pointer_exit, std::function<void()>) ///< 指针移出控件区域时触发的回调

    Canvas& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Canvas&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    CanvasProps m_props;
};

class CanvasWidget : public Widget {
public:
    explicit CanvasWidget(const CanvasProps& desc) : m_desc(desc) {}
    explicit CanvasWidget(CanvasProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderCanvas>();
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto c = std::static_pointer_cast<RenderCanvas>(node)) {
            apply(c);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderCanvas>& node) const {
        CanvasData d{};
        d.width = m_desc.width;
        d.height = m_desc.height;
        d.background_color = m_desc.background_color;
        d.border_color = m_desc.border_color;
        d.border_width = m_desc.border_width;
        d.corner_radius = m_desc.corner_radius;
        d.clip_content = m_desc.clip_content;
        d.auto_repaint_on_input = m_desc.auto_repaint_on_input;
        d.cursor = m_desc.cursor;
        d.revision = m_desc.revision;
        d.on_paint = m_desc.on_paint;
        d.on_pointer_down = m_desc.on_pointer_down;
        d.on_pointer_move = m_desc.on_pointer_move;
        d.on_pointer_up = m_desc.on_pointer_up;
        d.on_pointer_hover = m_desc.on_pointer_hover;
        d.on_pointer_exit = m_desc.on_pointer_exit;
        node->set_data(d);
    }

    CanvasProps m_desc;
};

inline Canvas::operator WidgetPtr() const& {
    return finalize_widget(make_widget<CanvasWidget>(m_props));
}
inline Canvas::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<CanvasWidget>(std::move(m_props)));
}

} // namespace ktui
