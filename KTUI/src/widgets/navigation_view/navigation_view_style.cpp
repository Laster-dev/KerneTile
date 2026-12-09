#include <ktui/widgets/navigation_view/navigation_view_style.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/scroll/scrollable_controller.hpp>
#include <algorithm>

namespace ktui {

ResolvedNavigationViewStyle NavigationViewStyleResolver::resolve(const Theme& theme) {
    ResolvedNavigationViewStyle s;
    if (theme.is_dark) {
        s.pane_bg                = Color::transparent();
        s.pane_overlay_bg        = Color{36.0f / 255.0f, 38.0f / 255.0f, 44.0f / 255.0f, 0.82f};
        s.pane_overlay_border    = Color{1.0f, 1.0f, 1.0f, 0.09f};
        s.pane_overlay_shadow    = Color{0.0f, 0.0f, 0.0f, 0.42f};
        s.content_surface_bg     = Color{1.0f, 1.0f, 1.0f, 0.032f};
        s.content_surface_border = Color{1.0f, 1.0f, 1.0f, 0.065f};

        s.item_hover_bg          = Color{1.0f, 1.0f, 1.0f, 0.0605f};
        s.item_pressed_bg        = Color{1.0f, 1.0f, 1.0f, 0.0419f};
        s.item_selected_bg       = Color{1.0f, 1.0f, 1.0f, 0.0605f};
        s.item_text              = Color{1.0f, 1.0f, 1.0f, 0.92f};
        s.item_selected_text     = Color{1.0f, 1.0f, 1.0f, 1.0f};
        s.item_disabled_text     = Color{1.0f, 1.0f, 1.0f, 0.36f};
        s.icon_color             = Color{1.0f, 1.0f, 1.0f, 0.85f};
        s.icon_selected_color    = Color{1.0f, 1.0f, 1.0f, 1.0f};
        s.header_text            = Color{1.0f, 1.0f, 1.0f, 0.56f};
        s.separator_color        = Color{1.0f, 1.0f, 1.0f, 0.08f};
        s.accent_pill            = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}; // #60CDFF
        s.badge_bg               = Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f};
        s.badge_text             = Color{0.05f, 0.08f, 0.12f, 1.0f};
        s.page_header_text       = Color{1.0f, 1.0f, 1.0f, 0.96f};
    } else {
        s.pane_bg                = Color::transparent();
        s.pane_overlay_bg        = Color{248.0f / 255.0f, 249.0f / 255.0f, 252.0f / 255.0f, 0.84f};
        s.pane_overlay_border    = Color{0.0f, 0.0f, 0.0f, 0.09f};
        s.pane_overlay_shadow    = Color{0.0f, 0.0f, 0.0f, 0.16f};
        s.content_surface_bg     = Color{1.0f, 1.0f, 1.0f, 0.55f};
        s.content_surface_border = Color{0.0f, 0.0f, 0.0f, 0.065f};

        s.item_hover_bg          = Color{0.0f, 0.0f, 0.0f, 0.038f};
        s.item_pressed_bg        = Color{0.0f, 0.0f, 0.0f, 0.025f};
        s.item_selected_bg       = Color{0.0f, 0.0f, 0.0f, 0.042f};
        s.item_text              = Color{0.0f, 0.0f, 0.0f, 0.88f};
        s.item_selected_text     = Color{0.0f, 0.0f, 0.0f, 0.96f};
        s.item_disabled_text     = Color{0.0f, 0.0f, 0.0f, 0.36f};
        s.icon_color             = Color{0.0f, 0.0f, 0.0f, 0.78f};
        s.icon_selected_color    = Color{0.0f, 0.0f, 0.0f, 0.95f};
        s.header_text            = Color{0.0f, 0.0f, 0.0f, 0.54f};
        s.separator_color        = Color{0.0f, 0.0f, 0.0f, 0.08f};
        s.accent_pill            = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};            // #005FB8
        s.badge_bg               = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
        s.badge_text             = Color::white();
        s.page_header_text       = Color{0.0f, 0.0f, 0.0f, 0.92f};
    }
    return s;
}

void NavigationViewStyleResolver::paint_settings_gear(PaintContext& ctx, Rect r, Color col, float angle_rad, float scale) {
    if (col.a <= 0.001f) return;
    // Microsoft Fluent UI System Icons (Settings 24 Regular) SVG Path
    static constexpr const char* kSettingsSvgPath =
        "M12.012 2.25c.734.008 1.465.093 2.182.253a.75.75 0 0 1 .582.649l.17 1.527a1.384 1.384 0 0 0 1.927 1.116l1.401-.615a.75.75 0 0 1 .85.174 9.792 9.792 0 0 1 2.204 3.792.75.75 0 0 1-.271.825l-1.242.916a1.381 1.381 0 0 0 0 2.226l1.243.915a.75.75 0 0 1 .272.826 9.797 9.797 0 0 1-2.204 3.792.75.75 0 0 1-.848.175l-1.407-.617a1.38 1.38 0 0 0-1.926 1.114l-.169 1.526a.75.75 0 0 1-.572.647 9.518 9.518 0 0 1-4.406 0 .75.75 0 0 1-.572-.647l-.168-1.524a1.382 1.382 0 0 0-1.926-1.11l-1.406.616a.75.75 0 0 1-.849-.175 9.798 9.798 0 0 1-2.204-3.796.75.75 0 0 1 .272-.826l1.243-.916a1.38 1.38 0 0 0 0-2.226l-1.243-.914a.75.75 0 0 1-.271-.826 9.793 9.793 0 0 1 2.204-3.792.75.75 0 0 1 .85-.174l1.4.615a1.387 1.387 0 0 0 1.93-1.118l.17-1.526a.75.75 0 0 1 .583-.65c.717-.159 1.45-.243 2.201-.252Zm0 1.5a9.135 9.135 0 0 0-1.354.117l-.109.977A2.886 2.886 0 0 1 6.525 7.17l-.898-.394a8.293 8.293 0 0 0-1.348 2.317l.798.587a2.881 2.881 0 0 1 0 4.643l-.799.588c.32.842.776 1.626 1.348 2.322l.905-.397a2.882 2.882 0 0 1 4.017 2.318l.11.984c.889.15 1.798.15 2.687 0l.11-.984a2.881 2.881 0 0 1 4.018-2.322l.905.396a8.296 8.296 0 0 0 1.347-2.318l-.798-.588a2.881 2.881 0 0 1 0-4.643l.796-.587a8.293 8.293 0 0 0-1.348-2.317l-.896.393a2.884 2.884 0 0 1-4.023-2.324l-.11-.976a8.988 8.988 0 0 0-1.333-.117ZM12 8.25a3.75 3.75 0 1 1 0 7.5 3.75 3.75 0 0 1 0-7.5Zm0 1.5a2.25 2.25 0 1 0 0 4.5 2.25 2.25 0 0 0 0-4.5Z";

    Rect dst = r;
    if (std::abs(scale - 1.0f) > 0.005f) {
        float cx = r.min_x + r.width() * 0.5f;
        float cy = r.min_y + r.height() * 0.5f;
        float hw = r.width() * 0.5f * scale;
        float hh = r.height() * 0.5f * scale;
        dst = Rect::from_xywh(cx - hw, cy - hh, hw * 2.0f, hh * 2.0f);
    }
    SvgEngine::draw_svg_path(ctx, kSettingsSvgPath, 24.0f, 24.0f, dst, col, 0.0f, true, angle_rad);
}

void NavigationViewStyleResolver::paint_builtin_icon(PaintContext& ctx, NavigationIcon icon, Rect r, Color col, float angle_rad) {
    if (icon == NavigationIcon::None || col.a <= 0.001f) return;
    if (icon == NavigationIcon::Settings) {
        paint_settings_gear(ctx, r, col, angle_rad, 1.0f);
        return;
    }

    const char* path_d = nullptr;
    switch (icon) {
        case NavigationIcon::Home:
            path_d = "M10.55 2.533a2.25 2.25 0 0 1 2.9 0l6.75 5.695c.508.427.8 1.056.8 1.72v9.802a1.75 1.75 0 0 1-1.75 1.75h-3a1.75 1.75 0 0 1-1.75-1.75v-5a.75.75 0 0 0-.75-.75h-3.5a.75.75 0 0 0-.75.75v5a1.75 1.75 0 0 1-1.75 1.75h-3A1.75 1.75 0 0 1 3 19.75V9.947c0-.663.292-1.292.8-1.72l6.75-5.694Zm1.933 1.147a.75.75 0 0 0-.966 0l-6.75 5.695a.75.75 0 0 0-.267.573v9.802c0 .138.112.25.25.25h3a.25.25 0 0 0 .25-.25v-5a2.25 2.25 0 0 1 2.25-2.25h3.5a2.25 2.25 0 0 1 2.25 2.25v5c0 .138.112.25.25.25h3a.25.25 0 0 0 .25-.25V9.948a.75.75 0 0 0-.267-.573l-6.75-5.695Z";
            break;
        case NavigationIcon::Controls:
            path_d = "M5.25 3A2.25 2.25 0 0 0 3 5.25v4.5A2.25 2.25 0 0 0 5.25 12h4.5A2.25 2.25 0 0 0 12 9.75v-4.5A2.25 2.25 0 0 0 9.75 3h-4.5Zm-.75 2.25a.75.75 0 0 1 .75-.75h4.5a.75.75 0 0 1 .75.75v4.5a.75.75 0 0 1-.75.75h-4.5a.75.75 0 0 1-.75-.75v-4.5ZM14.25 3A2.25 2.25 0 0 0 12 5.25v4.5A2.25 2.25 0 0 0 14.25 12h4.5A2.25 2.25 0 0 0 21 9.75v-4.5A2.25 2.25 0 0 0 18.75 3h-4.5Zm-.75 2.25a.75.75 0 0 1 .75-.75h4.5a.75.75 0 0 1 .75.75v4.5a.75.75 0 0 1-.75.75h-4.5a.75.75 0 0 1-.75-.75v-4.5ZM5.25 12A2.25 2.25 0 0 0 3 14.25v4.5A2.25 2.25 0 0 0 5.25 21h4.5A2.25 2.25 0 0 0 12 18.75v-4.5A2.25 2.25 0 0 0 9.75 12h-4.5Zm-.75 2.25a.75.75 0 0 1 .75-.75h4.5a.75.75 0 0 1 .75.75v4.5a.75.75 0 0 1-.75.75h-4.5a.75.75 0 0 1-.75-.75v-4.5ZM14.25 12A2.25 2.25 0 0 0 12 14.25v4.5A2.25 2.25 0 0 0 14.25 21h4.5A2.25 2.25 0 0 0 21 18.75v-4.5A2.25 2.25 0 0 0 18.75 12h-4.5Zm-.75 2.25a.75.75 0 0 1 .75-.75h4.5a.75.75 0 0 1 .75.75v4.5a.75.75 0 0 1-.75.75h-4.5a.75.75 0 0 1-.75-.75v-4.5Z";
            break;
        case NavigationIcon::Inputs:
            path_d = "M4.75 5A2.75 2.75 0 0 0 2 7.75v8.5A2.75 2.75 0 0 0 4.75 19h14.5A2.75 2.75 0 0 0 22 16.25v-8.5A2.75 2.75 0 0 0 19.25 5H4.75ZM3.5 7.75c0-.69.56-1.25 1.25-1.25h14.5c.69 0 1.25.56 1.25 1.25v8.5c0 .69-.56 1.25-1.25 1.25H4.75c-.69 0-1.25-.56-1.25-1.25v-8.5ZM6.75 9a.75.75 0 0 0 0 1.5h6.5a.75.75 0 0 0 0-1.5h-6.5Zm0 4.5a.75.75 0 0 0 0 1.5h4.5a.75.75 0 0 0 0-1.5h-4.5ZM16.5 9a.75.75 0 0 1 .75.75v4.5a.75.75 0 0 1-1.5 0v-4.5A.75.75 0 0 1 16.5 9Z";
            break;
        case NavigationIcon::Progress:
            path_d = "M3 8a.75.75 0 0 1 .75-.75h5.34a3.251 3.251 0 0 1 5.82 0h5.34a.75.75 0 0 1 0 1.5h-5.34a3.251 3.251 0 0 1-5.82 0H3.75A.75.75 0 0 1 3 8Zm9 1.75a1.75 1.75 0 1 0 0-3.5 1.75 1.75 0 0 0 0 3.5ZM3.75 15.25a.75.75 0 0 0 0 1.5h2.34a3.251 3.251 0 0 0 5.82 0h8.34a.75.75 0 0 0 0-1.5h-8.34a3.251 3.251 0 0 0-5.82 0H3.75ZM9 17.75a1.75 1.75 0 1 1 0-3.5 1.75 1.75 0 0 1 0 3.5Z";
            break;
        case NavigationIcon::ComboBox:
            path_d = "M5.25 4A2.25 2.25 0 0 0 3 6.25v11.5A2.25 2.25 0 0 0 5.25 20h13.5A2.25 2.25 0 0 0 21 17.75V6.25A2.25 2.25 0 0 0 18.75 4H5.25Zm-.75 2.25a.75.75 0 0 1 .75-.75h13.5a.75.75 0 0 1 .75.75v11.5a.75.75 0 0 1-.75.75H5.25a.75.75 0 0 1-.75-.75V6.25Zm3.25 3a.75.75 0 0 0 0 1.5h5.5a.75.75 0 0 0 0-1.5h-5.5Zm0 4a.75.75 0 0 0 0 1.5h5.5a.75.75 0 0 0 0-1.5h-5.5Zm8.03-2.53a.75.75 0 0 1 1.06 0l.97.97a.75.75 0 0 1 0 1.06l-.97.97a.75.75 0 1 1-1.06-1.06l.44-.44-.44-.44a.75.75 0 0 1 0-1.06Z";
            break;
        case NavigationIcon::Layout:
            path_d = "M5.25 4A2.25 2.25 0 0 0 3 6.25v11.5A2.25 2.25 0 0 0 5.25 20h13.5A2.25 2.25 0 0 0 21 17.75V6.25A2.25 2.25 0 0 0 18.75 4H5.25Zm-.75 2.25a.75.75 0 0 1 .75-.75H8.5v13H5.25a.75.75 0 0 1-.75-.75V6.25Zm5.5 12.25v-13h8.75a.75.75 0 0 1 .75.75v11.5a.75.75 0 0 1-.75.75H10Z";
            break;
        case NavigationIcon::Palette:
            path_d = "M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10c1.38 0 2.5-1.12 2.5-2.5 0-.61-.23-1.17-.6-1.6-.36-.42-.58-.96-.58-1.55 0-1.24 1.01-2.25 2.25-2.25H17c2.76 0 5-2.24 5-5 0-3.87-4.48-7.1-10-7.1Zm-5.5 9a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Zm3-4a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Zm5 0a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Zm3 4a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Z";
            break;
        case NavigationIcon::Info:
            path_d = "M12 2c5.523 0 10 4.477 10 10s-4.477 10-10 10S2 17.523 2 12 6.477 2 12 2Zm0 1.5a8.5 8.5 0 1 0 0 17 8.5 8.5 0 0 0 0-17Zm0 6.75a.75.75 0 0 1 .75.75v5.5a.75.75 0 0 1-1.5 0V11a.75.75 0 0 1 .75-.75Zm0-3.25a1 1 0 1 1 0 2 1 1 0 0 1 0-2Z";
            break;
        case NavigationIcon::Star:
            path_d = "M10.788 3.103c.495-1.004 1.926-1.004 2.421 0l2.358 4.777 5.273.766c1.107.161 1.549 1.522.748 2.303l-3.816 3.72.901 5.25c.19 1.103-.968 1.944-1.959 1.424l-4.716-2.48-4.715 2.48c-.99.52-2.148-.32-1.96-1.424l.901-5.25-3.815-3.72c-.801-.78-.359-2.142.748-2.303L8.43 7.88l2.358-4.777Z";
            break;
        case NavigationIcon::Search:
            path_d = "M10 2.5a7.5 7.5 0 0 1 5.964 12.05l4.743 4.743a.75.75 0 0 1-1.06 1.06l-4.743-4.742A7.5 7.5 0 1 1 10 2.5Zm0 1.5a6 6 0 1 0 0 12 6 6 0 0 0 0-12Z";
            break;
        case NavigationIcon::Folder:
            path_d = "M4.25 4A2.25 2.25 0 0 0 2 6.25v11.5A2.25 2.25 0 0 0 4.25 20h15.5A2.25 2.25 0 0 0 22 17.75V8.75A2.25 2.25 0 0 0 19.75 6.5h-7.03l-1.9-1.9A2.25 2.25 0 0 0 9.23 4H4.25Zm-.75 2.25a.75.75 0 0 1 .75-.75h4.98c.2 0 .39.08.53.22L12.1 8h7.65a.75.75 0 0 1 .75.75v9a.75.75 0 0 1-.75.75H4.25a.75.75 0 0 1-.75-.75V6.25Z";
            break;
        case NavigationIcon::Code:
            path_d = "M8.03 7.47a.75.75 0 0 1 0 1.06L4.56 12l3.47 3.47a.75.75 0 1 1-1.06 1.06l-4-4a.75.75 0 0 1 0-1.06l4-4a.75.75 0 0 1 1.06 0Zm7.94 0a.75.75 0 0 1 1.06 0l4 4a.75.75 0 0 1 0 1.06l-4 4a.75.75 0 1 1-1.06-1.06L19.44 12l-3.47-3.47a.75.75 0 0 1 0-1.06Zm-2.55-2.2a.75.75 0 0 1 .55.9l-2.5 10a.75.75 0 1 1-1.45-.36l2.5-10a.75.75 0 0 1 .9-.54Z";
            break;
        case NavigationIcon::Sparkles:
            path_d = "M12 2.5a.75.75 0 0 1 .71.51l1.62 4.86 4.86 1.62a.75.75 0 0 1 0 1.42l-4.86 1.62-1.62 4.86a.75.75 0 0 1-1.42 0l-1.62-4.86-4.86-1.62a.75.75 0 0 1 0-1.42l4.86-1.62 1.62-4.86A.75.75 0 0 1 12 2.5Zm0 3.12-1.06 3.18a.75.75 0 0 1-.47.47L7.29 10.33l3.18 1.06a.75.75 0 0 1 .47.47L12 15.04l1.06-3.18a.75.75 0 0 1 .47-.47l3.18-1.06-3.18-1.06a.75.75 0 0 1-.47-.47L12 5.62Z";
            break;
        case NavigationIcon::BasicInput:
            // Checkbox Checked 24 Regular (WinUI 3 Gallery: Basic input)
            path_d = "M5.25 3A2.25 2.25 0 0 0 3 5.25v13.5A2.25 2.25 0 0 0 5.25 21h13.5A2.25 2.25 0 0 0 21 18.75V5.25A2.25 2.25 0 0 0 18.75 3H5.25Zm-.75 2.25a.75.75 0 0 1 .75-.75h13.5a.75.75 0 0 1 .75.75v13.5a.75.75 0 0 1-.75.75H5.25a.75.75 0 0 1-.75-.75V5.25Zm12.28 3.22a.75.75 0 0 1 0 1.06l-5.75 5.75a.75.75 0 0 1-1.06 0l-2.75-2.75a.75.75 0 1 1 1.06-1.06l2.22 2.22 5.22-5.22a.75.75 0 0 1 1.06 0Z";
            break;
        case NavigationIcon::Collections:
            // Grid 3x3 24 Regular (WinUI 3 Gallery: Collections)
            path_d = "M5.25 3A2.25 2.25 0 0 0 3 5.25v13.5A2.25 2.25 0 0 0 5.25 21h13.5A2.25 2.25 0 0 0 21 18.75V5.25A2.25 2.25 0 0 0 18.75 3H5.25Zm-.75 2.25a.75.75 0 0 1 .75-.75H8.5v4h-4v-3.25Zm5.5-.75h4v4h-4v-4Zm5.5 0h3.25a.75.75 0 0 1 .75.75V8.5h-4v-4Zm4 5.5v4h-4v-4h4Zm0 5.5v3.25a.75.75 0 0 1-.75.75H15.5v-4h4Zm-5.5 4h-4v-4h4v4Zm-5.5 0H5.25a.75.75 0 0 1-.75-.75V15.5h4v4Zm-4-5.5v-4h4v4h-4Zm5.5-4h4v4h-4v-4Z";
            break;
        case NavigationIcon::DateTime:
            // Calendar Clock 24 Regular (WinUI 3 Gallery: Date & time)
            path_d = "M7.75 3a.75.75 0 0 1 .75.75V5h7V3.75a.75.75 0 0 1 1.5 0V5h1.25A2.75 2.75 0 0 1 21 7.75v4.06a6.47 6.47 0 0 0-1.5-.81V9.5h-15v8.75c0 .69.56 1.25 1.25 1.25h5.52c.24.54.56 1.04.95 1.5H5.75A2.75 2.75 0 0 1 3 18.25V7.75A2.75 2.75 0 0 1 5.75 5H7V3.75A.75.75 0 0 1 7.75 3ZM4.5 8h15v-.25c0-.69-.56-1.25-1.25-1.25H5.75c-.69 0-1.25.56-1.25 1.25V8Zm12.5 4a5 5 0 1 1 0 10 5 5 0 0 1 0-10Zm0 1.5a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7Zm0 1a.75.75 0 0 1 .75.75V17h1.25a.75.75 0 0 1 0 1.5H17a.75.75 0 0 1-.75-.75v-2.5a.75.75 0 0 1 .75-.75Z";
            break;
        case NavigationIcon::Dialogs:
            // Chat 24 Regular (WinUI 3 Gallery: Dialogs & flyouts)
            path_d = "M12 3c4.97 0 9 3.694 9 8.25s-4.03 8.25-9 8.25c-1.36 0-2.65-.277-3.81-.773l-3.65.99a.75.75 0 0 1-.915-.92l.95-3.44A7.82 7.82 0 0 1 3 11.25C3 6.694 7.03 3 12 3Zm0 1.5c-4.142 0-7.5 3.022-7.5 6.75 0 1.38.46 2.66 1.25 3.73a.75.75 0 0 1 .119.644l-.618 2.24 2.4-.65a.75.75 0 0 1 .505.043A7.89 7.89 0 0 0 12 18c4.142 0 7.5-3.022 7.5-6.75S16.142 4.5 12 4.5ZM8.75 9.25h6.5a.75.75 0 0 1 0 1.5h-6.5a.75.75 0 0 1 0-1.5Zm0 3.25h4.5a.75.75 0 0 1 0 1.5h-4.5a.75.75 0 0 1 0-1.5Z";
            break;
        case NavigationIcon::LayoutPanel:
            // Content View / Layout Card 24 Regular (WinUI 3 Gallery: Layout)
            path_d = "M4.75 4A2.75 2.75 0 0 0 2 6.75v10.5A2.75 2.75 0 0 0 4.75 20h14.5A2.75 2.75 0 0 0 22 17.25V6.75A2.75 2.75 0 0 0 19.25 4H4.75ZM3.5 6.75c0-.69.56-1.25 1.25-1.25h14.5c.69 0 1.25.56 1.25 1.25v10.5c0 .69-.56 1.25-1.25 1.25H4.75c-.69 0-1.25-.56-1.25-1.25V6.75ZM6.25 7.5A1.25 1.25 0 0 0 5 8.75v2.5c0 .69.56 1.25 1.25 1.25h3.5c.69 0 1.25-.56 1.25-1.25v-2.5c0-.69-.56-1.25-1.25-1.25h-3.5Zm.25 1.5h3v2h-3V9Zm6.75-1a.75.75 0 0 0 0 1.5h5a.75.75 0 0 0 0-1.5h-5Zm0 3a.75.75 0 0 0 0 1.5h5a.75.75 0 0 0 0-1.5h-5Zm-7.5 3.5a.75.75 0 0 0 0 1.5h12.5a.75.75 0 0 0 0-1.5H5.75Z";
            break;
        case NavigationIcon::Media:
            // Play Box / Media 24 Regular (WinUI 3 Gallery: Media)
            path_d = "M5.25 4A2.25 2.25 0 0 0 3 6.25v11.5A2.25 2.25 0 0 0 5.25 20h13.5A2.25 2.25 0 0 0 21 17.75V6.25A2.25 2.25 0 0 0 18.75 4H5.25Zm-.75 2.25a.75.75 0 0 1 .75-.75h13.5a.75.75 0 0 1 .75.75v11.5a.75.75 0 0 1-.75.75H5.25a.75.75 0 0 1-.75-.75V6.25Zm5.55 2.13a.75.75 0 0 0-1.15.63v5.98a.75.75 0 0 0 1.15.63l4.75-2.99a.75.75 0 0 0 0-1.26l-4.75-2.99Zm.35 1.99 2.59 1.63-2.59 1.63v-3.26Z";
            break;
        case NavigationIcon::MenusToolbars:
            // Save 24 Regular (WinUI 3 Gallery: Menus & toolbars)
            path_d = "M5.25 3A2.25 2.25 0 0 0 3 5.25v13.5A2.25 2.25 0 0 0 5.25 21h13.5A2.25 2.25 0 0 0 21 18.75V7.96a2.25 2.25 0 0 0-.659-1.591l-2.71-2.71A2.25 2.25 0 0 0 16.04 3H5.25ZM4.5 5.25a.75.75 0 0 1 .75-.75H7v4.25A1.75 1.75 0 0 0 8.75 10.5h5.5A1.75 1.75 0 0 0 16 8.75V4.5h.04a.75.75 0 0 1 .53.22l2.71 2.71a.75.75 0 0 1 .22.53v10.79a.75.75 0 0 1-.75.75H17v-5.25A1.75 1.75 0 0 0 15.25 12.5h-6.5A1.75 1.75 0 0 0 7 14.25v5.25H5.25a.75.75 0 0 1-.75-.75V5.25Zm4 9a.25.25 0 0 1 .25-.25h6.5a.25.25 0 0 1 .25.25v5.25h-7v-5.25ZM8.5 4.5h6v4.25a.25.25 0 0 1-.25.25h-5.5a.25.25 0 0 1-.25-.25V4.5Z";
            break;
        case NavigationIcon::Motion:
            // Flash 24 Regular (WinUI 3 Gallery: Motion)
            path_d = "M13.52 2.28a.75.75 0 0 1 .48.7V9h4.25a.75.75 0 0 1 .61 1.19l-7.5 10.5a.75.75 0 0 1-1.36-.44V15H5.75a.75.75 0 0 1-.61-1.19l7.5-10.5a.75.75 0 0 1 .88-.28ZM12.5 5.56 7.21 13.5h3.54a.75.75 0 0 1 .75.75v4.19l5.29-7.94h-3.54a.75.75 0 0 1-.75-.75V5.56Z";
            break;
        case NavigationIcon::Navigation:
            // Navigation Hamburger 24 Regular (WinUI 3 Gallery: Navigation)
            path_d = "M3.75 6a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm0 5.25a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm0 5.25a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Z";
            break;
        case NavigationIcon::Scrolling:
            // Arrow Sort / Up-Down 24 Regular (WinUI 3 Gallery: Scrolling)
            path_d = "M8.25 4.22a.75.75 0 0 1 1.06 0l3 3a.75.75 0 1 1-1.06 1.06L9.5 6.53v12.72a.75.75 0 0 1-1.5 0V6.53L6.25 8.28a.75.75 0 1 1-1.06-1.06l3-3Zm7.5 15.56a.75.75 0 0 1-1.06 0l-3-3a.75.75 0 1 1 1.06-1.06l1.75 1.75V4.75a.75.75 0 0 1 1.5 0v12.72l1.75-1.75a.75.75 0 1 1 1.06 1.06l-3 3Z";
            break;
        case NavigationIcon::System:
            // Laptop 24 Regular (WinUI 3 Gallery: System)
            path_d = "M5.75 5A2.25 2.25 0 0 0 3.5 7.25v8.5A2.25 2.25 0 0 0 5.75 18h12.5a2.25 2.25 0 0 0 2.25-2.25v-8.5A2.25 2.25 0 0 0 18.25 5H5.75ZM5 7.25a.75.75 0 0 1 .75-.75h12.5a.75.75 0 0 1 .75.75v8.5a.75.75 0 0 1-.75.75H5.75a.75.75 0 0 1-.75-.75v-8.5Zm-2.25 12a.75.75 0 0 0 0 1.5h18.5a.75.75 0 0 0 0-1.5H2.75Z";
            break;
        case NavigationIcon::Text:
            // Text Font Aa 24 Regular (WinUI 3 Gallery: Text)
            path_d = "M8.81 4.25a.75.75 0 0 1 .7.48l4.25 11a.75.75 0 1 1-1.4.54L11.2 13.25H6.42l-1.16 3.02a.75.75 0 1 1-1.4-.54l4.25-11a.75.75 0 0 1 .7-.48ZM7 11.75h3.62L8.81 7.04 7 11.75Zm10.5-2.5c1.79 0 3 1.09 3 2.85v4.15a.75.75 0 0 1-1.5 0v-.68a2.78 2.78 0 0 1-2.1.88c-1.53 0-2.65-.97-2.65-2.35 0-1.46 1.17-2.32 2.95-2.46l1.8-.14v-.3c0-.95-.61-1.45-1.5-1.45-.75 0-1.35.33-1.65.87a.75.75 0 1 1-1.3-.75c.54-.95 1.61-1.62 2.95-1.62Zm1.5 3.63-1.68.13c-1.02.08-1.57.45-1.57 1.09 0 .6.49 1.05 1.25 1.05 1.15 0 2-.76 2-1.85v-.42Z";
            break;
        case NavigationIcon::Windowing:
            // Window Multiple 24 Regular (WinUI 3 Gallery: Windowing)
            path_d = "M5.25 4A2.25 2.25 0 0 0 3 6.25v9.5A2.25 2.25 0 0 0 5.25 18h1.5v-1.5h-1.5a.75.75 0 0 1-.75-.75V8.5h11v.75h1.5v-3A2.25 2.25 0 0 0 14.75 4H5.25Zm-.75 3V6.25a.75.75 0 0 1 .75-.75h9.5a.75.75 0 0 1 .75.75V7h-11ZM9.25 10A2.25 2.25 0 0 0 7 12.25v6.5A2.25 2.25 0 0 0 9.25 21h9.5A2.25 2.25 0 0 0 21 18.75v-6.5A2.25 2.25 0 0 0 18.75 10h-9.5Zm-.75 2.25a.75.75 0 0 1 .75-.75h9.5a.75.75 0 0 1 .75.75V13h-11v-.75Zm0 2.25h11v4.25a.75.75 0 0 1-.75.75h-9.5a.75.75 0 0 1-.75-.75V14.5Z";
            break;
        default:
            break;
    }

    if (path_d) {
        SvgEngine::draw_svg_path(ctx, path_d, 24.0f, 24.0f, r, col, 0.0f, true, angle_rad);
    }
}

float FluentNavigationViewStyle::get_expand_anim(const std::vector<std::pair<std::string, float>>& anims,
                                                 const std::string& id,
                                                 bool fallback_expanded) noexcept {
    for (const auto& kv : anims) {
        if (kv.first == id) return kv.second;
    }
    return fallback_expanded ? 1.0f : 0.0f;
}

void FluentNavigationViewStyle::on_selection_changed(StyleHost& host) {
    m_page_enter_progress = 0.0f;
    host.request_paint();
}

void FluentNavigationViewStyle::on_settings_activated(StyleHost& host) {
    m_settings_spin_base += 1.5707963f;
    host.request_paint();
}

void FluentNavigationViewStyle::on_scroll_delta(float dscroll) noexcept {
    if (m_pill_initialized && m_pill_in_menu && std::abs(dscroll) > 0.0001f) {
        m_pill_head -= dscroll;
        m_pill_tail -= dscroll;
        m_pill_target_pos -= dscroll;
    }
}

void FluentNavigationViewStyle::reset_pill() noexcept {
    m_pill_initialized = false;
}

bool FluentNavigationViewStyle::tick_visual_animations(float dt, bool settings_hovered) noexcept {
    if (!MotionSettings::animations_enabled()) {
        if (m_pill_initialized) {
            m_pill_head = m_pill_target_pos;
            m_pill_tail = m_pill_target_pos;
            m_pill_size = m_pill_target_size;
        }
        m_settings_gear_angle = m_settings_spin_base + (settings_hovered ? 0.314f : 0.0f);
        m_page_enter_progress = 1.0f;
        return false;
    }
    bool animating = false;

    if (m_pill_initialized) {
        if (std::abs(m_pill_head - m_pill_target_pos) > 0.25f) {
            m_pill_head += (m_pill_target_pos - m_pill_head) * std::min(1.0f, dt * 30.0f);
            animating = true;
        } else {
            m_pill_head = m_pill_target_pos;
        }
        if (std::abs(m_pill_tail - m_pill_target_pos) > 0.25f) {
            m_pill_tail += (m_pill_target_pos - m_pill_tail) * std::min(1.0f, dt * 15.0f);
            animating = true;
        } else {
            m_pill_tail = m_pill_target_pos;
        }
        if (std::abs(m_pill_size - m_pill_target_size) > 0.25f) {
            m_pill_size += (m_pill_target_size - m_pill_size) * std::min(1.0f, dt * 22.0f);
            animating = true;
        } else {
            m_pill_size = m_pill_target_size;
        }
    }

    float gear_target = m_settings_spin_base + (settings_hovered ? 0.314f : 0.0f);
    if (std::abs(m_settings_gear_angle - gear_target) > 0.005f) {
        m_settings_gear_angle += (gear_target - m_settings_gear_angle) * std::min(1.0f, dt * 12.0f);
        animating = true;
    } else {
        m_settings_gear_angle = gear_target;
    }

    if (m_page_enter_progress < 1.0f) {
        m_page_enter_progress = std::min(1.0f, m_page_enter_progress + dt / 0.14f);
        animating = true;
    }

    return animating;
}

void FluentNavigationViewStyle::paint_item_pointer_reveal(PaintContext& ctx,
                                                          const NavigationViewPaintState& state,
                                                          const Theme& theme,
                                                          Rect r,
                                                          float corner_radius,
                                                          bool enabled,
                                                          float alpha_mul) const {
    if (!theme.resolve_pointer_reveal(state.data.enable_pointer_reveal) ||
        !state.has_reveal_cursor || !enabled || r.is_empty() || alpha_mul <= 0.01f) {
        return;
    }
    constexpr float kRevealRadius = 72.0f;
    if (r.max_x < state.reveal_cursor.x - kRevealRadius || r.min_x > state.reveal_cursor.x + kRevealRadius ||
        r.max_y < state.reveal_cursor.y - kRevealRadius || r.min_y > state.reveal_cursor.y + kRevealRadius) {
        return;
    }
    const Color surface = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.085f * alpha_mul}
                                        : Color{0.0f, 0.0f, 0.0f, 0.055f * alpha_mul};
    const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f * alpha_mul}
                                     : Color{0.0f, 0.0f, 0.0f, 0.18f * alpha_mul};
    ctx.draw_pointer_reveal(r, state.reveal_cursor, kRevealRadius, surface, edge, corner_radius, 1.0f);
}

void FluentNavigationViewStyle::paint_content_area(PaintContext& ctx,
                                                   const NavigationViewPaintState& state,
                                                   const ResolvedNavigationViewStyle& style,
                                                   const Theme&) {
    Rect surf = state.content_surface_rect;
    float tl_rad = (state.eff_mode == NavigationPaneDisplayMode::Top ||
                    state.eff_mode == NavigationPaneDisplayMode::LeftMinimal)
        ? 0.0f : style.content_radius;
    ctx.draw_rounded_rect(surf, style.content_surface_bg, tl_rad, 0.0f, 0.0f, 0.0f);

    if (style.content_surface_border.a > 0.001f) {
        if (tl_rad > 0.0f) {
            ctx.push_clip(surf, 0.0f);
            ctx.draw_rounded_rect(
                Rect::from_xywh(surf.min_x, surf.min_y, surf.width() + 4.0f, surf.height() + 4.0f),
                style.content_surface_border,
                tl_rad, 0.0f, 0.0f, 0.0f,
                0.0f, Vec2{0.0f, 0.0f}, 1.0f);
            ctx.pop_clip();
        } else {
            ctx.draw_rect(Rect::from_xywh(surf.min_x, surf.min_y, surf.width(), 1.0f),
                          style.content_surface_border, 0.0f, 0.0f);
        }
    }

    if (!state.data.header.empty()) {
        ctx.draw_text(state.data.header, PointF{std::round(surf.min_x + 24.0f), std::round(surf.min_y + 14.0f)},
                      style.page_header_font_size, style.page_header_text, FontWeight::SemiBold);
    }

    if (state.content_box) {
        Rect body = state.content_body_rect;
        float ease = 1.0f - std::pow(1.0f - m_page_enter_progress, 3.0f);
        float slide_y = std::round((1.0f - ease) * 10.0f);

        const bool clip_tl = state.data.header.empty() && tl_rad > 0.0f;
        ctx.push_clip(body, 0.0f);
        if (clip_tl) {
            ctx.push_clip(Rect::from_xywh(body.min_x, body.min_y, body.width() + tl_rad, body.height() + tl_rad), tl_rad);
        }
        {
            PaintContext::OffsetScope scope(ctx, Vec2{state.content_box->offset().x, state.content_box->offset().y + slide_y});
            state.content_box->paint(ctx);
        }
        if (clip_tl) {
            ctx.pop_clip();
        }
        ctx.pop_clip();
    }
}

void FluentNavigationViewStyle::paint_chrome_button(PaintContext& ctx,
                                                    const NavigationViewPaintState& state,
                                                    const Theme& theme,
                                                    Rect r,
                                                    NavigationChromeButton btn,
                                                    const ResolvedNavigationViewStyle& style,
                                                    bool enabled) const {
    bool hov = (state.hovered_chrome == btn && enabled);
    bool prs = (state.pressed_chrome == btn && enabled);
    if (prs) {
        ctx.draw_rect(r, style.item_pressed_bg, style.item_radius, 0.0f);
    } else if (hov) {
        ctx.draw_rect(r, style.item_hover_bg, style.item_radius, 0.0f);
    }
    paint_item_pointer_reveal(ctx, state, theme, r, style.item_radius, enabled);
    Color col = enabled ? style.icon_color : style.item_disabled_text;
    float cx = std::round(r.min_x + r.width() * 0.5f);
    float cy = std::round(r.min_y + r.height() * 0.5f);

    if (btn == NavigationChromeButton::Back) {
        float ox = prs ? -2.0f : 0.0f;
        ctx.draw_line(PointF{cx - 5.5f + ox, cy}, PointF{cx + 5.5f + ox, cy}, col, 1.3f);
        ctx.draw_line(PointF{cx - 5.5f + ox, cy}, PointF{cx - 1.2f + ox, cy - 4.2f}, col, 1.3f);
        ctx.draw_line(PointF{cx - 5.5f + ox, cy}, PointF{cx - 1.2f + ox, cy + 4.2f}, col, 1.3f);
    } else if (btn == NavigationChromeButton::Toggle) {
        float hw = prs ? 4.8f : 6.0f;
        ctx.draw_line(PointF{cx - hw, cy - 4.0f}, PointF{cx + hw, cy - 4.0f}, col, 1.25f);
        ctx.draw_line(PointF{cx - hw, cy},        PointF{cx + hw, cy},        col, 1.25f);
        ctx.draw_line(PointF{cx - hw, cy + 4.0f}, PointF{cx + hw, cy + 4.0f}, col, 1.25f);
    }
}

void FluentNavigationViewStyle::paint_compact_tooltip(PaintContext& ctx,
                                                      const Theme& theme,
                                                      float pane_w,
                                                      float item_cy,
                                                      const std::string& label,
                                                      const ResolvedNavigationViewStyle& style) const {
    if (label.empty()) return;
    Vec2 ts = TextMeasure::measure(label, 12.0f);
    float tw = std::ceil(ts.x + 18.0f);
    float th = 28.0f;
    float tx = pane_w + 6.0f;
    float ty = std::round(item_cy - th * 0.5f);
    Rect tr = Rect::from_xywh(tx, ty, tw, th);

    ctx.draw_elevation_shadow(tr, 4.0f, theme.is_dark, 16.0f, 1.0f);
    ctx.draw_rect(tr, style.pane_overlay_bg, 4.0f, 0.0f);
    ctx.draw_rect(tr, style.pane_overlay_border, 4.0f, 1.0f);
    ctx.draw_text(label, PointF{std::round(tx + 9.0f), std::round(ty + (th - ts.y) * 0.5f)}, 12.0f, style.item_selected_text);
}

void FluentNavigationViewStyle::paint_left_row(PaintContext& ctx,
                                               const NavigationViewPaintState& state,
                                               const Theme& theme,
                                               Rect r,
                                               const NavigationFlatRow& row,
                                               const ResolvedNavigationViewStyle& style,
                                               bool is_selected,
                                               bool is_hov,
                                               bool is_prs,
                                               float label_alpha) const {
    const auto& item = *row.item;
    if (item.kind() == NavigationItemKind::Separator) {
        ctx.draw_rect(Rect::from_xywh(r.min_x + 8.0f, std::round(r.min_y + r.height() * 0.5f),
                                      std::max(0.0f, r.width() - 16.0f), 1.0f),
                      style.separator_color, 0.0f, 0.0f);
        return;
    }
    if (item.kind() == NavigationItemKind::Header) {
        Color hc = style.header_text;
        hc.a *= label_alpha;
        Vec2 ts = TextMeasure::measure(item.label(), style.header_font_size);
        ctx.draw_text(item.label(), PointF{r.min_x + 12.0f, std::round(r.min_y + (r.height() - ts.y) * 0.5f + 3.0f)},
                      style.header_font_size, hc);
        return;
    }

    if (!item.disabled()) {
        if (is_prs) ctx.draw_rect(r, style.item_pressed_bg, style.item_radius, 0.0f);
        else if (is_hov) ctx.draw_rect(r, style.item_hover_bg, style.item_radius, 0.0f);
        else if (is_selected) ctx.draw_rect(r, style.item_selected_bg, style.item_radius, 0.0f);
    }
    paint_item_pointer_reveal(ctx, state, theme, r, style.item_radius, !item.disabled(), (row.depth > 0) ? label_alpha : 1.0f);

    const float indent = static_cast<float>(row.depth) * 24.0f;
    const float icon_cx = std::round(r.min_x + 20.0f + indent);
    const float icon_cy = std::round(r.min_y + r.height() * 0.5f);
    Rect icon_rect = Rect::from_xywh(icon_cx - 8.0f, icon_cy - 8.0f, 16.0f, 16.0f);
    Color ic = item.disabled() ? style.item_disabled_text
             : (is_selected ? style.icon_selected_color : style.icon_color);

    if (row.is_settings) {
        if (item.icon_painter()) {
            item.icon_painter()(ctx, icon_rect, ic);
        } else {
            float gear_scale = is_prs ? 0.90f : 1.0f;
            NavigationViewStyleResolver::paint_settings_gear(ctx, icon_rect, ic, m_settings_gear_angle, gear_scale);
        }
    } else if (item.icon_painter()) {
        item.icon_painter()(ctx, icon_rect, ic);
    } else if (item.icon() != NavigationIcon::None) {
        NavigationViewStyleResolver::paint_builtin_icon(ctx, item.icon(), icon_rect, ic);
    }

    if (label_alpha < 0.3f) {
        if (!item.badge().empty()) {
            ctx.draw_rect(Rect::from_xywh(icon_cx + 4.0f, icon_cy - 8.0f, 6.0f, 6.0f),
                          style.badge_bg, 3.0f, 0.0f);
        }
        if (!item.children().empty()) {
            Color dot_c = ic; dot_c.a *= 0.6f;
            ctx.draw_line(PointF{r.max_x - 6.0f, icon_cy - 2.0f}, PointF{r.max_x - 4.0f, icon_cy}, dot_c, 1.1f);
            ctx.draw_line(PointF{r.max_x - 4.0f, icon_cy}, PointF{r.max_x - 6.0f, icon_cy + 2.0f}, dot_c, 1.1f);
        }
    }

    if (label_alpha > 0.01f) {
        float right_reserve = 8.0f;
        if (!item.children().empty()) {
            float cx = r.max_x - 14.0f;
            float cy = std::round(r.min_y + r.height() * 0.5f);
            float ef = get_expand_anim(state.expand_anims, item.effective_id(), item.expanded());
            float ang = ef * 3.14159265f;
            float ca = std::cos(ang), sa = std::sin(ang);
            auto rot = [&](float dx, float dy) {
                return PointF{cx + dx * ca - dy * sa, cy + dx * sa + dy * ca};
            };
            Color ch_col = ic;
            ch_col.a *= label_alpha * 0.75f;
            if (ef <= 0.001f || ef >= 0.999f) {
                PaintContext::OffsetScope scope(ctx, Vec2{cx, cy});
                const float dir = (ef >= 0.999f) ? -1.0f : 1.0f;
                Path ch_path;
                ch_path.move_to(-3.2f, -1.6f * dir);
                ch_path.line_to(0.0f, 1.6f * dir);
                ch_path.line_to(3.2f, -1.6f * dir);
                ctx.draw_path_stroke(ch_path, ch_col, 1.2f);
            } else {
                PointF pL = rot(-3.2f, -1.6f);
                PointF pM = rot( 0.0f,  1.6f);
                PointF pR = rot( 3.2f, -1.6f);
                ctx.draw_line(pL, pM, ch_col, 1.2f);
                ctx.draw_line(pM, pR, ch_col, 1.2f);
            }
            right_reserve += 20.0f;
        }

        if (!item.badge().empty()) {
            Vec2 bsz = TextMeasure::measure(item.badge(), 10.5f);
            float bw = std::max(18.0f, std::ceil(bsz.x + 10.0f));
            float bh = 16.0f;
            float bx = std::round(r.max_x - right_reserve - bw);
            float by = std::round(r.min_y + (r.height() - bh) * 0.5f);
            Color bg = style.badge_bg; bg.a *= label_alpha;
            Color bt = style.badge_text; bt.a *= label_alpha;
            ctx.draw_rect(Rect::from_xywh(bx, by, bw, bh), bg, bh * 0.5f, 0.0f);
            ctx.draw_text(item.badge(), PointF{std::round(bx + (bw - bsz.x) * 0.5f), std::round(by + (bh - bsz.y) * 0.5f)}, 10.5f, bt);
            right_reserve += bw + 6.0f;
        }

        float text_x = (item.icon() != NavigationIcon::None || item.icon_painter() || row.is_settings)
            ? (r.min_x + 40.0f + indent)
            : (row.depth > 0 ? (r.min_x + 40.0f + static_cast<float>(row.depth - 1) * 16.0f) : (r.min_x + 14.0f));
        float clip_w = std::max(0.0f, r.max_x - right_reserve - text_x);
        if (clip_w > 2.0f) {
            Color tc = item.disabled() ? style.item_disabled_text
                     : (is_selected ? style.item_selected_text : style.item_text);
            tc.a *= label_alpha;
            Vec2 ts = TextMeasure::measure(item.label(), style.font_size);
            ctx.push_clip(Rect::from_xywh(text_x, r.min_y, clip_w, r.height()), 0.0f);
            ctx.draw_text(item.label(), PointF{std::round(text_x), std::round(r.min_y + (r.height() - ts.y) * 0.5f)}, style.font_size, tc);
            ctx.pop_clip();
        }
    }
}

void FluentNavigationViewStyle::paint_left_pane(PaintContext& ctx,
                                                const NavigationViewPaintState& state,
                                                const ResolvedNavigationViewStyle& style,
                                                const Theme& theme,
                                                StyleHost& host) {
    const float pane_w = state.pane_width;
    const bool overlay = state.is_overlay_pane && state.pane_open_anim > 0.02f;

    if (state.eff_mode == NavigationPaneDisplayMode::LeftMinimal && state.pane_open_anim <= 0.02f) {
        float bx = 4.0f;
        if (state.data.is_back_button_visible) {
            paint_chrome_button(ctx, state, theme, Rect::from_xywh(bx, 4.0f, 40.0f, 36.0f),
                                NavigationChromeButton::Back, style, state.can_go_back);
            bx += 42.0f;
        }
        if (state.data.is_pane_toggle_button_visible) {
            paint_chrome_button(ctx, state, theme, Rect::from_xywh(bx, 4.0f, 40.0f, 36.0f),
                                NavigationChromeButton::Toggle, style, true);
        }
        return;
    }

    Rect pane_rect = Rect::from_xywh(0.0f, 0.0f, pane_w, state.size.y);

    if (overlay) {
        ctx.draw_elevation_shadow(pane_rect, 8.0f, theme.is_dark, 48.0f, state.pane_open_anim, Vec2{1.0f, 0.0f});
        ctx.draw_rounded_rect(pane_rect, style.pane_overlay_bg, 0.0f, 8.0f, 8.0f, 0.0f);
        ctx.draw_rect(Rect::from_xywh(pane_w - 1.0f, 0.0f, 1.0f, state.size.y), style.pane_overlay_border, 0.0f, 0.0f);
    }

    {
        const float cy = 4.0f;
        float title_x = 12.0f;
        if (state.data.is_back_button_visible && state.data.is_pane_toggle_button_visible) {
            if (state.pane_open_anim > 0.35f) {
                paint_chrome_button(ctx, state, theme, Rect::from_xywh(4.0f, cy, 36.0f, 36.0f),
                                    NavigationChromeButton::Back, style, state.can_go_back);
            }
            float tx = 4.0f + 38.0f * state.pane_open_anim;
            float tw = 40.0f - 4.0f * state.pane_open_anim;
            paint_chrome_button(ctx, state, theme, Rect::from_xywh(tx, cy, tw, 36.0f),
                                NavigationChromeButton::Toggle, style, true);
            title_x = 84.0f;
        } else if (state.data.is_back_button_visible) {
            paint_chrome_button(ctx, state, theme, Rect::from_xywh(4.0f, cy, 40.0f, 36.0f),
                                NavigationChromeButton::Back, style, state.can_go_back);
            title_x = 48.0f;
        } else if (state.data.is_pane_toggle_button_visible) {
            paint_chrome_button(ctx, state, theme, Rect::from_xywh(4.0f, cy, 40.0f, 36.0f),
                                NavigationChromeButton::Toggle, style, true);
            title_x = 48.0f;
        }

        if (!state.data.pane_title.empty() && state.pane_open_anim > 0.45f) {
            float ta = std::clamp((state.pane_open_anim - 0.45f) / 0.55f, 0.0f, 1.0f);
            Color tc = style.item_selected_text; tc.a *= ta;
            Vec2 ts = TextMeasure::measure(state.data.pane_title, 13.5f, FontWeight::SemiBold);
            float clip_w = std::max(0.0f, pane_w - title_x - 8.0f);
            if (clip_w > 2.0f) {
                ctx.push_clip(Rect::from_xywh(title_x, cy, clip_w, 36.0f), 0.0f);
                ctx.draw_text(state.data.pane_title, PointF{title_x, std::round(cy + (36.0f - ts.y) * 0.5f)},
                              13.5f, tc, FontWeight::SemiBold);
                ctx.pop_clip();
            }
        }
    }

    if (state.data.is_search_box_visible && state.pane_open_anim > 0.55f && state.search_box) {
        float sy = state.left_search_top;
        float sw = std::max(80.0f, pane_w - 20.0f);
        state.search_box->layout(BoxConstraints::tight(Vec2{sw, 32.0f}), false);
        state.search_box->set_offset(Vec2{10.0f, sy});
        PaintContext::OffsetScope scope(ctx, state.search_box->offset());
        state.search_box->paint(ctx);
    }

    Rect menu_vp = state.left_menu_viewport;
    const float scroll_y = state.menu_scroll_ctrl ? state.menu_scroll_ctrl->offset() : 0.0f;
    const float label_alpha = std::clamp((state.pane_open_anim - 0.35f) / 0.65f, 0.0f, 1.0f);
    const bool is_compact = (state.pane_open_anim < 0.25f);

    if (m_pill_initialized && m_pill_in_menu) {
        float dtop = menu_vp.min_y - m_pill_last_menu_top;
        if (std::abs(dtop) > 0.001f) {
            m_pill_head += dtop;
            m_pill_tail += dtop;
            m_pill_target_pos += dtop;
        }
    }
    m_pill_last_menu_top = menu_vp.min_y;

    float target_pill_y = -1.0f;
    bool target_pill_in_menu = false;
    std::string tooltip_label;
    float tooltip_cy = 0.0f;

    ctx.push_clip(menu_vp, 0.0f);
    float y = menu_vp.min_y + 2.0f - scroll_y;
    const int main_count = static_cast<int>(state.main_rows.size());
    for (int i = 0; i < main_count; ) {
        const auto& row = state.main_rows[static_cast<size_t>(i)];
        if (!row.item) { ++i; continue; }
        if (label_alpha <= 0.01f && (row.item->kind() == NavigationItemKind::Header || row.depth > 0)) {
            ++i; continue;
        }

        if (row.depth > 0 && row.parent) {
            const NavigationViewItem* grp_parent = row.parent;
            int j = i;
            float full_h = 0.0f;
            while (j < main_count && state.main_rows[static_cast<size_t>(j)].depth > 0 &&
                   state.main_rows[static_cast<size_t>(j)].parent == grp_parent) {
                full_h += state.main_rows[static_cast<size_t>(j)].height + 2.0f;
                ++j;
            }
            float ef = get_expand_anim(state.expand_anims, grp_parent->effective_id(), grp_parent->expanded());
            if (ef > 0.004f) {
                float vis_h = full_h * ef;
                Rect grp_clip = Rect::from_xywh(0.0f, y, pane_w, vis_h);
                float slide_up = (1.0f - ef) * std::min(16.0f, full_h * 0.25f);
                float child_alpha = label_alpha * std::clamp(ef * 1.25f, 0.0f, 1.0f);

                ctx.push_clip(grp_clip, 0.0f);
                float cy = y - slide_up;
                for (int k = i; k < j; ++k) {
                    const auto& crow = state.main_rows[static_cast<size_t>(k)];
                    if (!crow.item) continue;
                    bool is_sel = state.is_item_or_child_selected ? state.is_item_or_child_selected(*crow.item, true) : false;
                    if (is_sel && ef > 0.5f) {
                        target_pill_y = cy + (crow.height - 16.0f) * 0.5f;
                        target_pill_in_menu = true;
                    }
                    Rect row_rect = Rect::from_xywh(4.0f, cy, std::max(0.0f, pane_w - 8.0f), crow.height);
                    if (cy + crow.height >= std::max(menu_vp.min_y, grp_clip.min_y) &&
                        cy <= std::min(menu_vp.max_y, grp_clip.max_y)) {
                        bool is_hov = (state.hovered_row == k && !state.hovered_in_footer && ef > 0.85f);
                        bool is_prs = (state.pressed_row == k && !state.pressed_in_footer && ef > 0.85f);
                        paint_left_row(ctx, state, theme, row_rect, crow, style, is_sel, is_hov, is_prs, child_alpha);
                    }
                    cy += crow.height + 2.0f;
                }
                ctx.pop_clip();
                y += vis_h;
            }
            i = j;
            continue;
        }

        float p_ef = (!row.item->children().empty())
            ? get_expand_anim(state.expand_anims, row.item->effective_id(), row.item->expanded()) : 0.0f;
        bool children_vis = (label_alpha > 0.01f && p_ef > 0.5f);
        bool is_sel = state.is_item_or_child_selected ? state.is_item_or_child_selected(*row.item, children_vis) : false;
        if (is_sel) {
            target_pill_y = y + (row.height - 16.0f) * 0.5f;
            target_pill_in_menu = true;
        }

        Rect row_rect = Rect::from_xywh(4.0f, y, std::max(0.0f, pane_w - 8.0f), row.height);
        if (y + row.height >= menu_vp.min_y && y <= menu_vp.max_y) {
            bool is_hov = (state.hovered_row == i && !state.hovered_in_footer);
            bool is_prs = (state.pressed_row == i && !state.pressed_in_footer);
            if (is_compact && is_hov && row.item->kind() == NavigationItemKind::Item && !state.is_submenu_open) {
                tooltip_label = row.item->label();
                tooltip_cy = y + row.height * 0.5f;
            }
            paint_left_row(ctx, state, theme, row_rect, row, style, is_sel, is_hov, is_prs, label_alpha);
        }
        y += row.height + 2.0f;
        ++i;
    }
    if (state.menu_scroll_ctrl) {
        state.menu_scroll_ctrl->paint_scrollbar(ctx, menu_vp, state.left_menu_total_height, theme);
    }
    ctx.pop_clip();

    if (!state.footer_rows.empty()) {
        float fy = menu_vp.max_y + 4.0f;
        ctx.draw_rect(Rect::from_xywh(12.0f, fy, std::max(0.0f, pane_w - 24.0f), 1.0f),
                      style.separator_color, 0.0f, 0.0f);
        fy += 7.0f;

        for (int i = 0; i < static_cast<int>(state.footer_rows.size()); ++i) {
            const auto& row = state.footer_rows[static_cast<size_t>(i)];
            if (!row.item) continue;
            Rect row_rect = Rect::from_xywh(4.0f, fy, std::max(0.0f, pane_w - 8.0f), row.height);
            bool is_sel = (row.item->kind() == NavigationItemKind::Item &&
                           row.item->effective_id() == state.data.selected_id);
            bool is_hov = (state.hovered_row == i && state.hovered_in_footer);
            bool is_prs = (state.pressed_row == i && state.pressed_in_footer);
            if (is_sel) {
                target_pill_y = fy + (row.height - 16.0f) * 0.5f;
                target_pill_in_menu = false;
            }
            if (is_compact && is_hov && row.item->kind() == NavigationItemKind::Item && !state.is_submenu_open) {
                tooltip_label = row.item->label();
                tooltip_cy = fy + row.height * 0.5f;
            }
            paint_left_row(ctx, state, theme, row_rect, row, style, is_sel, is_hov, is_prs, label_alpha);
            fy += row.height + 2.0f;
        }
    }

    if (target_pill_y >= -2000.0f) {
        if (!m_pill_initialized) {
            m_pill_head = m_pill_tail = target_pill_y;
            m_pill_size = 16.0f;
            m_pill_initialized = true;
        }
        m_pill_in_menu = target_pill_in_menu;
        m_pill_target_pos = target_pill_y;
        m_pill_target_size = 16.0f;
        if (std::abs(m_pill_head - m_pill_target_pos) > 0.25f ||
            std::abs(m_pill_tail - m_pill_target_pos) > 0.25f ||
            std::abs(m_pill_size - m_pill_target_size) > 0.25f) {
            host.request_paint();
        }
        float pill_top = std::min(m_pill_head, m_pill_tail);
        float pill_bot = std::max(m_pill_head, m_pill_tail) + m_pill_size;
        if (target_pill_in_menu) {
            ctx.push_clip(menu_vp, 0.0f);
            ctx.draw_rect(Rect::from_xywh(4.0f, pill_top, 3.0f, std::max(16.0f, pill_bot - pill_top)),
                          style.accent_pill, 1.5f, 0.0f);
            ctx.pop_clip();
        } else {
            ctx.draw_rect(Rect::from_xywh(4.0f, pill_top, 3.0f, std::max(16.0f, pill_bot - pill_top)),
                          style.accent_pill, 1.5f, 0.0f);
        }
    }

    if (!tooltip_label.empty()) {
        paint_compact_tooltip(ctx, theme, pane_w, tooltip_cy, tooltip_label, style);
    }
}

void FluentNavigationViewStyle::paint_top_nav(PaintContext& ctx,
                                              const NavigationViewPaintState& state,
                                              const ResolvedNavigationViewStyle& style,
                                              const Theme& theme,
                                              StyleHost& host) {
    if (state.data.is_back_button_visible) {
        paint_chrome_button(ctx, state, theme, Rect::from_xywh(6.0f, 4.0f, 38.0f, 36.0f),
                            NavigationChromeButton::Back, style, state.can_go_back);
    }

    float target_pill_x = -1.0f;
    float target_pill_w = 16.0f;

    for (int i = 0; i < static_cast<int>(state.top_layouts.size()); ++i) {
        const auto& tl = state.top_layouts[static_cast<size_t>(i)];
        const auto& item = *tl.item;
        bool is_sel = state.is_item_or_child_selected ? state.is_item_or_child_selected(item, false) : false;
        bool is_hov = (state.hovered_top == i && !item.disabled());
        bool is_prs = (state.pressed_top == i && !item.disabled());

        if (is_prs) ctx.draw_rect(tl.rect, style.item_pressed_bg, style.item_radius, 0.0f);
        else if (is_hov) ctx.draw_rect(tl.rect, style.item_hover_bg, style.item_radius, 0.0f);
        paint_item_pointer_reveal(ctx, state, theme, tl.rect, style.item_radius, !item.disabled());

        if (is_sel) {
            target_pill_w = std::max(16.0f, tl.rect.width() - 24.0f);
            target_pill_x = tl.rect.min_x + (tl.rect.width() - target_pill_w) * 0.5f;
        }

        Color ic = item.disabled() ? style.item_disabled_text
                 : (is_sel ? style.icon_selected_color : style.icon_color);
        if (tl.is_settings) {
            Rect ir = Rect::from_xywh(std::round(tl.rect.min_x + (tl.rect.width() - 16.0f) * 0.5f),
                                      std::round(tl.rect.min_y + (tl.rect.height() - 16.0f) * 0.5f), 16.0f, 16.0f);
            NavigationViewStyleResolver::paint_settings_gear(ctx, ir, ic, m_settings_gear_angle, is_prs ? 0.90f : 1.0f);
        } else {
            float tx = tl.rect.min_x + 12.0f;
            if (item.icon() != NavigationIcon::None || item.icon_painter()) {
                Rect ir = Rect::from_xywh(std::round(tx), std::round(tl.rect.min_y + (tl.rect.height() - 16.0f) * 0.5f), 16.0f, 16.0f);
                if (item.icon_painter()) item.icon_painter()(ctx, ir, ic);
                else NavigationViewStyleResolver::paint_builtin_icon(ctx, item.icon(), ir, ic);
                tx += 22.0f;
            }
            Color tc = item.disabled() ? style.item_disabled_text
                     : (is_sel ? style.item_selected_text : style.item_text);
            Vec2 ts = TextMeasure::measure(item.label(), style.font_size);
            ctx.draw_text(item.label(), PointF{std::round(tx), std::round(tl.rect.min_y + (tl.rect.height() - ts.y) * 0.5f)},
                          style.font_size, tc);
            if (!item.children().empty()) {
                float cx = tl.rect.max_x - 11.0f;
                float cy = std::round(tl.rect.min_y + tl.rect.height() * 0.5f);
                ctx.draw_line(PointF{cx - 3.0f, cy - 1.5f}, PointF{cx, cy + 1.5f}, ic, 1.15f);
                ctx.draw_line(PointF{cx, cy + 1.5f}, PointF{cx + 3.0f, cy - 1.5f}, ic, 1.15f);
            }
        }
    }

    if (target_pill_x >= 0.0f) {
        if (!m_pill_initialized) {
            m_pill_head = m_pill_tail = target_pill_x;
            m_pill_size = target_pill_w;
            m_pill_initialized = true;
        }
        m_pill_target_pos = target_pill_x;
        m_pill_target_size = target_pill_w;
        if (std::abs(m_pill_head - m_pill_target_pos) > 0.25f ||
            std::abs(m_pill_tail - m_pill_target_pos) > 0.25f ||
            std::abs(m_pill_size - m_pill_target_size) > 0.25f) {
            host.request_paint();
        }
        float pill_l = std::min(m_pill_head, m_pill_tail);
        float pill_r = std::max(m_pill_head, m_pill_tail) + m_pill_size;
        ctx.draw_rect(Rect::from_xywh(pill_l, 41.0f, std::max(16.0f, pill_r - pill_l), 3.0f),
                      style.accent_pill, 1.5f, 0.0f);
    }
}

} // namespace ktui
