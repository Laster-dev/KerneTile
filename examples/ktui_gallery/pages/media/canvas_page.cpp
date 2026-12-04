#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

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

// 将单张 R8 蒙版合成到 RGBA8 离屏画布缓冲（支持正常绘制与真透明橡皮擦）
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

// ==================== Canvas 自由绘图板展示页 ====================
WidgetPtr build_canvas_page(GalleryApp& app) {
    struct CanvasPageState {
        Property<int> tool_idx{0};
        Property<int> color_idx{0};
        Property<float> stroke_width{3.0f};
        Property<std::string> width_label{"画笔粗细: 3 px"};
        Property<std::string> status_text{"在下方画布中按住鼠标左键即可自由绘图（支持画笔 / 直线 / 矩形 / 圆形 / 橡皮擦）"};
        Property<uint64_t> revision{0};

        std::vector<DrawShape> shapes;
        DrawShape active_shape;
        bool drawing{false};
        bool show_grid{true};

        // 独立 RGBA8 离屏画布缓冲（通过 draw_image 原地覆写，彻底杜绝 R8 图集溢出频闪）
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
                {0.16f, 0.60f, 0.98f, 1.0f}, // 蓝色
                {0.10f, 0.76f, 0.64f, 1.0f}, // 青绿
                {0.62f, 0.44f, 0.96f, 1.0f}, // 紫色
                {0.96f, 0.64f, 0.16f, 1.0f}, // 琥珀
                {0.94f, 0.32f, 0.44f, 1.0f}, // 玫红
                {0.92f, 0.94f, 0.98f, 1.0f}  // 纯白
            };
            return kColors[std::clamp(color_idx.get(), 0, 5)];
        }

        void bump(bool full_rebuild) {
            if (full_rebuild) committed_dirty = true;
            composite_dirty = true;
            revision.set(revision.get() + 1);
            status_text.set("已绘制图元: " + std::to_string(shapes.size()) + " 条 | 拖动即可继续创作");
        }
    };

    auto st = std::make_shared<CanvasPageState>();
    st->texture_key ^= reinterpret_cast<uintptr_t>(st.get());

    // 预置一条示范正弦彩带，让画布打开时不是完全空白（用户可随时清空）
    {
        DrawShape wave{};
        wave.tool = DrawTool::Pen;
        wave.color = Color{0.16f, 0.60f, 0.98f, 0.85f};
        wave.stroke_width = 3.0f;
        for (int i = 0; i <= 48; ++i) {
            float t = static_cast<float>(i) / 48.0f;
            wave.points.push_back(PointF{48.0f + t * 340.0f, 190.0f + std::sin(t * 6.28318f * 1.5f) * 52.0f});
        }
        st->shapes.push_back(std::move(wave));
    }

    auto make_color_btn = [st](int idx, const char* label) -> WidgetPtr {
        return Button {
            .text = label,
            .variant = ButtonVariant::Subtle,
            .on_click = [st, idx]() {
                st->color_idx.set(idx);
                if (st->tool_idx.get() == static_cast<int>(DrawTool::Eraser)) {
                    st->tool_idx.set(static_cast<int>(DrawTool::Pen));
                }
            }
        };
    };

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 14.0f,
        .children = {
            app.make_page_title("Canvas 自由绘图画布", 22.0f),
            app.make_muted("框架内置 Canvas 控件：提供独立硬件裁剪画布与完整指针事件流，采用贝塞尔平滑与原地 RGBA8 离屏合成，支持丝滑手绘、几何图形与真透明橡皮擦。", 12.5f),

            // 工具栏卡片
            app.make_card(VStack {
                .align_items = AlignItems::Stretch,
                .spacing = 10.0f,
                .children = {
                    Wrap {
                        .spacing = 10.0f,
                        .run_spacing = 8.0f,
                        .children = {
                            SegmentedControl {
                                .items = {
                                    SegmentedItem{ .label = "画笔" },
                                    SegmentedItem{ .label = "直线" },
                                    SegmentedItem{ .label = "矩形" },
                                    SegmentedItem{ .label = "圆形" },
                                    SegmentedItem{ .label = "橡皮擦" }
                                },
                                .on_change = [st](int idx) {
                                    st->tool_idx.set(idx);
                                }
                            }.bind_two_way(st->tool_idx),
                            Button {
                                .text = "撤销",
                                .variant = ButtonVariant::Standard,
                                .on_click = [st]() {
                                    if (!st->shapes.empty()) {
                                        st->shapes.pop_back();
                                        st->bump(true);
                                    }
                                }
                            },
                            Button {
                                .text = "清空画布",
                                .variant = ButtonVariant::Standard,
                                .on_click = [st]() {
                                    st->shapes.clear();
                                    st->drawing = false;
                                    st->bump(true);
                                }
                            }
                        }
                    },
                    HStack {
                        .align_items = AlignItems::Center,
                        .spacing = 10.0f,
                        .children = {
                            Text { .text = "画笔颜色:", .font_size = 12.0f, .role = TextRole::Muted },
                            make_color_btn(0, "蓝"),
                            make_color_btn(1, "青"),
                            make_color_btn(2, "紫"),
                            make_color_btn(3, "橙"),
                            make_color_btn(4, "红"),
                            make_color_btn(5, "白"),
                            Spacer {},
                            Text { .font_size = 12.0f }.bind(&RenderText::set_text, st->width_label).bind(&RenderText::set_color, app.muted_text),
                            Box {
                                .width = 140.0f,
                                .child = Slider {
                                    .min_value = 1.0f,
                                    .max_value = 16.0f,
                                    .step = 1.0f,
                                    .on_change = [st](float v) {
                                        st->width_label.set("画笔粗细: " + std::to_string(static_cast<int>(std::lround(v))) + " px");
                                    }
                                }.bind_two_way(st->stroke_width)
                            }
                        }
                    }
                }
            }),

            // 框架内置 Canvas 交互绘图区
            Canvas {
                .height = 380.0f,
                .corner_radius = 10.0f,
                .cursor = CursorShape::Crosshair,
                .on_paint = [st](PaintContext& ctx, Vec2 sz) {
                    const Theme& theme = ThemeContext::current();

                    // 淡雅辅助参考网格（位于透明离屏画布下方，橡皮擦不会擦坏网格）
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
                },
                .on_pointer_down = [st](const PointerEvent& ev, Vec2) {
                    if (ev.button != PointerButton::Primary) return;
                    st->drawing = true;
                    st->active_shape = DrawShape{};
                    st->active_shape.tool = static_cast<DrawTool>(std::clamp(st->tool_idx.get(), 0, 4));
                    st->active_shape.color = st->current_color();
                    st->active_shape.stroke_width = st->stroke_width.get();
                    st->active_shape.points.push_back(ev.local_position);
                    st->composite_dirty = true;
                },
                .on_pointer_move = [st](const PointerEvent& ev, Vec2) {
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
                },
                .on_pointer_up = [st](const PointerEvent& ev, Vec2) {
                    if (!st->drawing) return;
                    if (st->active_shape.tool != DrawTool::Pen && st->active_shape.tool != DrawTool::Eraser) {
                        if (st->active_shape.points.size() == 1) {
                            st->active_shape.points.push_back(ev.local_position);
                        } else {
                            st->active_shape.points.back() = ev.local_position;
                        }
                    }
                    // 增量直接合入已提交缓冲，免去全量重绘所有历史笔画
                    if (st->buf_w > 0 && st->buf_h > 0 && !st->committed_dirty) {
                        rasterize_shape_onto_rgba(st->committed_rgba, st->buf_w, st->buf_h, st->active_shape, st->buf_scale);
                    } else {
                        st->committed_dirty = true;
                    }
                    st->shapes.push_back(std::move(st->active_shape));
                    st->drawing = false;
                    st->bump(false);
                }
            }.bind(&RenderCanvas::set_revision, st->revision),

            Text { .font_size = 12.0f }.bind(&RenderText::set_text, st->status_text).bind(&RenderText::set_color, app.muted_text)
        }
    });
}

} // namespace gallery::pages
