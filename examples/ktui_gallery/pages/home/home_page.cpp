#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

enum class TileIconKind : uint8_t {
    Input = 0,
    Layout,
    Text,
    Collections,
    Navigation,
    Dialogs,
    Status,
    Media,
    System
};

struct TileItem {
    const char* title;
    const char* desc;
    const char* route_id;
    TileIconKind icon;
    const char* badge{nullptr};
};

// WinUI 3 Gallery 风格顶部 Hero Banner（深浅色主题自适应 + 几何光晕装饰 + 快捷入口）
class RenderHomeHeroBanner : public RenderBox {
public:
    explicit RenderHomeHeroBanner(GalleryApp& app) : m_app(app) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_child == child) return;
        if (m_child) remove_child(m_child.get());
        m_child = std::move(child);
        if (m_child) append_child(m_child.get());
        mark_needs_layout();
    }

    void perform_layout() override {
        const bool narrow = m_constraints.has_bounded_width() && m_constraints.max_width < 560.0f;
        const EdgeInsets pad = narrow ? EdgeInsets(18.0f, 16.0f) : EdgeInsets(26.0f, 28.0f);
        float w = m_constraints.has_bounded_width() ? m_constraints.max_width : 760.0f;
        float h = 156.0f;
        if (m_child) {
            BoxConstraints inner = BoxConstraints::loose(Vec2{
                std::max(120.0f, w - pad.horizontal()),
                std::isfinite(m_constraints.max_height) ? std::max(0.0f, m_constraints.max_height - pad.vertical()) : 1e6f
            });
            m_child->layout(inner, true);
            m_child->set_offset(Vec2{pad.left, pad.top});
            h = std::max(narrow ? 140.0f : 168.0f, m_child->size().y + pad.vertical());
        }
        set_size(m_constraints.constrain(Vec2{w, h}));
    }

    void paint(PaintContext& ctx) override {
        const Theme& t = ThemeContext::current();
        const Rect r = bounds();
        const float radius = 10.0f;

        // 1. 主背景渐变（Fluent 2 深邃极光 / 浅色晴空质感）
        const Color bg_tl = t.is_dark
            ? Color{0.08f, 0.14f, 0.24f, 0.96f}
            : Color{0.89f, 0.94f, 1.00f, 0.96f};
        const Color bg_br = t.is_dark
            ? Color{0.11f, 0.11f, 0.17f, 0.96f}
            : Color{0.96f, 0.97f, 1.00f, 0.96f};
        ctx.draw_linear_gradient(r, bg_tl, bg_br,
                                 PointF{r.min_x, r.min_y}, PointF{r.max_x, r.max_y},
                                 radius);

        // 2. 右侧装饰性 Fluent 2 几何图形与柔和光斑（裁剪在圆角内）
        ctx.push_clip(r, radius);
        const float w = r.width();
        const float h = r.height();
        if (w > 460.0f) {
            const Color glow1 = t.is_dark
                ? Color{0.22f, 0.62f, 1.00f, 0.14f}
                : Color{0.00f, 0.47f, 0.84f, 0.10f};
            const Color glow2 = t.is_dark
                ? Color{0.48f, 0.36f, 1.00f, 0.12f}
                : Color{0.36f, 0.45f, 0.98f, 0.08f};
            const Color tile_fill = t.is_dark
                ? Color{1.0f, 1.0f, 1.0f, 0.055f}
                : Color{1.0f, 1.0f, 1.0f, 0.68f};
            const Color tile_border = t.is_dark
                ? Color{1.0f, 1.0f, 1.0f, 0.11f}
                : Color{0.0f, 0.37f, 0.72f, 0.14f};
            const Color accent_bar = t.is_dark
                ? Color{0.38f, 0.80f, 1.00f, 0.75f}
                : Color{0.00f, 0.37f, 0.72f, 0.68f};

            ctx.draw_rect(Rect::from_xywh(w - 240.0f, -40.0f, 220.0f, 220.0f), glow1, 110.0f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(w - 130.0f, h - 110.0f, 180.0f, 180.0f), glow2, 90.0f, 0.0f);

            // 模拟 WinUI 3 Gallery 右侧悬浮微缩控件卡片堆叠
            const float gx = w - 210.0f;
            const float gy = std::max(18.0f, (h - 116.0f) * 0.5f);
            // 后层卡片
            ctx.draw_rect(Rect::from_xywh(gx + 34.0f, gy, 146.0f, 64.0f), tile_fill, 8.0f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(gx + 34.0f, gy, 146.0f, 64.0f), tile_border, 8.0f, 1.0f);
            ctx.draw_rect(Rect::from_xywh(gx + 48.0f, gy + 16.0f, 44.0f, 8.0f), accent_bar, 4.0f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(gx + 48.0f, gy + 32.0f, 98.0f, 6.0f), tile_border, 3.0f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(gx + 48.0f, gy + 44.0f, 72.0f, 6.0f), tile_border, 3.0f, 0.0f);

            // 前层卡片（带开关与滑块微缩示意）
            const float fy = gy + 48.0f;
            ctx.draw_rect(Rect::from_xywh(gx, fy, 152.0f, 66.0f), tile_fill, 8.0f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(gx, fy, 152.0f, 66.0f), tile_border, 8.0f, 1.0f);
            // 微缩 ToggleSwitch
            ctx.draw_rect(Rect::from_xywh(gx + 14.0f, fy + 15.0f, 34.0f, 16.0f), accent_bar, 8.0f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(gx + 34.0f, fy + 18.0f, 10.0f, 10.0f),
                          t.is_dark ? Color{0.05f, 0.08f, 0.12f, 1.0f} : Color{1.0f, 1.0f, 1.0f, 1.0f}, 5.0f, 0.0f);
            // 微缩进度条
            ctx.draw_rect(Rect::from_xywh(gx + 14.0f, fy + 44.0f, 122.0f, 5.0f), tile_border, 2.5f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(gx + 14.0f, fy + 44.0f, 82.0f, 5.0f), accent_bar, 2.5f, 0.0f);
        }
        ctx.pop_clip();

        // 3. 精细描边
        const Color border_col = t.is_dark
            ? Color{1.0f, 1.0f, 1.0f, 0.10f}
            : Color{0.0f, 0.37f, 0.72f, 0.14f};
        ctx.draw_rect(r, border_col, radius, 1.0f);

        if (m_child) {
            PaintContext::OffsetScope scope(ctx, m_child->offset());
            m_child->paint(ctx);
        }
    }

private:
    GalleryApp& m_app;
    std::shared_ptr<RenderBox> m_child;
};

class HomeHeroBannerWidget : public Widget {
public:
    HomeHeroBannerWidget(GalleryApp& app, WidgetPtr child)
        : m_app(app), m_child(std::move(child)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderHomeHeroBanner>(m_app);
        m_child_box = m_child ? m_child->create_render_node() : nullptr;
        if (m_child && m_child_box) m_child->set_render_node(m_child_box);
        node->set_child_box(m_child_box);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto banner = std::static_pointer_cast<RenderHomeHeroBanner>(node)) {
            if (m_child && m_child_box) {
                m_child->update_render_node(m_child_box);
            }
        }
    }

private:
    GalleryApp& m_app;
    WidgetPtr m_child;
    std::shared_ptr<RenderBox> m_child_box;
};

// WinUI 3 Gallery 标志性控件瓷贴卡片（矢量图标盒 + 标题 + 可选 New 徽章 + 两行简介 + 悬停抬升 + 点击跳转）
class RenderGalleryTileCard : public RenderBox {
public:
    RenderGalleryTileCard(GalleryApp& app, TileItem item)
        : m_app(app), m_item(item) {
        cursor_shape = CursorShape::PointingHand;
        is_focusable = true;

        on_pointer_enter = [this](PointerEvent&) {
            m_hovered = true;
            mark_needs_paint();
        };
        on_pointer_exit = [this](PointerEvent&) {
            m_hovered = false;
            m_pressed = false;
            mark_needs_paint();
        };
        on_pointer_down = [this](PointerEvent& ev) {
            if (ev.button == PointerButton::Primary) {
                m_pressed = true;
                mark_needs_paint();
            }
        };
        on_pointer_up = [this](PointerEvent& ev) {
            if (m_pressed && ev.button == PointerButton::Primary) {
                const bool inside = bounds().contains(ev.local_position);
                m_pressed = false;
                mark_needs_paint();
                if (inside && m_item.route_id) {
                    const std::string target = m_item.route_id;
                    m_app.nav_selected.set(target);
                }
            }
        };
        on_pointer_cancel = [this](PointerEvent&) {
            m_pressed = false;
            m_hovered = false;
            mark_needs_paint();
        };
        on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
            if (ev.is_down() && (ev.logical_key == LogicalKey::enter || ev.logical_key == LogicalKey::space)) {
                if (m_item.route_id) {
                    const std::string target = m_item.route_id;
                    m_app.nav_selected.set(target);
                    return KeyEventResult::Handled;
                }
            }
            return KeyEventResult::Ignored;
        };
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    void perform_layout() override {
        float desired_w = 248.0f;
        if (m_constraints.has_bounded_width() && m_constraints.max_width < 260.0f) {
            desired_w = std::max(180.0f, m_constraints.max_width);
        }
        set_size(m_constraints.constrain(Vec2{desired_w, 86.0f}));
    }

    void paint(PaintContext& ctx) override {
        const Theme& t = ThemeContext::current();
        const Rect r = bounds();
        const float radius = 8.0f;

        Color bg, border;
        if (t.is_dark) {
            bg = m_pressed ? Color{1.0f, 1.0f, 1.0f, 0.035f}
               : (m_hovered ? Color{1.0f, 1.0f, 1.0f, 0.085f} : Color{1.0f, 1.0f, 1.0f, 0.048f});
            border = m_hovered ? Color{1.0f, 1.0f, 1.0f, 0.16f} : Color{1.0f, 1.0f, 1.0f, 0.075f};
        } else {
            bg = m_pressed ? Color{0.96f, 0.96f, 0.97f, 0.90f}
               : (m_hovered ? Color{1.0f, 1.0f, 1.0f, 0.96f} : Color{1.0f, 1.0f, 1.0f, 0.72f});
            border = m_hovered ? Color{0.0f, 0.0f, 0.0f, 0.13f} : Color{0.0f, 0.0f, 0.0f, 0.065f};
        }

        // 悬停轻阴影 + 卡片底板 + 边框
        if (m_hovered && !m_pressed) {
            ctx.draw_shadowed_box(r, bg, radius, 8.0f, 0.0f, Vec2{0.0f, 2.0f});
        } else {
            ctx.draw_rect(r, bg, radius, 0.0f);
        }
        ctx.draw_rect(r, border, radius, 1.0f);

        // 左侧 46x46 图标容器
        const Rect icon_box = Rect::from_xywh(14.0f, (r.height() - 46.0f) * 0.5f, 46.0f, 46.0f);
        Color accent = category_accent(m_item.icon, t.is_dark);
        Color icon_bg = accent;
        icon_bg.a = t.is_dark ? 0.15f : 0.11f;
        ctx.draw_rect(icon_box, icon_bg, 8.0f, 0.0f);
        paint_category_icon(ctx, icon_box, m_item.icon, accent);

        // 右侧文本区
        const float tx = 72.0f;
        const float avail_w = std::max(40.0f, r.width() - tx - 14.0f);
        const Color title_col = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.96f} : Color{0.08f, 0.09f, 0.11f, 0.96f};
        const Color desc_col  = t.is_dark ? Color{0.76f, 0.78f, 0.82f, 0.90f} : Color{0.35f, 0.38f, 0.43f, 0.94f};

        // 标题与可选 New 徽章
        float title_max_w = avail_w;
        if (m_item.badge && m_item.badge[0] != '\0') {
            const float bw = TextMeasure::measure_width(m_item.badge, 10.0f) + 12.0f;
            const Rect badge_r = Rect::from_xywh(r.width() - 12.0f - bw, 15.0f, bw, 18.0f);
            Color badge_bg = accent;
            badge_bg.a = t.is_dark ? 0.22f : 0.14f;
            ctx.draw_rect(badge_r, badge_bg, 9.0f, 0.0f);
            ctx.draw_text(m_item.badge, PointF{badge_r.min_x + 6.0f, badge_r.min_y + 2.5f},
                          10.0f, accent, FontWeight::SemiBold);
            title_max_w = std::max(40.0f, avail_w - bw - 6.0f);
        }

        ctx.push_clip(Rect::from_xywh(tx, 12.0f, title_max_w, 22.0f), 0.0f);
        ctx.draw_text(m_item.title, PointF{tx, 14.0f}, 13.5f, title_col, FontWeight::SemiBold);
        ctx.pop_clip();

        // 两行简介文本（简单按可用宽度换行截断）
        paint_two_line_desc(ctx, m_item.desc, tx, 38.0f, avail_w, 11.5f, desc_col);
    }

private:
    static Color category_accent(TileIconKind kind, bool is_dark) noexcept {
        switch (kind) {
            case TileIconKind::Input:       return is_dark ? Color{0.38f, 0.80f, 1.00f, 1.0f} : Color{0.00f, 0.37f, 0.72f, 1.0f};
            case TileIconKind::Layout:      return is_dark ? Color{0.58f, 0.66f, 1.00f, 1.0f} : Color{0.27f, 0.34f, 0.82f, 1.0f};
            case TileIconKind::Text:        return is_dark ? Color{0.32f, 0.86f, 0.76f, 1.0f} : Color{0.00f, 0.52f, 0.46f, 1.0f};
            case TileIconKind::Collections: return is_dark ? Color{0.96f, 0.73f, 0.34f, 1.0f} : Color{0.76f, 0.44f, 0.00f, 1.0f};
            case TileIconKind::Navigation:  return is_dark ? Color{0.74f, 0.56f, 1.00f, 1.0f} : Color{0.46f, 0.24f, 0.78f, 1.0f};
            case TileIconKind::Dialogs:     return is_dark ? Color{1.00f, 0.56f, 0.70f, 1.0f} : Color{0.78f, 0.16f, 0.38f, 1.0f};
            case TileIconKind::Status:      return is_dark ? Color{0.42f, 0.88f, 0.54f, 1.0f} : Color{0.08f, 0.54f, 0.24f, 1.0f};
            case TileIconKind::Media:       return is_dark ? Color{1.00f, 0.66f, 0.40f, 1.0f} : Color{0.80f, 0.33f, 0.05f, 1.0f};
            case TileIconKind::System:      return is_dark ? Color{0.62f, 0.78f, 0.94f, 1.0f} : Color{0.20f, 0.42f, 0.62f, 1.0f};
        }
        return Color{0.38f, 0.80f, 1.00f, 1.0f};
    }

    static void paint_category_icon(PaintContext& ctx, const Rect& b, TileIconKind kind, Color c) {
        const float cx = b.min_x + b.width() * 0.5f;
        const float cy = b.min_y + b.height() * 0.5f;
        switch (kind) {
            case TileIconKind::Input:
                // ToggleSwitch 胶囊图标
                ctx.draw_rect(Rect::from_xywh(cx - 11.0f, cy - 6.0f, 22.0f, 12.0f), c, 6.0f, 1.6f);
                ctx.draw_rect(Rect::from_xywh(cx + 1.0f, cy - 3.5f, 7.0f, 7.0f), c, 3.5f, 0.0f);
                break;
            case TileIconKind::Layout:
                // 双栏网格布局图标
                ctx.draw_rect(Rect::from_xywh(cx - 10.0f, cy - 9.0f, 8.5f, 18.0f), c, 2.0f, 1.5f);
                ctx.draw_rect(Rect::from_xywh(cx + 1.5f, cy - 9.0f, 8.5f, 8.0f), c, 2.0f, 1.5f);
                ctx.draw_rect(Rect::from_xywh(cx + 1.5f, cy + 1.0f, 8.5f, 8.0f), c, 2.0f, 1.5f);
                break;
            case TileIconKind::Text:
                // 文本输入框 + 光标图标
                ctx.draw_rect(Rect::from_xywh(cx - 11.0f, cy - 7.5f, 22.0f, 15.0f), c, 3.0f, 1.5f);
                ctx.draw_line(PointF{cx - 6.0f, cy - 3.5f}, PointF{cx - 6.0f, cy + 3.5f}, c, 1.6f);
                ctx.draw_line(PointF{cx - 2.0f, cy}, PointF{cx + 7.0f, cy}, c, 1.5f);
                break;
            case TileIconKind::Collections:
                // 列表与表格行图标
                for (int i = -1; i <= 1; ++i) {
                    float y = cy + static_cast<float>(i) * 6.0f;
                    ctx.draw_rect(Rect::from_xywh(cx - 10.0f, y - 1.5f, 3.0f, 3.0f), c, 1.5f, 0.0f);
                    ctx.draw_line(PointF{cx - 4.0f, y}, PointF{cx + 10.0f, y}, c, 1.6f);
                }
                break;
            case TileIconKind::Navigation:
                // 导航侧栏 + 选中指示条图标
                ctx.draw_rect(Rect::from_xywh(cx - 10.5f, cy - 9.0f, 21.0f, 18.0f), c, 3.0f, 1.5f);
                ctx.draw_line(PointF{cx - 3.5f, cy - 8.5f}, PointF{cx - 3.5f, cy + 8.5f}, c, 1.4f);
                ctx.draw_rect(Rect::from_xywh(cx - 8.5f, cy - 5.0f, 2.5f, 6.0f), c, 1.2f, 0.0f);
                break;
            case TileIconKind::Dialogs:
                // 对话浮窗图标
                ctx.draw_rect(Rect::from_xywh(cx - 10.5f, cy - 8.5f, 21.0f, 17.0f), c, 3.0f, 1.5f);
                ctx.draw_line(PointF{cx - 6.5f, cy - 2.5f}, PointF{cx + 6.5f, cy - 2.5f}, c, 1.5f);
                ctx.draw_rect(Rect::from_xywh(cx + 1.0f, cy + 2.0f, 6.0f, 3.5f), c, 1.5f, 0.0f);
                break;
            case TileIconKind::Status:
                // 信息徽章圆环图标
                ctx.draw_rect(Rect::from_xywh(cx - 9.5f, cy - 9.5f, 19.0f, 19.0f), c, 9.5f, 1.6f);
                ctx.draw_rect(Rect::from_xywh(cx - 1.2f, cy - 5.0f, 2.4f, 2.4f), c, 1.2f, 0.0f);
                ctx.draw_line(PointF{cx, cy - 0.5f}, PointF{cx, cy + 5.0f}, c, 1.8f);
                break;
            case TileIconKind::Media:
                // 图片山峰与太阳图标
                ctx.draw_rect(Rect::from_xywh(cx - 10.5f, cy - 8.5f, 21.0f, 17.0f), c, 3.0f, 1.5f);
                ctx.draw_rect(Rect::from_xywh(cx - 6.5f, cy - 5.0f, 4.0f, 4.0f), c, 2.0f, 0.0f);
                ctx.draw_line(PointF{cx - 8.0f, cy + 6.0f}, PointF{cx - 1.0f, cy - 0.5f}, c, 1.5f);
                ctx.draw_line(PointF{cx - 1.0f, cy - 0.5f}, PointF{cx + 8.0f, cy + 6.0f}, c, 1.5f);
                break;
            case TileIconKind::System:
                // 拖放叠层图标
                ctx.draw_rect(Rect::from_xywh(cx - 9.5f, cy - 9.0f, 13.0f, 13.0f), c, 2.5f, 1.5f);
                ctx.draw_rect(Rect::from_xywh(cx - 3.5f, cy - 3.0f, 13.0f, 13.0f), c, 2.5f, 1.5f);
                break;
        }
    }

    static void paint_two_line_desc(PaintContext& ctx, const char* text,
                                    float x, float y, float max_w, float font_size, Color col) {
        if (!text || text[0] == '\0') return;
        std::string s(text);
        if (TextMeasure::measure_width(s, font_size) <= max_w) {
            ctx.draw_text(s, PointF{x, y}, font_size, col);
            return;
        }
        // 按 UTF-8 字符边界切分第一行
        size_t split = 0;
        size_t pos = 0;
        while (pos < s.size()) {
            unsigned char ch = static_cast<unsigned char>(s[pos]);
            size_t step = (ch < 0x80) ? 1 : ((ch & 0xE0) == 0xC0 ? 2 : ((ch & 0xF0) == 0xE0 ? 3 : 4));
            size_t next = std::min(s.size(), pos + step);
            if (TextMeasure::measure_width(s.substr(0, next), font_size) > max_w) {
                break;
            }
            split = next;
            pos = next;
        }
        if (split == 0) split = s.size();
        std::string line1 = s.substr(0, split);
        std::string line2 = s.substr(split);
        while (!line2.empty() && line2.front() == ' ') line2.erase(line2.begin());

        ctx.draw_text(line1, PointF{x, y}, font_size, col);
        if (!line2.empty()) {
            if (TextMeasure::measure_width(line2, font_size) > max_w) {
                size_t keep = 0;
                size_t p2 = 0;
                while (p2 < line2.size()) {
                    unsigned char ch = static_cast<unsigned char>(line2[p2]);
                    size_t step = (ch < 0x80) ? 1 : ((ch & 0xE0) == 0xC0 ? 2 : ((ch & 0xF0) == 0xE0 ? 3 : 4));
                    size_t next = std::min(line2.size(), p2 + step);
                    if (TextMeasure::measure_width(line2.substr(0, next) + "...", font_size) > max_w) {
                        break;
                    }
                    keep = next;
                    p2 = next;
                }
                line2 = line2.substr(0, keep) + "...";
            }
            ctx.draw_text(line2, PointF{x, y + 17.5f}, font_size, col);
        }
    }

    GalleryApp& m_app;
    TileItem m_item;
    bool m_hovered{false};
    bool m_pressed{false};
};

class GalleryTileCardWidget : public Widget {
public:
    GalleryTileCardWidget(GalleryApp& app, TileItem item)
        : m_app(app), m_item(item) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        return make_render_node<RenderGalleryTileCard>(m_app, m_item);
    }
    void update_render_node(std::shared_ptr<RenderBox>) override {}

private:
    GalleryApp& m_app;
    TileItem m_item;
};

WidgetPtr make_tile_section(GalleryApp& app, const std::string& title,
                            const std::string& subtitle,
                            std::initializer_list<TileItem> items) {
    std::vector<WidgetPtr> cards;
    cards.reserve(items.size());
    for (const auto& item : items) {
        cards.push_back(make_widget<GalleryTileCardWidget>(app, item));
    }
    return VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 10.0f,
        .children = {
            HStack {
                .align_items = AlignItems::Center,
                .spacing = 8.0f,
                .children = {
                    Text {
                        .text = title,
                        .font_size = 16.5f,
                        .font_weight = FontWeight::SemiBold
                    },
                    InfoBadge {
                        .value = static_cast<int>(items.size()),
                        .severity = InfoBadgeSeverity::Informational
                    }
                }
            },
            Text {
                .text = subtitle,
                .font_size = 12.0f,
                .overflow = TextOverflow::Wrap,
                .role = TextRole::Muted
            },
            Wrap {
                .spacing = 10.0f,
                .run_spacing = 10.0f,
                .children = std::move(cards)
            }
        }
    };
}

} // namespace

WidgetPtr build_home_page(GalleryApp& app) {
    auto hero = make_widget<HomeHeroBannerWidget>(app, VStack {
        .align_items = AlignItems::FlexStart,
        .spacing = 10.0f,
        .children = {
            HStack {
                .align_items = AlignItems::Center,
                .spacing = 8.0f,
                .children = {
                    Text {
                        .text = "KTUI Gallery",
                        .font_size = 28.0f,
                        .font_weight = FontWeight::SemiBold
                    },
                    Box {
                        .background_color = Color{0.0f, 0.47f, 0.84f, 0.16f},
                        .border_color = Color{0.38f, 0.80f, 1.0f, 0.35f},
                        .border_width = 1.0f,
                        .corner_radius = 10.0f,
                        .padding = EdgeInsets(3.0f, 9.0f),
                        .child = Text {
                            .text = "v1.5 · C++20",
                            .font_size = 11.0f,
                            .font_weight = FontWeight::SemiBold,
                            .role = TextRole::Accent
                        }
                    }
                }
            },
            Text {
                .text = "基于 C++20 的超轻量跨平台 Fluent 2 / WinUI 3 声明式 UI 框架 · 46 个原生控件与布局交互展厅",
                .font_size = 13.0f,
                .overflow = TextOverflow::Wrap,
                .role = TextRole::Secondary
            },
            Wrap {
                .spacing = 8.0f,
                .run_spacing = 8.0f,
                .children = {
                    Button {
                        .text = "探索基础控件",
                        .variant = ButtonVariant::Accent,
                        .on_click = [&app]() { app.nav_selected.set("button"); }
                    },
                    Button {
                        .text = "外观与材质设置",
                        .variant = ButtonVariant::Standard,
                        .on_click = [&app]() { app.nav_selected.set("__settings__"); }
                    },
                    Button {
                        .text = "关于 KerneTile",
                        .variant = ButtonVariant::Subtle,
                        .on_click = [&app]() { app.nav_selected.set("about"); }
                    }
                }
            }
        }
    });

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 24.0f,
        .children = {
            hero,

            // 精选与最新更新（对应 WinUI 3 Gallery 首页 Recently Added / Featured 区）
            make_tile_section(app, "精选与最新组件", "近期新增或重点打磨的 Fluent 2 体验与原生系统能力", {
                {"SettingsCard",  "WinUI 3 设置卡片与可展开分组，支持图标与尾部控件", "settings_card",  TileIconKind::Layout,      "New"},
                {"Image 位图动图", "内置 PNG/JPEG/BMP/GIF 解码，支持多帧动图同步播放",  "image",          TileIconKind::Media,       "New"},
                {"FileDialog",    "跨平台原生系统打开/保存文件与目录选择对话框",       "file_dialog",    TileIconKind::Dialogs,     "New"},
                {"Drag & Drop",   "窗口内控件拖拽与操作系统级外部文件拖放",           "drag_drop",      TileIconKind::System,      "New"},
                {"GhostTextBox",  "极简无边框幽灵输入框，聚焦自动展现编辑态",         "pro_ghost_text", TileIconKind::Text,        "New"},
                {"DataGrid",      "虚拟化万行数据表格，支持列排序、调整列宽与多选",   "data_grid",      TileIconKind::Collections, nullptr}
            }),

            // 1. 基本输入 (10)
            make_tile_section(app, "基本输入", "按钮、开关、复选框、单选组、下拉框与滑块等核心交互控件", {
                {"Button",           "标准、强调、微妙与危险变体，含涟漪与触感按压", "button",            TileIconKind::Input},
                {"ToggleButton",     "支持按下锁定切换状态的双态按钮",               "toggle_button",     TileIconKind::Input},
                {"DropDownButton",   "点击弹出菜单浮层的下拉与拆分按钮",             "dropdown_button",   TileIconKind::Input},
                {"SegmentedControl", "带弹簧滑块指示器的分段选择器",                 "segmented_control", TileIconKind::Input},
                {"CheckBox",         "支持勾选、未勾选与不确定三态的复选框",         "checkbox",          TileIconKind::Input},
                {"ToggleSwitch",     "物理弹簧阻尼切换开关，支持鼠标与触控拖动",     "toggle_switch",     TileIconKind::Input},
                {"RadioButton",      "互斥单选按钮组，带缩放动画圆点",               "radio_button",      TileIconKind::Input},
                {"RadioCard",        "带标题与描述的卡片式单选选择器",               "radio_card",        TileIconKind::Input},
                {"ComboBox",         "流畅展开下拉列表，支持键盘导航与滚动定位",     "combobox",          TileIconKind::Input},
                {"Slider",           "连续与步进滑动条，支持悬停提示气泡与刻度",     "slider",            TileIconKind::Input}
            }),

            // 2. 布局与容器 (9)
            make_tile_section(app, "布局与容器", "纯 C++20 双通道 Flex、流式换行、网格、叠层与折叠容器", {
                {"Flex (HStack/VStack)", "水平/垂直弹性盒布局，支持权重伸缩与间距",  "layout_flex",       TileIconKind::Layout},
                {"Wrap 流式换行",        "子元素超出宽度自动折行的流式布局容器",     "layout_wrap",       TileIconKind::Layout},
                {"Grid 二维网格",        "支持像素、比例与自适应行列的二维网格",     "layout_grid",       TileIconKind::Layout},
                {"ZStack & Positioned",  "绝对/相对定位层叠容器，适合徽章与浮层",    "layout_zstack",     TileIconKind::Layout},
                {"Align & AspectRatio",  "精准对齐容器与固定宽高比约束包装器",       "layout_align",      TileIconKind::Layout},
                {"SplitView 可拖拽分隔", "可拖动分割线的双面板分栏布局",             "layout_split_view", TileIconKind::Layout},
                {"Visibility 显隐控制",  "动态切换可见、占位隐藏与折叠不占位状态",   "layout_visibility", TileIconKind::Layout},
                {"Expander",             "带平滑展开/收起过渡动画的可折叠面板",      "expander",          TileIconKind::Layout},
                {"SettingsCard",         "标准设置项卡片与 SettingsExpander 组合",   "settings_card",     TileIconKind::Layout, "New"}
            }),

            // 3. 文本与数值 (7)
            make_tile_section(app, "文本与数值", "完整 IME 组合输入、选区编辑、撤销重做、自动补全与数值微调", {
                {"Label",          "语义化排版角色、字重、省略号与多行换行文本", "label",            TileIconKind::Text},
                {"TextBox",        "单行编辑框，含撤销重做、剪贴板与触控手柄",   "textbox",          TileIconKind::Text},
                {"TextArea",       "多行文本编辑器，支持行号滚动与平滑光标",     "text_area",        TileIconKind::Text},
                {"AutoSuggestBox", "带实时模糊联想与浮层候选列表的搜索输入框",   "auto_suggest_box", TileIconKind::Text},
                {"GhostTextBox",   "静态如文本、点击即编辑的无边框输入框",       "pro_ghost_text",   TileIconKind::Text, "New"},
                {"PasswordBox",    "支持明文窥视切换的安全密码输入框",           "password_box",     TileIconKind::Text},
                {"NumberBox",      "带增减微调按钮、范围限制与步进的数值框",     "number_box",       TileIconKind::Text}
            }),

            // 4. 集合与数据 (3)
            make_tile_section(app, "集合与数据", "面向海量数据的高性能视口虚拟化树、列表与数据表格", {
                {"TreeView",    "多级可展开节点树，支持复选级联与拖拽高亮",   "tree_view",    TileIconKind::Collections},
                {"VirtualList", "O(1) 视口虚拟化长列表，万条数据保持高帧率",  "virtual_list", TileIconKind::Collections},
                {"DataGrid",    "固定表头、点击排序、列宽调整与多选数据表格", "data_grid",    TileIconKind::Collections}
            }),

            // 5. 导航、菜单与工具栏 (5)
            make_tile_section(app, "导航、菜单与工具栏", "自适应侧边/顶部导航栏、多标签页、面包屑与命令栏", {
                {"NavigationView", "响应式侧边/紧凑/顶部导航容器与页面过渡", "navigation_view", TileIconKind::Navigation},
                {"TabView",        "可新增、关闭与拖拽重排的多标签页视图",   "tab_view",        TileIconKind::Navigation},
                {"BreadcrumbBar",  "层级路径面包屑导航，支持窄屏自动折叠",   "breadcrumb_bar",  TileIconKind::Navigation},
                {"CommandBar",     "带溢出菜单折叠的 Fluent 2 顶部命令栏",   "command_bar",     TileIconKind::Navigation},
                {"MenuFlyout",     "支持多级子菜单、分隔线与快捷键的右键菜单","menu_flyout",     TileIconKind::Navigation}
            }),

            // 6. 状态、反馈与弹窗 (8)
            make_tile_section(app, "状态、反馈与弹窗", "模态对话框、系统文件框、内联提示条、进度指示与轻提示", {
                {"ContentDialog", "模态确认/输入对话框，支持背景遮罩与回车", "content_dialog", TileIconKind::Dialogs},
                {"FileDialog",    "调用系统原生文件打开/保存与文件夹选择器", "file_dialog",    TileIconKind::Dialogs, "New"},
                {"InfoBar",       "信息、成功、警告、错误四级内联横幅提示",  "info_bar",       TileIconKind::Status},
                {"InfoBadge",     "数字、圆点与图标角标，适合消息未读提醒",  "info_badge",     TileIconKind::Status},
                {"ProgressBar",   "确定进度与不确定流光动画线性进度条",      "progress_bar",   TileIconKind::Status},
                {"ProgressRing",  "平滑矢量弧线旋转加载圆环",                "progress_ring",  TileIconKind::Status},
                {"Toast",         "右上角自动堆叠、定时消失的非阻塞通知",    "toast",          TileIconKind::Status},
                {"Tooltip",       "悬停延迟浮现、自动避让屏幕边缘的提示框",  "tooltip",        TileIconKind::Status}
            }),

            // 7. 媒体与系统集成 (4)
            make_tile_section(app, "媒体与系统集成", "位图/动图渲染、矢量图标光栅化、用户头像与跨进程拖放", {
                {"Image 位图动图", "支持 Fill/Uniform/Cover 缩放与 GIF 动图",  "image",          TileIconKind::Media,  "New"},
                {"NanoSVG 矢量",   "内置无依赖 SVG 解析与高 DPI 矢量光栅化",  "svg",            TileIconKind::Media},
                {"PersonPicture",  "支持头像照片、首字母缩写与在线状态圆环",  "person_picture", TileIconKind::Media},
                {"Drag & Drop",    "组件间拖拽排序与桌面文件拖入窗口回调",    "drag_drop",      TileIconKind::System, "New"}
            })
        }
    });
}

} // namespace gallery::pages
