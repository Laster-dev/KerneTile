#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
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
        TextBlock(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

enum class DrawTool : int {
    Pen = 0,
    Line = 1,
    Rect = 2,
    Circle = 3,
    Eraser = 4
};

struct DrawShape {
    DrawTool tool{DrawTool::Pen};
    Color color{0.16f, 0.60f, 0.98f, 1.0f};
    float stroke_width{3.0f};
    std::vector<PointF> points{};
};

Path build_freehand_bezier(const std::vector<PointF>& pts) {
    Path p;
    if (pts.size() < 2) return p;
    p.move_to(pts[0].x, pts[0].y);
    if (pts.size() == 2) {
        p.line_to(pts[1].x, pts[1].y);
        return p;
    }
    for (size_t i = 1; i + 1 < pts.size(); ++i) {
        const float mx = (pts[i].x + pts[i + 1].x) * 0.5f;
        const float my = (pts[i].y + pts[i + 1].y) * 0.5f;
        p.quad_to(pts[i].x, pts[i].y, mx, my, 0.14f);
    }
    p.line_to(pts.back().x, pts.back().y);
    return p;
}

Path build_bezier_circle(float cx, float cy, float r) {
    constexpr float kKappa = 0.552284749831f;
    const float k = r * kKappa;
    Path p;
    p.move_to(cx + r, cy);
    p.cubic_to(cx + r, cy + k, cx + k, cy + r, cx, cy + r, 0.12f);
    p.cubic_to(cx - k, cy + r, cx - r, cy + k, cx - r, cy, 0.12f);
    p.cubic_to(cx - r, cy - k, cx - k, cy - r, cx, cy - r, 0.12f);
    p.cubic_to(cx + k, cy - r, cx + r, cy - k, cx + r, cy, 0.12f);
    p.close();
    return p;
}

Path build_rect_path(PointF a, PointF b) {
    const float x0 = std::min(a.x, b.x);
    const float y0 = std::min(a.y, b.y);
    const float x1 = std::max(a.x, b.x);
    const float y1 = std::max(a.y, b.y);
    Path p;
    if (x1 - x0 <= 1.0f || y1 - y0 <= 1.0f) return p;
    p.move_to(x0, y0);
    p.line_to(x1, y0);
    p.line_to(x1, y1);
    p.line_to(x0, y1);
    p.close();
    return p;
}

void blend_mask_onto_rgba(std::vector<uint8_t>& rgba, uint32_t buf_w, uint32_t buf_h,
                          const kernetile::fx::PathRasterMask& mask, Color color, bool erase) {
    if (mask.width == 0 || mask.height == 0 || mask.r8_alpha.empty()) return;
    const uint8_t sr = static_cast<uint8_t>(std::clamp(std::lround(color.r * 255.0f), 0L, 255L));
    const uint8_t sg = static_cast<uint8_t>(std::clamp(std::lround(color.g * 255.0f), 0L, 255L));
    const uint8_t sb = static_cast<uint8_t>(std::clamp(std::lround(color.b * 255.0f), 0L, 255L));
    const float src_a_base = std::clamp(color.a, 0.0f, 1.0f);

    const int32_t x_start = std::max<int32_t>(0, -mask.offset_x);
    const int32_t y_start = std::max<int32_t>(0, -mask.offset_y);
    const int32_t x_end = std::min<int32_t>(static_cast<int32_t>(mask.width), static_cast<int32_t>(buf_w) - mask.offset_x);
    const int32_t y_end = std::min<int32_t>(static_cast<int32_t>(mask.height), static_cast<int32_t>(buf_h) - mask.offset_y);
    if (x_start >= x_end || y_start >= y_end) return;

    for (int32_t my = y_start; my < y_end; ++my) {
        const uint8_t* mrow = mask.r8_alpha.data() + static_cast<size_t>(my) * mask.width;
        uint8_t* drow = rgba.data() + (static_cast<size_t>(my + mask.offset_y) * buf_w) * 4u;
        for (int32_t mx = x_start; mx < x_end; ++mx) {
            const uint8_t ma = mrow[mx];
            if (ma == 0) continue;
            uint8_t* dst = drow + static_cast<size_t>(mx + mask.offset_x) * 4u;
            if (erase) {
                const float keep = 1.0f - (static_cast<float>(ma) / 255.0f);
                dst[3] = static_cast<uint8_t>(std::lround(static_cast<float>(dst[3]) * keep));
                if (dst[3] == 0) {
                    dst[0] = dst[1] = dst[2] = 0;
                }
            } else {
                const float sa = (static_cast<float>(ma) / 255.0f) * src_a_base;
                const float da = static_cast<float>(dst[3]) / 255.0f;
                const float out_a = sa + da * (1.0f - sa);
                if (out_a > 1e-4f) {
                    const float inv_oa = 1.0f / out_a;
                    const float w_dst = da * (1.0f - sa);
                    dst[0] = static_cast<uint8_t>(std::clamp(std::lround((sr * sa + dst[0] * w_dst) * inv_oa), 0L, 255L));
                    dst[1] = static_cast<uint8_t>(std::clamp(std::lround((sg * sa + dst[1] * w_dst) * inv_oa), 0L, 255L));
                    dst[2] = static_cast<uint8_t>(std::clamp(std::lround((sb * sa + dst[2] * w_dst) * inv_oa), 0L, 255L));
                    dst[3] = static_cast<uint8_t>(std::clamp(std::lround(out_a * 255.0f), 0L, 255L));
                }
            }
        }
    }
}

void rasterize_shape_onto_rgba(std::vector<uint8_t>& rgba, uint32_t buf_w, uint32_t buf_h,
                               const DrawShape& sh, float scale) {
    if (sh.points.empty()) return;
    const bool erase = (sh.tool == DrawTool::Eraser);
    const float sw = erase ? std::max(12.0f, sh.stroke_width * 3.0f) : sh.stroke_width;

    Path path;
    switch (sh.tool) {
        case DrawTool::Pen:
        case DrawTool::Eraser: {
            if (sh.points.size() == 1) {
                const PointF p = sh.points.front();
                path.move_to(p.x, p.y);
                path.line_to(p.x + 0.01f, p.y);
            } else {
                path = build_freehand_bezier(sh.points);
            }
            break;
        }
        case DrawTool::Line: {
            if (sh.points.size() >= 2) {
                path.move_to(sh.points.front().x, sh.points.front().y);
                path.line_to(sh.points.back().x, sh.points.back().y);
            }
            break;
        }
        case DrawTool::Rect: {
            if (sh.points.size() >= 2) {
                path = build_rect_path(sh.points.front(), sh.points.back());
            }
            break;
        }
        case DrawTool::Circle: {
            if (sh.points.size() >= 2) {
                const PointF a = sh.points.front();
                const PointF b = sh.points.back();
                const float r = std::max(std::abs(b.x - a.x) * 0.5f, std::abs(b.y - a.y) * 0.5f);
                if (r > 1.0f) {
                    path = build_bezier_circle((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, r);
                }
            }
            break;
        }
    }
    if (path.empty()) return;
    const auto mask = path.rasterize_stroke(sw, scale);
    blend_mask_onto_rgba(rgba, buf_w, buf_h, mask, sh.color, erase);
}

} // namespace

// ==================== Canvas 自由绘图画布 ====================
WidgetPtr build_canvas_page(GalleryApp& app) {
    struct CanvasPageState {
        Property<int> tool_idx{0};
        Property<int> color_idx{0};
        Property<float> stroke_width{3.0f};
        Property<std::string> width_label{"画笔粗细: 3 px"};
        Property<std::string> status_text{"输出：已预置 1 条示范波形 | 在画布内按住左键即可手绘与撤销"};
        Property<uint64_t> revision{0};

        std::vector<DrawShape> shapes;
        DrawShape active_shape;
        bool drawing{false};
        bool show_grid{true};

        uint64_t texture_key{0xC4A7BA5E1001ULL};
        uint32_t buf_w{0};
        uint32_t buf_h{0};
        float buf_scale{0.0f};
        uint32_t frame_rev{1};
        bool committed_dirty{true};
        bool composite_dirty{true};
        std::vector<uint8_t> committed_rgba;
        std::vector<uint8_t> display_rgba;

        Color current_color() const noexcept {
            static constexpr Color kColors[6] = {
                {0.16f, 0.60f, 0.98f, 1.0f},
                {0.10f, 0.76f, 0.64f, 1.0f},
                {0.62f, 0.44f, 0.96f, 1.0f},
                {0.96f, 0.64f, 0.16f, 1.0f},
                {0.94f, 0.32f, 0.44f, 1.0f},
                {0.92f, 0.94f, 0.98f, 1.0f}
            };
            return kColors[std::clamp(color_idx.get(), 0, 5)];
        }

        void bump(bool full_rebuild) {
            if (full_rebuild) committed_dirty = true;
            composite_dirty = true;
            revision.set(revision.get() + 1);
            status_text.set("输出：已绘制图元 " + std::to_string(shapes.size()) + " 条 | 拖动即可继续创作");
        }
    };

    auto st = std::make_shared<CanvasPageState>();
    st->texture_key ^= reinterpret_cast<uintptr_t>(st.get());

    {
        DrawShape wave{};
        wave.tool = DrawTool::Pen;
        wave.color = Color{0.16f, 0.60f, 0.98f, 0.85f};
        wave.stroke_width = 3.0f;
        for (int i = 0; i <= 48; ++i) {
            float t = static_cast<float>(i) / 48.0f;
            wave.points.push_back(PointF{48.0f + t * 340.0f, 150.0f + std::sin(t * 6.28318f * 1.5f) * 48.0f});
        }
        st->shapes.push_back(std::move(wave));
    }

    auto make_color_btn = [st](int idx, const char* label) -> WidgetPtr {
        return Button(label)
            .variant(ButtonVariant::Subtle)
            .on_click([st, idx]() {
                st->color_idx.set(idx);
                if (st->tool_idx.get() == static_cast<int>(DrawTool::Eraser)) {
                    st->tool_idx.set(static_cast<int>(DrawTool::Pen));
                }
            });
    };

    // 示例 2 状态：直接 PaintContext 几何绘图与鼠标坐标拾取
    struct DirectCanvasState {
        Property<uint64_t> revision{0};
        Property<std::string> hover_text{"输出：将鼠标悬停到下方矢量画板中，实时查看局部坐标与十字准星"};
        bool hovering{false};
        PointF cursor{0.0f, 0.0f};
        float phase_deg{30.0f};
    };
    auto dc = std::make_shared<DirectCanvasState>();

    return app.make_scroll_page(VStack {
        page_header(app, "自由绘图画布 (Canvas)",
                    "提供独立硬件裁剪画布与完整指针事件流（on_pointer_down / move / up / hover），适用于手绘涂鸦板、矢量几何自绘、标尺准星与自定义渲染。"),

        ControlExample {
            .title = "交互式多工具手绘板（贝塞尔平滑 + RGBA8 离屏合成）",
            .content = Canvas()
                .height(320.0f)
                .corner_radius(10.0f)
                .cursor(CursorShape::Crosshair)
                .on_paint([st](PaintContext& ctx, Vec2 sz) {
                    const Theme& theme = ThemeContext::current();

                    if (st->show_grid) {
                        const Color gc = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.045f} : Color{0.0f, 0.0f, 0.0f, 0.045f};
                        for (float x = 28.0f; x < sz.x; x += 28.0f) {
                            ctx.draw_line(PointF{x, 0.0f}, PointF{x, sz.y}, gc, 1.0f);
                        }
                        for (float y = 28.0f; y < sz.y; y += 28.0f) {
                            ctx.draw_line(PointF{0.0f, y}, PointF{sz.x, y}, gc, 1.0f);
                        }
                    }

                    const float rs = std::clamp(ctx.render_scale(), 1.0f, 2.5f);
                    const uint32_t pw = static_cast<uint32_t>(std::clamp(std::lround(sz.x * rs), 1L, 3840L));
                    const uint32_t ph = static_cast<uint32_t>(std::clamp(std::lround(sz.y * rs), 1L, 2160L));
                    if (pw != st->buf_w || ph != st->buf_h || std::abs(rs - st->buf_scale) > 0.01f) {
                        st->buf_w = pw;
                        st->buf_h = ph;
                        st->buf_scale = rs;
                        st->committed_rgba.assign(static_cast<size_t>(pw) * ph * 4u, 0);
                        st->display_rgba.assign(static_cast<size_t>(pw) * ph * 4u, 0);
                        st->committed_dirty = true;
                        st->composite_dirty = true;
                    }

                    if (st->committed_dirty) {
                        std::fill(st->committed_rgba.begin(), st->committed_rgba.end(), static_cast<uint8_t>(0));
                        for (const auto& sh : st->shapes) {
                            rasterize_shape_onto_rgba(st->committed_rgba, pw, ph, sh, rs);
                        }
                        st->committed_dirty = false;
                        st->composite_dirty = true;
                    }

                    if (st->composite_dirty) {
                        st->display_rgba = st->committed_rgba;
                        if (st->drawing) {
                            rasterize_shape_onto_rgba(st->display_rgba, pw, ph, st->active_shape, rs);
                        }
                        st->composite_dirty = false;
                        st->frame_rev++;
                    }

                    ctx.draw_image(st->texture_key, Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y),
                                   pw, ph, st->display_rgba.data(), 0.0f,
                                   Color::white(), Rect{0.0f, 0.0f, 1.0f, 1.0f}, st->frame_rev);
                })
                .on_pointer_down([st](const PointerEvent& ev, Vec2) {
                    if (ev.button != PointerButton::Primary) return;
                    st->drawing = true;
                    st->active_shape = DrawShape{};
                    st->active_shape.tool = static_cast<DrawTool>(std::clamp(st->tool_idx.get(), 0, 4));
                    st->active_shape.color = st->current_color();
                    st->active_shape.stroke_width = st->stroke_width.get();
                    st->active_shape.points.push_back(ev.local_position);
                    st->composite_dirty = true;
                })
                .on_pointer_move([st](const PointerEvent& ev, Vec2) {
                    if (!st->drawing) return;
                    const PointF p = ev.local_position;
                    if (st->active_shape.tool == DrawTool::Pen || st->active_shape.tool == DrawTool::Eraser) {
                        if (!st->active_shape.points.empty()) {
                            const PointF last = st->active_shape.points.back();
                            if (std::hypot(p.x - last.x, p.y - last.y) < 2.5f) return;
                            const PointF smoothed{last.x * 0.25f + p.x * 0.75f, last.y * 0.25f + p.y * 0.75f};
                            st->active_shape.points.push_back(smoothed);
                        } else {
                            st->active_shape.points.push_back(p);
                        }
                    } else {
                        if (st->active_shape.points.size() == 1) {
                            st->active_shape.points.push_back(p);
                        } else {
                            st->active_shape.points.back() = p;
                        }
                    }
                    st->composite_dirty = true;
                })
                .on_pointer_up([st](const PointerEvent& ev, Vec2) {
                    if (!st->drawing) return;
                    if (st->active_shape.tool != DrawTool::Pen && st->active_shape.tool != DrawTool::Eraser) {
                        if (st->active_shape.points.size() == 1) {
                            st->active_shape.points.push_back(ev.local_position);
                        } else {
                            st->active_shape.points.back() = ev.local_position;
                        }
                    }
                    if (st->buf_w > 0 && st->buf_h > 0 && !st->committed_dirty) {
                        rasterize_shape_onto_rgba(st->committed_rgba, st->buf_w, st->buf_h, st->active_shape, st->buf_scale);
                    } else {
                        st->committed_dirty = true;
                    }
                    st->shapes.push_back(std::move(st->active_shape));
                    st->drawing = false;
                    st->bump(false);
                })
                .bind(&RenderCanvas::set_revision, st->revision),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, st->status_text)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                Wrap {
                    SegmentedControl {
                        SegmentedItem("画笔"),
                        SegmentedItem("直线"),
                        SegmentedItem("矩形"),
                        SegmentedItem("圆形"),
                        SegmentedItem("橡皮擦")
                    }
                    .on_change([st](int idx) {
                        st->tool_idx.set(idx);
                    })
                    .bind_two_way(st->tool_idx),
                    Button("撤销")
                        .variant(ButtonVariant::Standard)
                        .on_click([st]() {
                            if (!st->shapes.empty()) {
                                st->shapes.pop_back();
                                st->bump(true);
                            }
                        }),
                    Button("清空画布")
                        .variant(ButtonVariant::Standard)
                        .on_click([st]() {
                            st->shapes.clear();
                            st->drawing = false;
                            st->bump(true);
                        }),
                    ToggleSwitch()
                        .label("辅助网格")
                        .checked(true)
                        .on_change([st](bool on) {
                            st->show_grid = on;
                            st->revision.set(st->revision.get() + 1);
                        })
                }
                .spacing(10.0f)
                .run_spacing(8.0f),
                HStack {
                    TextBlock("颜色").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                    make_color_btn(0, "蓝"),
                    make_color_btn(1, "青"),
                    make_color_btn(2, "紫"),
                    make_color_btn(3, "橙"),
                    make_color_btn(4, "红"),
                    make_color_btn(5, "白"),
                    Spacer(),
                    TextBlock()
                        .font_size(12.0f)
                        .bind(&RenderTextBlock::set_text, st->width_label)
                        .bind(&RenderTextBlock::set_color, app.muted_text),
                    Slider(3.0f)
                        .range(1.0f, 16.0f)
                        .step(1.0f)
                        .width(130.0f)
                        .on_change([st](float v) {
                            st->width_label.set("画笔粗细: " + std::to_string(static_cast<int>(std::lround(v))) + " px");
                        })
                        .bind_two_way(st->stroke_width)
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Canvas()
    .height(320.0f)
    .corner_radius(10.0f)
    .cursor(CursorShape::Crosshair)
    .on_paint([st](PaintContext& ctx, Vec2 sz) {
        const Theme& theme = ThemeContext::current();
        if (st->show_grid) {
            const Color gc = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.045f} : Color{0.0f, 0.0f, 0.0f, 0.045f};
            for (float x = 28.0f; x < sz.x; x += 28.0f) ctx.draw_line(PointF{x, 0.0f}, PointF{x, sz.y}, gc, 1.0f);
            for (float y = 28.0f; y < sz.y; y += 28.0f) ctx.draw_line(PointF{0.0f, y}, PointF{sz.x, y}, gc, 1.0f);
        }
        const float rs = std::clamp(ctx.render_scale(), 1.0f, 2.5f);
        const uint32_t pw = static_cast<uint32_t>(std::clamp(std::lround(sz.x * rs), 1L, 3840L));
        const uint32_t ph = static_cast<uint32_t>(std::clamp(std::lround(sz.y * rs), 1L, 2160L));
        if (pw != st->buf_w || ph != st->buf_h || std::abs(rs - st->buf_scale) > 0.01f) {
            st->buf_w = pw; st->buf_h = ph; st->buf_scale = rs;
            st->committed_rgba.assign(static_cast<size_t>(pw) * ph * 4u, 0);
            st->display_rgba.assign(static_cast<size_t>(pw) * ph * 4u, 0);
            st->committed_dirty = true;
            st->composite_dirty = true;
        }
        if (st->committed_dirty) {
            std::fill(st->committed_rgba.begin(), st->committed_rgba.end(), static_cast<uint8_t>(0));
            for (const auto& sh : st->shapes) rasterize_shape_onto_rgba(st->committed_rgba, pw, ph, sh, rs);
            st->committed_dirty = false;
            st->composite_dirty = true;
        }
        if (st->composite_dirty) {
            st->display_rgba = st->committed_rgba;
            if (st->drawing) rasterize_shape_onto_rgba(st->display_rgba, pw, ph, st->active_shape, rs);
            st->composite_dirty = false;
            st->frame_rev++;
        }
        ctx.draw_image(st->texture_key, Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y),
                       pw, ph, st->display_rgba.data(), 0.0f,
                       Color::white(), Rect{0.0f, 0.0f, 1.0f, 1.0f}, st->frame_rev);
    })
    .on_pointer_down([st](const PointerEvent& ev, Vec2) {
        if (ev.button != PointerButton::Primary) return;
        st->drawing = true;
        st->active_shape = DrawShape{};
        st->active_shape.tool = static_cast<DrawTool>(std::clamp(st->tool_idx.get(), 0, 4));
        st->active_shape.color = st->current_color();
        st->active_shape.stroke_width = st->stroke_width.get();
        st->active_shape.points.push_back(ev.local_position);
        st->composite_dirty = true;
    })
    .on_pointer_move([st](const PointerEvent& ev, Vec2) {
        if (!st->drawing) return;
        const PointF p = ev.local_position;
        if (st->active_shape.tool == DrawTool::Pen || st->active_shape.tool == DrawTool::Eraser) {
            if (!st->active_shape.points.empty()) {
                const PointF last = st->active_shape.points.back();
                if (std::hypot(p.x - last.x, p.y - last.y) < 2.5f) return;
                st->active_shape.points.push_back({last.x * 0.25f + p.x * 0.75f, last.y * 0.25f + p.y * 0.75f});
            } else {
                st->active_shape.points.push_back(p);
            }
        } else {
            if (st->active_shape.points.size() == 1) st->active_shape.points.push_back(p);
            else st->active_shape.points.back() = p;
        }
        st->composite_dirty = true;
    })
    .on_pointer_up([st](const PointerEvent& ev, Vec2) {
        if (!st->drawing) return;
        if (st->active_shape.tool != DrawTool::Pen && st->active_shape.tool != DrawTool::Eraser) {
            if (st->active_shape.points.size() == 1) st->active_shape.points.push_back(ev.local_position);
            else st->active_shape.points.back() = ev.local_position;
        }
        if (st->buf_w > 0 && st->buf_h > 0 && !st->committed_dirty) {
            rasterize_shape_onto_rgba(st->committed_rgba, st->buf_w, st->buf_h, st->active_shape, st->buf_scale);
        } else {
            st->committed_dirty = true;
        }
        st->shapes.push_back(std::move(st->active_shape));
        st->drawing = false;
        st->bump(false);
    })
    .bind(&RenderCanvas::set_revision, st->revision))ktui"
        },

        ControlExample {
            .title = "轻量直接矢量绘制与悬停十字准星 (PaintContext 原语)",
            .content = Canvas()
                .height(176.0f)
                .corner_radius(8.0f)
                .cursor(CursorShape::Crosshair)
                .on_paint([dc](PaintContext& ctx, Vec2 sz) {
                    const Theme& theme = ThemeContext::current();
                    ctx.draw_linear_gradient(Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y),
                                             Color{0.08f, 0.14f, 0.24f, 0.55f},
                                             Color{0.12f, 0.08f, 0.22f, 0.55f},
                                             PointF{0.0f, 0.0f}, PointF{sz.x, sz.y});

                    const PointF c{sz.x * 0.5f, sz.y * 0.5f};
                    const float base_r = std::min(sz.x, sz.y) * 0.34f;
                    for (int ring = 1; ring <= 3; ++ring) {
                        const float rr = base_r * static_cast<float>(ring) / 3.0f;
                        ctx.draw_rect(Rect::from_xywh(c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f),
                                      Color{0.35f, 0.72f, 1.0f, 0.24f}, rr, 1.2f);
                    }

                    const float rad = dc->phase_deg * 3.14159265f / 180.0f;
                    const PointF tip{c.x + std::cos(rad) * base_r, c.y + std::sin(rad) * base_r};
                    ctx.draw_line(c, tip, Color{0.20f, 0.85f, 0.70f, 0.95f}, 2.4f);
                    ctx.draw_rect(Rect::from_xywh(tip.x - 5.0f, tip.y - 5.0f, 10.0f, 10.0f),
                                  Color{0.20f, 0.85f, 0.70f, 1.0f}, 5.0f, 0.0f);

                    if (dc->hovering) {
                        const PointF p = dc->cursor;
                        const Color guide{1.0f, 0.72f, 0.24f, 0.78f};
                        ctx.draw_line(PointF{p.x, 0.0f}, PointF{p.x, sz.y}, guide, 1.0f);
                        ctx.draw_line(PointF{0.0f, p.y}, PointF{sz.x, p.y}, guide, 1.0f);
                        char coord[48];
                        std::snprintf(coord, sizeof(coord), "(%.0f, %.0f)", p.x, p.y);
                        ctx.draw_box(Rect::from_xywh(std::min(p.x + 10.0f, sz.x - 92.0f),
                                                     std::max(6.0f, p.y - 26.0f), 84.0f, 22.0f),
                                     Color{0.05f, 0.07f, 0.12f, 0.88f},
                                     Color{1.0f, 0.72f, 0.24f, 0.65f}, 4.0f, 1.0f);
                        ctx.draw_text(coord,
                                      PointF{std::min(p.x + 16.0f, sz.x - 86.0f), std::max(9.0f, p.y - 23.0f)},
                                      11.5f, theme.colors.text_primary);
                    }
                })
                .on_pointer_hover([dc](const PointerEvent& ev, Vec2) {
                    dc->hovering = true;
                    dc->cursor = ev.local_position;
                    char buf[96];
                    std::snprintf(buf, sizeof(buf), "输出：实时准星坐标 x=%.1f, y=%.1f | 指针方位角 %.0f°",
                                  ev.local_position.x, ev.local_position.y, dc->phase_deg);
                    dc->hover_text.set(buf);
                    dc->revision.set(dc->revision.get() + 1);
                })
                .on_pointer_exit([dc]() {
                    dc->hovering = false;
                    dc->hover_text.set("输出：指针已移出画布区域（指针方位角 " +
                                       std::to_string(static_cast<int>(dc->phase_deg)) + "°）");
                    dc->revision.set(dc->revision.get() + 1);
                })
                .bind(&RenderCanvas::set_revision, dc->revision),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, dc->hover_text)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                TextBlock("雷达角").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                Slider(30.0f)
                    .range(0.0f, 360.0f)
                    .step(15.0f)
                    .width(140.0f)
                    .on_change([dc](float deg) {
                        dc->phase_deg = deg;
                        dc->hover_text.set("输出：指针方位角 " + std::to_string(static_cast<int>(deg)) + "°");
                        dc->revision.set(dc->revision.get() + 1);
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Canvas()
    .height(176.0f)
    .corner_radius(8.0f)
    .cursor(CursorShape::Crosshair)
    .on_paint([dc](PaintContext& ctx, Vec2 sz) {
        const Theme& theme = ThemeContext::current();
        ctx.draw_linear_gradient(Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y),
                                 Color{0.08f, 0.14f, 0.24f, 0.55f},
                                 Color{0.12f, 0.08f, 0.22f, 0.55f},
                                 PointF{0.0f, 0.0f}, PointF{sz.x, sz.y});

        const PointF c{sz.x * 0.5f, sz.y * 0.5f};
        const float base_r = std::min(sz.x, sz.y) * 0.34f;
        for (int ring = 1; ring <= 3; ++ring) {
            const float rr = base_r * static_cast<float>(ring) / 3.0f;
            ctx.draw_rect(Rect::from_xywh(c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f),
                          Color{0.35f, 0.72f, 1.0f, 0.24f}, rr, 1.2f);
        }

        const float rad = dc->phase_deg * 3.14159265f / 180.0f;
        const PointF tip{c.x + std::cos(rad) * base_r, c.y + std::sin(rad) * base_r};
        ctx.draw_line(c, tip, Color{0.20f, 0.85f, 0.70f, 0.95f}, 2.4f);
        ctx.draw_rect(Rect::from_xywh(tip.x - 5.0f, tip.y - 5.0f, 10.0f, 10.0f),
                      Color{0.20f, 0.85f, 0.70f, 1.0f}, 5.0f, 0.0f);

        if (dc->hovering) {
            const PointF p = dc->cursor;
            const Color guide{1.0f, 0.72f, 0.24f, 0.78f};
            ctx.draw_line(PointF{p.x, 0.0f}, PointF{p.x, sz.y}, guide, 1.0f);
            ctx.draw_line(PointF{0.0f, p.y}, PointF{sz.x, p.y}, guide, 1.0f);
            char coord[48];
            std::snprintf(coord, sizeof(coord), "(%.0f, %.0f)", p.x, p.y);
            ctx.draw_box(Rect::from_xywh(std::min(p.x + 10.0f, sz.x - 92.0f),
                                         std::max(6.0f, p.y - 26.0f), 84.0f, 22.0f),
                         Color{0.05f, 0.07f, 0.12f, 0.88f},
                         Color{1.0f, 0.72f, 0.24f, 0.65f}, 4.0f, 1.0f);
            ctx.draw_text(coord,
                          PointF{std::min(p.x + 16.0f, sz.x - 86.0f), std::max(9.0f, p.y - 23.0f)},
                          11.5f, theme.colors.text_primary);
        }
    })
    .on_pointer_hover([dc](const PointerEvent& ev, Vec2) {
        dc->hovering = true;
        dc->cursor = ev.local_position;
        char buf[96];
        std::snprintf(buf, sizeof(buf), "输出：实时准星坐标 x=%.1f, y=%.1f | 指针方位角 %.0f°",
                      ev.local_position.x, ev.local_position.y, dc->phase_deg);
        dc->hover_text.set(buf);
        dc->revision.set(dc->revision.get() + 1);
    })
    .on_pointer_exit([dc]() {
        dc->hovering = false;
        dc->hover_text.set("输出：指针已移出画布区域（指针方位角 " +
                           std::to_string(static_cast<int>(dc->phase_deg)) + "°）");
        dc->revision.set(dc->revision.get() + 1);
    })
    .bind(&RenderCanvas::set_revision, dc->revision))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
