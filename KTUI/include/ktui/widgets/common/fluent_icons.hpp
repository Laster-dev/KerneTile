#pragma once

#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <cmath>

namespace ktui::fluent_icons {

inline constexpr const char* kChevronLeft =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M10.35 3.15a.5.5 0 0 1 0 .7L6.21 8l4.14 4.15a.5.5 0 0 1-.7.7l-4.5-4.5a.5.5 0 0 1 0-.7l4.5-4.5a.5.5 0 0 1 .7 0z'/>"
    "</svg>";

inline constexpr const char* kChevronRight =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M5.65 3.15a.5.5 0 0 1 .7 0l4.5 4.5a.5.5 0 0 1 0 .7l-4.5 4.5a.5.5 0 0 1-.7-.7L9.79 8 5.65 3.85a.5.5 0 0 1 0-.7z'/>"
    "</svg>";

inline constexpr const char* kChevronUp =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M3.15 10.35a.5.5 0 0 1 0-.7l4.5-4.5a.5.5 0 0 1 .7 0l4.5 4.5a.5.5 0 0 1-.7.7L8 6.21l-4.15 4.14a.5.5 0 0 1-.7 0z'/>"
    "</svg>";

inline constexpr const char* kChevronDown =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M3.15 5.65a.5.5 0 0 1 .7 0L8 9.79l4.15-4.14a.5.5 0 0 1 .7.7l-4.5 4.5a.5.5 0 0 1-.7 0l-4.5-4.5a.5.5 0 0 1 0-.7z'/>"
    "</svg>";

inline constexpr const char* kClose =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M3.65 3.65a.5.5 0 0 1 .7 0L8 7.29l3.65-3.64a.5.5 0 0 1 .7.7L8.71 8l3.64 3.65a.5.5 0 0 1-.7.7L8 8.71l-3.65 3.64a.5.5 0 0 1-.7-.7L7.29 8 3.65 4.35a.5.5 0 0 1 0-.7z'/>"
    "</svg>";

inline constexpr const char* kSearch =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M6.5 1C9.54 1 12 3.46 12 6.5C12 7.84 11.52 9.07 10.72 10.02L14.85 14.15C15.05 14.35 15.05 14.66 14.85 14.85C14.66 15.05 14.35 15.05 14.15 14.85L10.02 10.72C9.07 11.52 7.84 12 6.5 12C3.46 12 1 9.54 1 6.5C1 3.46 3.46 1 6.5 1ZM6.5 2C4.01 2 2 4.01 2 6.5C2 8.99 4.01 11 6.5 11C8.99 11 11 8.99 11 6.5C11 4.01 8.99 2 6.5 2Z'/>"
    "</svg>";

inline constexpr const char* kCalendar =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M4 1H5V2H11V1H12V2H13.5C14.33 2 15 2.67 15 3.5V12.5C15 13.33 14.33 14 13.5 14H2.5C1.67 14 1 13.33 1 12.5V3.5C1 2.67 1.67 2 2.5 2H4V1ZM2 5H14V3.5C14 3.22 13.78 3 13.5 3H2.5C2.22 3 2 3.22 2 3.5V5ZM2 6V12.5C2 12.78 2.22 13 2.5 13H13.5C13.78 13 14 12.78 14 12.5V6H2Z'/>"
    "</svg>";

inline constexpr const char* kEye =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M8 3C4.2 3 1.4 5.6 0.6 8C1.4 10.4 4.2 13 8 13C11.8 13 14.6 10.4 15.4 8C14.6 5.6 11.8 3 8 3ZM8 12C4.9 12 2.5 9.9 1.7 8C2.5 6.1 4.9 4 8 4C11.1 4 13.5 6.1 14.3 8C13.5 9.9 11.1 12 8 12ZM8 5.5A2.5 2.5 0 1 0 8 10.5A2.5 2.5 0 0 0 8 5.5ZM8 9.5A1.5 1.5 0 1 1 8 6.5A1.5 1.5 0 0 1 8 9.5Z'/>"
    "</svg>";

inline constexpr const char* kMoreHorizontal =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
    "<path fill='#FFFFFF' d='M4 7a1 1 0 1 1 0 2 1 1 0 0 1 0-2zm4 0a1 1 0 1 1 0 2 1 1 0 0 1 0-2zm4 0a1 1 0 1 1 0 2 1 1 0 0 1 0-2z'/>"
    "</svg>";

inline void draw_centered(PaintContext& ctx, const char* svg_xml, Rect container, float icon_size, Color tint) {
    Rect ir = Rect::from_xywh(
        container.min_x + (container.width() - icon_size) * 0.5f,
        container.min_y + (container.height() - icon_size) * 0.5f,
        icon_size,
        icon_size);
    SvgEngine::draw_svg_xml(ctx, svg_xml, ir, tint);
}

inline void draw_icon(PaintContext& ctx, std::string_view icon_src, Rect container, float icon_size, Color tint) {
    if (icon_src.empty()) return;
    Rect ir = Rect::from_xywh(
        container.min_x + (container.width() - icon_size) * 0.5f,
        container.min_y + (container.height() - icon_size) * 0.5f,
        icon_size,
        icon_size);
    if (icon_src.front() == '<') {
        SvgEngine::draw_svg_xml(ctx, icon_src, ir, tint);
    } else if (icon_src.size() >= 4 && icon_src.substr(icon_src.size() - 4) == ".svg") {
        SvgEngine::draw_svg_file(ctx, std::string(icon_src), ir, tint);
    } else {
        SvgEngine::draw_svg_path(ctx, icon_src, 24.0f, 24.0f, ir, tint);
    }
}

} // namespace ktui::fluent_icons
