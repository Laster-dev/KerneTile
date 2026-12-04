#pragma once

#include "canvas_data.hpp"
#include "canvas_style.hpp"
#include <ktui/binding/binding.hpp>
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
};

// C++20 指定初始化器声明式画布控件 (Canvas)
struct Canvas : BindableMixin<Canvas, RenderCanvas> {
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

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;
};

class CanvasWidget : public Widget {
public:
    explicit CanvasWidget(const Canvas& desc) : m_desc(desc) {}
    explicit CanvasWidget(Canvas&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderCanvas>();
        apply(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto c = std::static_pointer_cast<RenderCanvas>(node)) {
            apply(c);
        }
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

    Canvas m_desc;
};

inline Canvas::operator WidgetPtr() const& { return make_widget<CanvasWidget>(*this); }
inline Canvas::operator WidgetPtr() && { return make_widget<CanvasWidget>(std::move(*this)); }

} // namespace ktui
