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
        s.content_surface_bg     = Color{1.0f, 1.0f, 1.0f, 0.10f};
        s.content_surface_border = Color{0.0f, 0.0f, 0.0f, 0.05f};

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
    // 16x16 整数网格对齐设置齿轮路径
    static constexpr const char* kSettingsSvgPath =
        "M4.695 12.789C4.513 12.789 4.333 12.823 4.156 12.891C4.026 12.943 3.893 12.997 3.758 13.055L3.5 13.164C3.37 13.221 3.237 13.276 3.102 13.328C2.924 13.396 2.745 13.43 2.563 13.43C2.406 13.43 2.263 13.397 2.133 13.332C2.003 13.267 1.885 13.174 1.781 13.055C1.714 12.977 1.634 12.872 1.543 12.742C1.452 12.612 1.357 12.469 1.258 12.313C1.159 12.156 1.06 11.991 0.961 11.816C0.862 11.642 0.775 11.473 0.699 11.309C0.624 11.145 0.563 10.99 0.516 10.844C0.469 10.698 0.445 10.576 0.445 10.477C0.445 10.289 0.492 10.121 0.586 9.973C0.68 9.824 0.796 9.689 0.934 9.566C1.072 9.444 1.223 9.328 1.387 9.219C1.551 9.109 1.702 8.993 1.84 8.871C1.978 8.749 2.094 8.618 2.188 8.48C2.281 8.342 2.328 8.182 2.328 8C2.328 7.823 2.281 7.664 2.188 7.523C2.094 7.383 1.977 7.251 1.836 7.129C1.695 7.007 1.544 6.888 1.383 6.773C1.221 6.659 1.07 6.538 0.93 6.41C0.789 6.283 0.672 6.146 0.578 6C0.484 5.854 0.438 5.688 0.438 5.5C0.438 5.406 0.462 5.286 0.512 5.141C0.561 4.995 0.625 4.839 0.703 4.672C0.781 4.505 0.871 4.335 0.973 4.16C1.074 3.986 1.176 3.819 1.277 3.66C1.379 3.501 1.477 3.357 1.57 3.227C1.664 3.096 1.745 2.995 1.813 2.922C1.917 2.807 2.035 2.719 2.168 2.656C2.301 2.594 2.443 2.563 2.594 2.563C2.776 2.563 2.953 2.596 3.125 2.664C3.297 2.732 3.469 2.806 3.641 2.887C3.813 2.967 3.986 3.042 4.16 3.109C4.335 3.177 4.513 3.211 4.695 3.211C4.93 3.211 5.132 3.139 5.301 2.996C5.47 2.853 5.576 2.667 5.617 2.438L5.898 0.906C5.94 0.688 6.035 0.508 6.184 0.367C6.332 0.227 6.516 0.135 6.734 0.094C6.943 0.057 7.154 0.033 7.367 0.02C7.581 0.007 7.792 0 8 0C8.219 0 8.438 0.008 8.656 0.023C8.875 0.039 9.091 0.068 9.305 0.109C9.523 0.151 9.703 0.242 9.844 0.383C9.984 0.523 10.076 0.703 10.117 0.922C10.143 1.047 10.167 1.174 10.188 1.305L10.313 2.055C10.339 2.18 10.362 2.307 10.383 2.438C10.424 2.661 10.531 2.846 10.703 2.992C10.875 3.138 11.076 3.211 11.305 3.211C11.487 3.211 11.667 3.177 11.844 3.109C11.979 3.057 12.112 3.003 12.242 2.945L12.5 2.836C12.635 2.779 12.768 2.724 12.898 2.672C13.076 2.604 13.255 2.57 13.438 2.57C13.599 2.57 13.743 2.603 13.871 2.668C14 2.733 14.115 2.826 14.219 2.945C14.286 3.023 14.366 3.128 14.457 3.258C14.548 3.388 14.643 3.531 14.742 3.688C14.841 3.844 14.94 4.009 15.039 4.184C15.138 4.358 15.225 4.527 15.301 4.691C15.376 4.855 15.438 5.01 15.484 5.156C15.531 5.302 15.555 5.424 15.555 5.523C15.555 5.716 15.508 5.885 15.414 6.031C15.32 6.177 15.204 6.311 15.066 6.434C14.928 6.556 14.777 6.672 14.613 6.781C14.449 6.891 14.298 7.007 14.16 7.129C14.022 7.251 13.906 7.382 13.813 7.52C13.719 7.658 13.672 7.818 13.672 8C13.672 8.177 13.719 8.336 13.813 8.477C13.906 8.617 14.023 8.749 14.164 8.871C14.305 8.993 14.456 9.112 14.617 9.227C14.779 9.341 14.93 9.462 15.07 9.59C15.211 9.717 15.328 9.854 15.422 10C15.516 10.146 15.562 10.313 15.563 10.5C15.562 10.604 15.538 10.728 15.488 10.871C15.439 11.014 15.375 11.169 15.297 11.336C15.219 11.503 15.129 11.672 15.027 11.844C14.926 12.016 14.824 12.18 14.723 12.336C14.621 12.492 14.522 12.635 14.426 12.766C14.329 12.896 14.247 13 14.18 13.078C14.076 13.193 13.96 13.281 13.832 13.344C13.704 13.406 13.565 13.438 13.414 13.438C13.242 13.438 13.066 13.404 12.887 13.336C12.707 13.268 12.529 13.194 12.352 13.113C12.174 13.033 11.997 12.958 11.82 12.891C11.643 12.823 11.471 12.789 11.305 12.789C11.076 12.789 10.898 12.836 10.773 12.93C10.648 13.023 10.552 13.145 10.484 13.293C10.417 13.441 10.368 13.605 10.34 13.785C10.311 13.965 10.281 14.138 10.25 14.305L10.102 15.094C10.06 15.318 9.966 15.499 9.82 15.637C9.674 15.775 9.49 15.865 9.266 15.906C9.057 15.943 8.848 15.967 8.637 15.98C8.426 15.993 8.214 16 8 16C7.781 16 7.563 15.992 7.344 15.977C7.125 15.961 6.909 15.932 6.695 15.891C6.477 15.849 6.297 15.757 6.156 15.613C6.016 15.47 5.924 15.289 5.883 15.07C5.846 14.883 5.813 14.695 5.781 14.508L5.719 14.125C5.688 13.938 5.654 13.75 5.617 13.563C5.576 13.339 5.469 13.154 5.297 13.008C5.125 12.862 4.924 12.789 4.695 12.789Z M9.117 14.922C9.138 14.807 9.161 14.665 9.188 14.496C9.214 14.327 9.242 14.154 9.273 13.977C9.305 13.799 9.339 13.63 9.375 13.469C9.411 13.307 9.448 13.177 9.484 13.078C9.63 12.688 9.865 12.375 10.188 12.141C10.51 11.906 10.883 11.789 11.305 11.789C11.445 11.789 11.608 11.814 11.793 11.863C11.978 11.913 12.168 11.971 12.363 12.039C12.559 12.107 12.747 12.177 12.93 12.25C13.112 12.323 13.273 12.385 13.414 12.438C13.659 12.146 13.875 11.837 14.063 11.512C14.25 11.186 14.414 10.849 14.555 10.5L14.555 10.492L13.359 9.477C13.141 9.294 12.971 9.074 12.852 8.816C12.732 8.559 12.672 8.286 12.672 8C12.672 7.714 12.733 7.44 12.855 7.18C12.978 6.919 13.148 6.698 13.367 6.516L14.547 5.531L14.547 5.523C14.547 5.518 14.536 5.488 14.516 5.434C14.495 5.379 14.482 5.349 14.477 5.344C14.352 5.021 14.202 4.712 14.027 4.418C13.853 4.124 13.656 3.841 13.438 3.57L13.43 3.57L11.961 4.102C11.753 4.174 11.539 4.211 11.32 4.211C10.966 4.211 10.641 4.125 10.344 3.953C10.094 3.813 9.887 3.625 9.723 3.391C9.559 3.156 9.451 2.898 9.398 2.617L9.133 1.094C8.758 1.031 8.38 1 8 1C7.813 1 7.625 1.007 7.438 1.02C7.25 1.033 7.065 1.052 6.883 1.078C6.836 1.339 6.792 1.596 6.75 1.852C6.708 2.107 6.659 2.362 6.602 2.617C6.555 2.846 6.474 3.059 6.359 3.254C6.245 3.449 6.104 3.617 5.938 3.758C5.771 3.898 5.583 4.009 5.375 4.09C5.167 4.171 4.943 4.211 4.703 4.211C4.469 4.211 4.247 4.172 4.039 4.094L4.031 4.094L2.594 3.563L2.586 3.563C2.346 3.859 2.13 4.168 1.938 4.488C1.745 4.809 1.581 5.146 1.445 5.5L1.445 5.508L2.641 6.523C2.859 6.706 3.029 6.926 3.148 7.184C3.268 7.441 3.328 7.714 3.328 8C3.328 8.286 3.267 8.56 3.145 8.82C3.022 9.081 2.852 9.302 2.633 9.484L1.453 10.469L1.453 10.477C1.453 10.482 1.464 10.512 1.484 10.566C1.505 10.621 1.518 10.651 1.523 10.656C1.648 10.979 1.798 11.288 1.973 11.582C2.147 11.876 2.344 12.159 2.563 12.43L2.57 12.43L4.039 11.898C4.247 11.826 4.461 11.789 4.68 11.789C5.034 11.789 5.359 11.875 5.656 12.047C5.906 12.188 6.113 12.375 6.277 12.609C6.441 12.844 6.549 13.102 6.602 13.383L6.867 14.906C7.242 14.969 7.62 15 8 15C8.188 15 8.375 14.993 8.563 14.98C8.75 14.967 8.935 14.948 9.117 14.922Z M5 8C5 7.583 5.078 7.193 5.234 6.828C5.391 6.464 5.604 6.146 5.875 5.875C6.146 5.604 6.464 5.391 6.828 5.234C7.193 5.078 7.583 5 8 5C8.417 5 8.807 5.078 9.172 5.234C9.536 5.391 9.854 5.604 10.125 5.875C10.396 6.146 10.609 6.464 10.766 6.828C10.922 7.193 11 7.583 11 8C11 8.417 10.922 8.807 10.766 9.172C10.609 9.536 10.396 9.854 10.125 10.125C9.854 10.396 9.536 10.609 9.172 10.766C8.807 10.922 8.417 11 8 11C7.583 11 7.193 10.922 6.828 10.766C6.464 10.609 6.146 10.396 5.875 10.125C5.604 9.854 5.391 9.536 5.234 9.172C5.078 8.807 5 8.417 5 8Z M10 8C10 7.724 9.948 7.465 9.844 7.223C9.74 6.98 9.596 6.768 9.414 6.586C9.232 6.404 9.02 6.26 8.777 6.156C8.535 6.052 8.276 6 8 6C7.724 6 7.465 6.052 7.223 6.156C6.98 6.26 6.768 6.404 6.586 6.586C6.404 6.768 6.26 6.98 6.156 7.223C6.052 7.465 6 7.724 6 8C6 8.276 6.052 8.535 6.156 8.777C6.26 9.02 6.404 9.232 6.586 9.414C6.768 9.596 6.98 9.74 7.223 9.844C7.465 9.948 7.724 10 8 10C8.276 10 8.535 9.948 8.777 9.844C9.02 9.74 9.232 9.596 9.414 9.414C9.596 9.232 9.74 9.02 9.844 8.777C9.948 8.535 10 8.276 10 8Z";

    Rect dst = r;
    if (std::abs(scale - 1.0f) > 0.005f) {
        float cx = r.min_x + r.width() * 0.5f;
        float cy = r.min_y + r.height() * 0.5f;
        float hw = r.width() * 0.5f * scale;
        float hh = r.height() * 0.5f * scale;
        dst = Rect::from_xywh(cx - hw, cy - hh, hw * 2.0f, hh * 2.0f);
    }
    SvgEngine::draw_svg_path(ctx, kSettingsSvgPath, 16.0f, 16.0f, dst, col, 0.0f, true, angle_rad);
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
            path_d = "M8 1.3L1 7.5V14.5C1 14.78 1.22 15 1.5 15H6C6.28 15 6.5 14.78 6.5 14.5V10H9.5V14.5C9.5 14.78 9.72 15 10 15H14.5C14.78 15 15 14.78 15 14.5V7.5L8 1.3ZM14 14H10.5V9.5C10.5 9.22 10.28 9 10 9H6C5.72 9 5.5 9.22 5.5 9.5V14H2V7.95L8 2.65L14 7.95V14Z";
            break;
        case NavigationIcon::Controls:
            path_d = "M2 1H6C6.55 1 7 1.45 7 2V6C7 6.55 6.55 7 6 7H2C1.45 7 1 6.55 1 6V2C1 1.45 1.45 1 2 1ZM2 2V6H6V2H2ZM10 1H14C14.55 1 15 1.45 15 2V6C15 6.55 14.55 7 14 7H10C9.45 7 9 6.55 9 6V2C9 1.45 9.45 1 10 1ZM10 2V6H14V2H10ZM2 9H6C6.55 9 7 9.45 7 10V14C7 14.55 6.55 15 6 15H2C1.45 15 1 14.55 1 14V10C1 9.45 1.45 9 2 9ZM2 10V14H6V10H2ZM10 9H14C14.55 9 15 9.45 15 10V14C15 14.55 14.55 15 14 15H10C9.45 15 9 14.55 9 14V10C9 9.45 9.45 9 10 9ZM10 10V14H14V10H10Z";
            break;
        case NavigationIcon::Inputs:
            path_d = "M2 3H14C14.55 3 15 3.45 15 4V12C15 12.55 14.55 13 14 13H2C1.45 13 1 12.55 1 12V4C1 3.45 1.45 3 2 3ZM2 4V12H14V4H2ZM4 6H9V7H4V6ZM4 9H7V10H4V9ZM11 6H12V10H11V6Z";
            break;
        case NavigationIcon::Progress:
            path_d = "M1 4.5C1 4.22 1.22 4 1.5 4H5.1A2.5 2.5 0 0 1 9.9 4H14.5C14.78 4 15 4.22 15 4.5C15 4.78 14.78 5 14.5 5H9.9A2.5 2.5 0 0 1 5.1 5H1.5C1.22 5 1 4.78 1 4.5ZM7.5 6A1.5 1.5 0 1 0 7.5 3A1.5 1.5 0 0 0 7.5 6ZM1 11.5C1 11.22 1.22 11 1.5 11H3.1A2.5 2.5 0 0 1 7.9 11H14.5C14.78 11 15 11.22 15 11.5C15 11.78 14.78 12 14.5 12H7.9A2.5 2.5 0 0 1 3.1 12H1.5C1.22 12 1 11.78 1 11.5ZM5.5 13A1.5 1.5 0 1 0 5.5 10A1.5 1.5 0 0 0 5.5 13Z";
            break;
        case NavigationIcon::ComboBox:
            path_d = "M2 2H14C14.55 2 15 2.45 15 3V13C15 13.55 14.55 14 14 14H2C1.45 14 1 13.55 1 13V3C1 2.45 1.45 2 2 2ZM2 3V13H14V3H2ZM4 6H9V7H4V6ZM4 9H9V10H4V9ZM10.5 6.5L12.5 8.5L10.5 10.5L11.2 11.2L13.9 8.5L11.2 5.8L10.5 6.5Z";
            break;
        case NavigationIcon::Layout:
            path_d = "M2 2H14C14.55 2 15 2.45 15 3V13C15 13.55 14.55 14 14 14H2C1.45 14 1 13.55 1 13V3C1 2.45 1.45 2 2 2ZM2 3V13H5V3H2ZM6 3V13H14V3H6Z";
            break;
        case NavigationIcon::Palette:
            path_d = "M8 1C4.13 1 1 4.13 1 8C1 11.87 4.13 15 8 15C8.83 15 9.5 14.33 9.5 13.5C9.5 13.11 9.35 12.76 9.11 12.5C8.88 12.24 8.75 11.9 8.75 11.5C8.75 10.67 9.42 10 10.25 10H12C13.66 10 15 8.66 15 7C15 3.69 11.87 1 8 1ZM4.5 8A1 1 0 1 1 4.5 6A1 1 0 0 1 4.5 8ZM6.5 5A1 1 0 1 1 6.5 3A1 1 0 0 1 6.5 5ZM9.5 5A1 1 0 1 1 9.5 3A1 1 0 0 1 9.5 5ZM11.5 8A1 1 0 1 1 11.5 6A1 1 0 0 1 11.5 8Z";
            break;
        case NavigationIcon::Info:
            path_d = "M8 1C11.87 1 15 4.13 15 8C15 11.87 11.87 15 8 15C4.13 15 1 11.87 1 8C1 4.13 4.13 1 8 1ZM8 2C4.69 2 2 4.69 2 8C2 11.31 4.69 14 8 14C11.31 14 14 11.31 14 8C14 4.69 11.31 2 8 2ZM7.5 7H8.5V12H7.5V7ZM8 4.2A0.8 0.8 0 1 1 8 5.8A0.8 0.8 0 0 1 8 4.2Z";
            break;
        case NavigationIcon::Star:
            path_d = "M8 1L10.1 5.3L14.8 6L11.4 9.3L12.2 14L8 11.8L3.8 14L4.6 9.3L1.2 6L5.9 5.3L8 1Z";
            break;
        case NavigationIcon::Search:
            path_d = "M6.5 1C9.54 1 12 3.46 12 6.5C12 7.84 11.52 9.07 10.72 10.02L14.85 14.15C15.05 14.35 15.05 14.66 14.85 14.85C14.66 15.05 14.35 15.05 14.15 14.85L10.02 10.72C9.07 11.52 7.84 12 6.5 12C3.46 12 1 9.54 1 6.5C1 3.46 3.46 1 6.5 1ZM6.5 2C4.01 2 2 4.01 2 6.5C2 8.99 4.01 11 6.5 11C8.99 11 11 8.99 11 6.5C11 4.01 8.99 2 6.5 2Z";
            break;
        case NavigationIcon::Folder:
            path_d = "M2 2H6.5L8 3.5H14C14.55 3.5 15 3.95 15 4.5V13C15 13.55 14.55 14 14 14H2C1.45 14 1 13.55 1 13V3C1 2.45 1.45 2 2 2ZM2 3V13H14V4.5H7.59L6.09 3H2Z";
            break;
        case NavigationIcon::Code:
            path_d = "M5.2 4.3L1.5 8L5.2 11.7L4.5 12.4L0.1 8L4.5 3.6L5.2 4.3ZM10.8 4.3L14.5 8L10.8 11.7L11.5 12.4L15.9 8L11.5 3.6L10.8 4.3ZM9.4 3L6.6 13H5.6L8.4 3H9.4Z";
            break;
        case NavigationIcon::Sparkles:
            path_d = "M8 1L9.4 5.6L14 7L9.4 8.4L8 13L6.6 8.4L2 7L6.6 5.6L8 1ZM8 4.3L7.3 6.3L5.3 7L7.3 7.7L8 9.7L8.7 7.7L10.7 7L8.7 6.3L8 4.3Z";
            break;
        case NavigationIcon::BasicInput:
            path_d = "M2 1H14C14.55 1 15 1.45 15 2V14C15 14.55 14.55 15 14 15H2C1.45 15 1 14.55 1 14V2C1 1.45 1.45 1 2 1ZM2 2V14H14V2H2ZM11.8 5.2L6.8 10.2L4.2 7.6L3.5 8.3L6.8 11.6L12.5 5.9L11.8 5.2Z";
            break;
        case NavigationIcon::Collections:
            path_d = "M2 1H14C14.55 1 15 1.45 15 2V14C15 14.55 14.55 15 14 15H2C1.45 15 1 14.55 1 14V2C1 1.45 1.45 1 2 1ZM2 2V5H5V2H2ZM6 2V5H10V2H6ZM11 2V5H14V2H11ZM14 6H11V10H14V6ZM14 11H11V14H14V11ZM10 14V11H6V14H10ZM5 14V11H2V14H5ZM2 10H5V6H2V10ZM6 6V10H10V6H6Z";
            break;
        case NavigationIcon::DateTime:
            path_d = "M4 1H5V2H11V1H12V2H13.5C14.33 2 15 2.67 15 3.5V7.5H14V6H2V12.5C2 12.78 2.22 13 2.5 13H6.5V14H2.5C1.67 14 1 13.33 1 12.5V3.5C1 2.67 1.67 2 2.5 2H4V1ZM2 5H14V3.5C14 3.22 13.78 3 13.5 3H2.5C2.22 3 2 3.22 2 3.5V5ZM11.5 8A3.5 3.5 0 1 1 11.5 15A3.5 3.5 0 0 1 11.5 8ZM11.5 9A2.5 2.5 0 1 0 11.5 14A2.5 2.5 0 0 0 11.5 9ZM11 10H12V11.5H13V12.5H11V10Z";
            break;
        case NavigationIcon::Dialogs:
            path_d = "M8 2C11.87 2 15 4.46 15 7.5C15 10.54 11.87 13 8 13C7.05 13 6.14 12.85 5.31 12.58L2.5 14L3.25 11.35C1.85 10.35 1 9 1 7.5C1 4.46 4.13 2 8 2ZM8 3C4.69 3 2 5.01 2 7.5C2 8.79 2.75 9.96 4.02 10.77L4.35 10.98L3.9 12.45L5.25 11.77L5.54 11.62L5.85 11.72C6.53 11.9 7.25 12 8 12C11.31 12 14 9.99 14 7.5C14 5.01 11.31 3 8 3ZM5 6H11V7H5V6ZM5 8H9V9H5V8Z";
            break;
        case NavigationIcon::LayoutPanel:
            path_d = "M2 2H14C14.55 2 15 2.45 15 3V13C15 13.55 14.55 14 14 14H2C1.45 14 1 13.55 1 13V3C1 2.45 1.45 2 2 2ZM2 3V13H14V3H2ZM3 4H7V8H3V4ZM4 5V7H6V5H4ZM8 5H13V6H8V5ZM8 7H13V8H8V7ZM3 10H13V11H3V10Z";
            break;
        case NavigationIcon::Media:
            path_d = "M2 2H14C14.55 2 15 2.45 15 3V13C15 13.55 14.55 14 14 14H2C1.45 14 1 13.55 1 13V3C1 2.45 1.45 2 2 2ZM2 3V13H14V3H2ZM6 5L11.5 8L6 11V5ZM7 6.7V9.3L9.4 8L7 6.7Z";
            break;
        case NavigationIcon::MenusToolbars:
            path_d = "M2 1H11.5L15 4.5V14C15 14.55 14.55 15 14 15H2C1.45 15 1 14.55 1 14V2C1 1.45 1.45 1 2 1ZM2 2V14H4V9H12V14H14V4.91L11.09 2H10V6H5V2H2ZM6 2V5H9V2H6ZM5 10V14H11V10H5Z";
            break;
        case NavigationIcon::Motion:
            path_d = "M9 1L3 9H7.5L6.5 15L13 7H8.5L9 1ZM8.05 4.2L7.55 8H10.9L7.95 11.8L8.45 8H5.1L8.05 4.2Z";
            break;
        case NavigationIcon::Navigation:
            path_d = "M2 3H14V4H2V3ZM2 7.5H14V8.5H2V7.5ZM2 12H14V13H2V12Z";
            break;
        case NavigationIcon::Scrolling:
            path_d = "M5 2L8 5L7.3 5.7L5.5 3.9V14H4.5V3.9L2.7 5.7L2 5L5 2ZM11 14L8 11L8.7 10.3L10.5 12.1V2H11.5V12.1L13.3 10.3L14 11L11 14Z";
            break;
        case NavigationIcon::System:
            path_d = "M3 3H13C13.55 3 14 3.45 14 4V11C14 11.55 13.55 12 13 12H3C2.45 12 2 11.55 2 11V4C2 3.45 2.45 3 3 3ZM3 4V11H13V4H3ZM1 13H15V14H1V13Z";
            break;
        case NavigationIcon::Text:
            path_d = "M5 2H6L9.5 12H8.4L7.4 9H3.6L2.6 12H1.5L5 2ZM4 8H7L5.5 3.6L4 8ZM11.5 6C13.16 6 14 6.84 14 8.5V12H13V11.3C12.55 11.78 11.93 12 11.2 12C9.98 12 9 11.25 9 10.1C9 8.9 10.05 8.2 11.6 8.1L13 8V7.8C13 7.15 12.5 6.8 11.6 6.8C10.95 6.8 10.45 7.05 10.2 7.5L9.3 7.1C9.7 6.4 10.5 6 11.5 6ZM13 8.9L11.7 9C10.6 9.08 10 9.45 10 10.05C10 10.65 10.5 11.1 11.3 11.1C12.3 11.1 13 10.45 13 9.5V8.9Z";
            break;
        case NavigationIcon::Windowing:
            path_d = "M2 1H11C11.55 1 12 1.45 12 2V5H11V4H2V10H4V11H2C1.45 11 1 10.55 1 10V2C1 1.45 1.45 1 2 1ZM2 2V3H11V2H2ZM5 5H14C14.55 5 15 5.45 15 6V14C15 14.55 14.55 15 14 15H5C4.45 15 4 14.55 4 14V6C4 5.45 4.45 5 5 5ZM5 6V7H14V6H5ZM5 8V14H14V8H5Z";
            break;
        default:
            break;
    }

    if (path_d) {
        SvgEngine::draw_svg_path(ctx, path_d, 16.0f, 16.0f, r, col, 0.0f, true, angle_rad);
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
    const float rscale = (ctx.render_scale() > 0.01f) ? ctx.render_scale() : 1.0f;
    const float inv_r = 1.0f / rscale;
    const float icon_cx = r.min_x + 20.0f + indent;
    const float icon_cy = r.min_y + r.height() * 0.5f;
    const float icon_x0 = std::round((icon_cx - 8.0f) * rscale) * inv_r;
    const float icon_y0 = std::round((icon_cy - 8.0f) * rscale) * inv_r;
    Rect icon_rect = Rect::from_xywh(icon_x0, icon_y0, 16.0f, 16.0f);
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
        const float rscale = (ctx.render_scale() > 0.01f) ? ctx.render_scale() : 1.0f;
        const float inv_r = 1.0f / rscale;
        if (tl.is_settings) {
            Rect ir = Rect::from_xywh(std::round((tl.rect.min_x + (tl.rect.width() - 16.0f) * 0.5f) * rscale) * inv_r,
                                      std::round((tl.rect.min_y + (tl.rect.height() - 16.0f) * 0.5f) * rscale) * inv_r,
                                      16.0f, 16.0f);
            NavigationViewStyleResolver::paint_settings_gear(ctx, ir, ic, m_settings_gear_angle, is_prs ? 0.90f : 1.0f);
        } else {
            float tx = tl.rect.min_x + 12.0f;
            if (item.icon() != NavigationIcon::None || item.icon_painter()) {
                Rect ir = Rect::from_xywh(std::round(tx * rscale) * inv_r,
                                          std::round((tl.rect.min_y + (tl.rect.height() - 16.0f) * 0.5f) * rscale) * inv_r,
                                          16.0f, 16.0f);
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
