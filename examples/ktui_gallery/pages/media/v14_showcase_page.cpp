#include "../gallery_pages.hpp"
#include <cmath>

using namespace ktui;

namespace gallery::pages {

namespace {

class RenderVectorShowcase : public RenderBox {
public:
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

    void set_stroke_width(float w) {
        if (std::abs(m_stroke_w - w) > 0.01f) {
            m_stroke_w = w;
            mark_needs_paint();
        }
    }

    void set_group_opacity(float a) {
        if (std::abs(m_opacity - a) > 0.005f) {
            m_opacity = a;
            mark_needs_paint();
        }
    }

    void set_scale_factor(float s) {
        if (std::abs(m_scale - s) > 0.005f) {
            m_scale = s;
            mark_needs_paint();
        }
    }

    void set_even_odd(bool eo) {
        if (m_even_odd != eo) {
            m_even_odd = eo;
            mark_needs_paint();
        }
    }

    void perform_layout() override {
        float w = m_constraints.has_bounded_width() ? std::min(m_constraints.max_width, 560.0f) : 520.0f;
        m_size = m_constraints.constrain(Vec2{std::max(240.0f, w), 176.0f});
    }

    void paint(PaintContext& ctx) override {
        const Theme& t = ThemeContext::current();
        const Color panel_bg = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.03f} : Color{0.0f, 0.0f, 0.0f, 0.03f};
        const Color panel_bd = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.09f};
        ctx.draw_box(bounds(), panel_bg, panel_bd, 8.0f, 1.0f);

        PaintContext::OpacityScope op(ctx, m_opacity);

        // 1. 左侧：五角星矢量填充（支持 NonZero / EvenOdd 填充规则对比）
        {
            Path star;
            const float cx = 84.0f;
            const float cy = 88.0f;
            const float r_outer = 46.0f * m_scale;
            constexpr float kPi = 3.1415926535f;
            // 五角星连接顺序 0 -> 2 -> 4 -> 1 -> 3 -> close，可直观体现 NonZero vs EvenOdd 中央五边形差异
            const int order[5] = {0, 2, 4, 1, 3};
            for (int k = 0; k < 5; ++k) {
                float ang = -kPi * 0.5f + static_cast<float>(order[k]) * (2.0f * kPi / 5.0f);
                float px = cx + std::cos(ang) * r_outer;
                float py = cy + std::sin(ang) * r_outer;
                if (k == 0) star.move_to(px, py);
                else star.line_to(px, py);
            }
            star.close();
            ctx.draw_path_fill(star, t.colors.primary, m_even_odd ? PathFillRule::EvenOdd : PathFillRule::NonZero);
            ctx.draw_path_stroke(star, t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.82f} : Color{0.1f, 0.1f, 0.12f, 0.72f},
                                 std::max(1.0f, m_stroke_w * 0.55f));
        }

        // 2. 右侧：三次贝塞尔曲线 + 二次贝塞尔波浪描边（解析胶囊 SDF 抗锯齿）
        {
            const float x0 = 172.0f;
            const float x1 = std::max(x0 + 120.0f, m_size.x - 24.0f);
            const float mid_x = (x0 + x1) * 0.5f;
            const float mid_y = 88.0f;
            const float amp = 46.0f * m_scale;

            Path cubic_wave;
            cubic_wave.move_to(x0, mid_y);
            cubic_wave.cubic_to(x0 + (mid_x - x0) * 0.45f, mid_y - amp,
                                mid_x - (mid_x - x0) * 0.45f, mid_y + amp,
                                mid_x, mid_y);
            cubic_wave.quad_to(mid_x + (x1 - mid_x) * 0.5f, mid_y - amp * 1.15f, x1, mid_y);

            ctx.draw_path_stroke(cubic_wave, Color{0.22f, 0.78f, 0.98f, 1.0f}, m_stroke_w);

            // 叠加组变换预览卡片（TransformScope 缩放居中演示）
            const float box_w = 52.0f;
            const float box_h = 26.0f;
            const float bx = x1 - box_w - 8.0f;
            const float by = 18.0f;
            const Mat2D tr = Mat2D::translation(bx + box_w * 0.5f, by + box_h * 0.5f)
                           * Mat2D::scale(m_scale, m_scale)
                           * Mat2D::translation(-(bx + box_w * 0.5f), -(by + box_h * 0.5f));
            PaintContext::TransformScope ts(ctx, tr);
            ctx.draw_box(Rect::from_xywh(bx, by, box_w, box_h),
                         Color{0.16f, 0.72f, 0.48f, 0.28f},
                         Color{0.16f, 0.80f, 0.52f, 0.90f},
                         6.0f, 1.25f);
        }
    }

private:
    float m_stroke_w{3.0f};
    float m_opacity{1.0f};
    float m_scale{1.0f};
    bool m_even_odd{true};
};

class VectorShowcaseWidget : public Widget {
public:
    std::shared_ptr<Property<float>> stroke_w;
    std::shared_ptr<Property<float>> opacity;
    std::shared_ptr<Property<float>> scale;
    std::shared_ptr<Property<bool>> even_odd;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderVectorShowcase>();
        bind_all(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto v = std::static_pointer_cast<RenderVectorShowcase>(node)) {
            if (stroke_w) v->set_stroke_width(stroke_w->get());
            if (opacity) v->set_group_opacity(opacity->get());
            if (scale) v->set_scale_factor(scale->get());
            if (even_odd) v->set_even_odd(even_odd->get());
        }
    }

private:
    void bind_all(const std::shared_ptr<RenderVectorShowcase>& node) {
        std::weak_ptr<RenderVectorShowcase> weak = node;
        if (stroke_w) {
            node->set_stroke_width(stroke_w->get());
            stroke_w->subscribe([weak](float v) { if (auto n = weak.lock()) n->set_stroke_width(v); });
        }
        if (opacity) {
            node->set_group_opacity(opacity->get());
            opacity->subscribe([weak](float v) { if (auto n = weak.lock()) n->set_group_opacity(v); });
        }
        if (scale) {
            node->set_scale_factor(scale->get());
            scale->subscribe([weak](float v) { if (auto n = weak.lock()) n->set_scale_factor(v); });
        }
        if (even_odd) {
            node->set_even_odd(even_odd->get());
            even_odd->subscribe([weak](bool v) { if (auto n = weak.lock()) n->set_even_odd(v); });
        }
    }
};

} // namespace

WidgetPtr build_v14_showcase_page(GalleryApp& app) {
    auto stroke_w = std::make_shared<Property<float>>(3.0f);
    auto opacity = std::make_shared<Property<float>>(1.0f);
    auto scale = std::make_shared<Property<float>>(1.0f);
    auto even_odd = std::make_shared<Property<bool>>(true);

    auto canvas = std::make_shared<VectorShowcaseWidget>();
    canvas->stroke_w = stroke_w;
    canvas->opacity = opacity;
    canvas->scale = scale;
    canvas->even_odd = even_odd;

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 12.0f,
        .children = {
            app.make_page_title("v1.4 图形与排版新特性", 22.0f),
            app.make_muted("集中展示 KerneTile v1.4.0 新增的 2D VectorPath 贝塞尔矢量绘图、TransformScope/OpacityScope、线性空间亚像素字体、UAX #14 避头尾排版与彩色 Emoji。", 12.5f),

            // 1. 2D VectorPath + Transform + Opacity
            app.make_card(VStack {
                .align_items = AlignItems::Stretch,
                .spacing = 10.0f,
                .children = {
                    Text { .text = "2D VectorPath 贝塞尔曲线、填充规则与 OpacityScope", .font_size = 14.0f, .font_weight = FontWeight::SemiBold },
                    canvas,
                    HStack {
                        .align_items = AlignItems::Center,
                        .spacing = 16.0f,
                        .children = {
                            VStack {
                                .spacing = 4.0f,
                                .children = {
                                    app.make_muted("描边线宽 (1 - 8 px)", 11.5f),
                                    Slider {
                                        .value = 3.0f, .min_value = 1.0f, .max_value = 8.0f, .width = 140.0f,
                                        .on_change = [stroke_w](float v) { stroke_w->set(v); }
                                    }
                                }
                            },
                            VStack {
                                .spacing = 4.0f,
                                .children = {
                                    app.make_muted("组透明度 (OpacityScope)", 11.5f),
                                    Slider {
                                        .value = 1.0f, .min_value = 0.15f, .max_value = 1.0f, .width = 140.0f,
                                        .on_change = [opacity](float v) { opacity->set(v); }
                                    }
                                }
                            },
                            VStack {
                                .spacing = 4.0f,
                                .children = {
                                    app.make_muted("缩放倍率 (TransformScope)", 11.5f),
                                    Slider {
                                        .value = 1.0f, .min_value = 0.6f, .max_value = 1.25f, .width = 140.0f,
                                        .on_change = [scale](float v) { scale->set(v); }
                                    }
                                }
                            },
                            ToggleSwitch {
                                .checked = true,
                                .label = "EvenOdd 奇偶填充",
                                .on_change = [even_odd](bool v) { even_odd->set(v); }
                            }
                        }
                    }
                }
            }),

            // 2. 排版与彩色 Emoji
            app.make_card(VStack {
                .align_items = AlignItems::Stretch,
                .spacing = 8.0f,
                .children = {
                    Text { .text = "线性空间亚像素文本、UAX #14 断行与彩色 Emoji", .font_size = 14.0f, .font_weight = FontWeight::SemiBold },
                    Text {
                        .text = "🚀 KerneTile v1.4.0 ✨ 彩色 Emoji（COLR/CPAL）🎨 🔥 🌍 🎉 ⚡ 💡",
                        .font_size = 16.0f,
                        .overflow = TextOverflow::Wrap
                    },
                    Box {
                        .width = 360.0f,
                        .padding = EdgeInsets(8.0f, 10.0f),
                        .border_width = 1.0f,
                        .corner_radius = 6.0f,
                        .theme_card = true,
                        .child = Text {
                            .text = "KerneTile supports UAX #14 English word-boundary wrapping, while Chinese typography obeys Kinsoku punctuation rules: 避头标点（如“，”、“。”、“！”、“》”）绝不会孤立掉到行首，避尾标点（如“（”、“《”）不会留在行尾。",
                            .font_size = 13.0f,
                            .overflow = TextOverflow::Wrap
                        }
                    }
                }
            }),

            // 3. OS 级独立浮窗（Popup）
            app.make_card(VStack {
                .align_items = AlignItems::Stretch,
                .spacing = 8.0f,
                .children = {
                    Text { .text = "OS 级非激活浮窗（Cross-Window Popup）", .font_size = 14.0f, .font_weight = FontWeight::SemiBold },
                    app.make_muted("当 ComboBox、MenuFlyout 或 Tooltip 展开矩形超出宿主窗口边界时，桌面端自动升级为独立无激活 OS 浮窗，不再被主窗口裁剪。", 12.0f),
                    HStack {
                        .align_items = AlignItems::Center,
                        .spacing = 10.0f,
                        .children = {
                            Button {
                                .text = "弹出 OS 级独立浮窗",
                                .variant = ButtonVariant::Accent,
                                .on_click = [&app]() {
                                    if (!app.window) return;
                                    Vec2 ws = app.window->size();
                                    WidgetPtr pop_w = Box {
                                        .padding = EdgeInsets(12.0f, 14.0f),
                                        .border_width = 1.0f,
                                        .corner_radius = 8.0f,
                                        .theme_card = true,
                                        .child = VStack {
                                            .spacing = 6.0f,
                                            .children = {
                                                Text { .text = "OS 级独立非激活浮窗", .font_size = 13.5f, .font_weight = FontWeight::SemiBold },
                                                Text { .text = "此浮层故意溢出主窗口右下角边界，桌面端自动升级为独立 OS 浮窗，点击外部自动关闭。", .font_size = 12.0f, .overflow = TextOverflow::Wrap }
                                            }
                                        }
                                    };
                                    OverlayEntry entry{};
                                    entry.content = pop_w->create_render_node();
                                    entry.global_pos = Vec2{ws.x - 140.0f, ws.y - 60.0f};
                                    entry.size = Vec2{280.0f, 112.0f};
                                    entry.dismiss_on_outside_click = true;
                                    entry.allow_os_popup = true;
                                    app.window->show_overlay(std::move(entry));
                                }
                            }
                        }
                    }
                }
            })
        }
    });
}

} // namespace gallery::pages
