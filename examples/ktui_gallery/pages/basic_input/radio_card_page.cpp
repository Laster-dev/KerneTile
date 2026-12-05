#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        Text(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

} // namespace

// ==================== RadioCard ====================
WidgetPtr build_radio_card_page(GalleryApp& app) {
    static const char* kPowerModes[] = {"节能模式", "均衡模式", "高性能模式"};
    static const char* kScales[]     = {"100% 标准", "150% 清晰", "200% 超清", "300% 已禁用"};

    auto power_status = std::make_shared<Property<std::string>>(
        std::string("输出：") + kPowerModes[std::clamp(app.radio_card_val.get(), 0, 2)]);

    auto scale_val = std::make_shared<Property<int>>(1);
    auto scale_status = std::make_shared<Property<std::string>>("输出：150% 清晰");

    return app.make_scroll_page(VStack {
        page_header(app, "单选卡片 (RadioCard)",
                    "图标化大卡片单选组件，支持自定义矢量绘制图标或文本徽标、悬停揭示光效与双向绑定，适合电源模式或模板选择。"),

        ControlExample {
            .title = "自定义矢量图标单选卡片组",
            .content = RadioCardGroup {
                RadioCardOption("节能", 0)
                    .icon_painter([](PaintContext& ctx, Rect r, Color col) {
                        float cx = std::round(r.min_x + r.width() * 0.5f);
                        float cy = std::round(r.min_y + r.height() * 0.5f);
                        ctx.draw_rect(Rect::from_xywh(cx - 7.0f, cy - 7.0f, 14.0f, 14.0f), col, 7.0f, 1.6f);
                        ctx.draw_line(PointF{cx, cy - 3.5f}, PointF{cx, cy + 3.5f}, col, 1.6f);
                    }),
                RadioCardOption("均衡", 1)
                    .icon_painter([](PaintContext& ctx, Rect r, Color col) {
                        float cx = std::round(r.min_x + r.width() * 0.5f);
                        float cy = std::round(r.min_y + r.height() * 0.5f);
                        ctx.draw_rect(Rect::from_xywh(cx - 8.0f, cy - 5.0f, 16.0f, 10.0f), col, 3.0f, 1.6f);
                        ctx.draw_rect(Rect::from_xywh(cx - 3.0f, cy - 2.0f, 6.0f, 4.0f), col, 1.0f, 0.0f);
                    }),
                RadioCardOption("性能", 2)
                    .icon_painter([](PaintContext& ctx, Rect r, Color col) {
                        float cx = std::round(r.min_x + r.width() * 0.5f);
                        float cy = std::round(r.min_y + r.height() * 0.5f);
                        ctx.draw_line(PointF{cx + 1.5f, cy - 8.0f}, PointF{cx - 4.5f, cy + 0.5f}, col, 1.8f);
                        ctx.draw_line(PointF{cx - 4.5f, cy + 0.5f}, PointF{cx + 1.0f, cy + 0.5f}, col, 1.8f);
                        ctx.draw_line(PointF{cx + 1.0f, cy + 0.5f}, PointF{cx - 1.5f, cy + 8.0f}, col, 1.8f);
                    })
            }
            .tile_size(96.0f, 74.0f)
            .on_change([power_status](int v) {
                if (v >= 0 && v < 3) {
                    power_status->set(std::string("输出：") + kPowerModes[v]);
                }
            })
            .bind_two_way(app.radio_card_val),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, power_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(RadioCardGroup {
    RadioCardOption("节能", 0)
        .icon_painter([](PaintContext& ctx, Rect r, Color col) {
            float cx = std::round(r.min_x + r.width() * 0.5f);
            float cy = std::round(r.min_y + r.height() * 0.5f);
            ctx.draw_rect(Rect::from_xywh(cx - 7.0f, cy - 7.0f, 14.0f, 14.0f), col, 7.0f, 1.6f);
            ctx.draw_line(PointF{cx, cy - 3.5f}, PointF{cx, cy + 3.5f}, col, 1.6f);
        }),
    RadioCardOption("均衡", 1)
        .icon_painter([](PaintContext& ctx, Rect r, Color col) {
            float cx = std::round(r.min_x + r.width() * 0.5f);
            float cy = std::round(r.min_y + r.height() * 0.5f);
            ctx.draw_rect(Rect::from_xywh(cx - 8.0f, cy - 5.0f, 16.0f, 10.0f), col, 3.0f, 1.6f);
            ctx.draw_rect(Rect::from_xywh(cx - 3.0f, cy - 2.0f, 6.0f, 4.0f), col, 1.0f, 0.0f);
        }),
    RadioCardOption("性能", 2)
        .icon_painter([](PaintContext& ctx, Rect r, Color col) {
            float cx = std::round(r.min_x + r.width() * 0.5f);
            float cy = std::round(r.min_y + r.height() * 0.5f);
            ctx.draw_line(PointF{cx + 1.5f, cy - 8.0f}, PointF{cx - 4.5f, cy + 0.5f}, col, 1.8f);
            ctx.draw_line(PointF{cx - 4.5f, cy + 0.5f}, PointF{cx + 1.0f, cy + 0.5f}, col, 1.8f);
            ctx.draw_line(PointF{cx + 1.0f, cy + 0.5f}, PointF{cx - 1.5f, cy + 8.0f}, col, 1.8f);
        })
}
.tile_size(96.0f, 74.0f)
.on_change([power_status](int v) {
    if (v >= 0 && v < 3) {
        power_status->set(std::string("输出：") + kPowerModes[v]);
    }
})
.bind_two_way(app.radio_card_val))"
        },

        ControlExample {
            .title = "文本徽标单选卡片组（含禁用项）",
            .content = RadioCardGroup {
                RadioCardOption("标准", 0).icon_text("1x"),
                RadioCardOption("清晰", 1).icon_text("1.5x"),
                RadioCardOption("超清", 2).icon_text("2x"),
                RadioCardOption("已禁用", 3).icon_text("3x").disabled(true)
            }
            .spacing(10.0f)
            .tile_size(84.0f, 66.0f)
            .on_change([scale_status](int v) {
                if (v >= 0 && v < 4) {
                    scale_status->set(std::string("输出：") + kScales[v]);
                }
            })
            .bind_two_way(scale_val),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, scale_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(RadioCardGroup {
    RadioCardOption("标准", 0).icon_text("1x"),
    RadioCardOption("清晰", 1).icon_text("1.5x"),
    RadioCardOption("超清", 2).icon_text("2x"),
    RadioCardOption("已禁用", 3).icon_text("3x").disabled(true)
}
.spacing(10.0f)
.tile_size(84.0f, 66.0f)
.on_change([scale_status](int v) {
    if (v >= 0 && v < 4) {
        scale_status->set(std::string("输出：") + kScales[v]);
    }
})
.bind_two_way(scale_val))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
