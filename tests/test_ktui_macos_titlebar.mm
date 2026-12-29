#import <Cocoa/Cocoa.h>
#include <ktui/app/application.hpp>
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

int main() {
    @autoreleasepool {
        ktui::Application app;
        auto win = app.create_window();
        CHECK(win && win->has_custom_titlebar());
        NSWindow* native = (__bridge NSWindow*)win->platform_window()->get_native_handle();
        CHECK(native && native.titlebarAppearsTransparent);
        auto visible = [&](NSWindowButton kind) {
            NSButton* button = [native standardWindowButton:kind];
            return button && !button.hidden;
        };
        CHECK(visible(NSWindowCloseButton));
        CHECK(visible(NSWindowMiniaturizeButton));
        CHECK(visible(NSWindowZoomButton));
        auto& bar = win->titlebar();
        const auto size = win->size();
        CHECK(bar.buttons_left(size, true) == size.x);
        CHECK(bar.hit_test({size.x - 20, 16}, size, true, false) == ktui::TitlebarHitTest::Caption);
        auto* zoom = [native standardWindowButton:NSWindowZoomButton];
        const auto right = NSMaxX([zoom convertRect:zoom.bounds toView:nil]);
        float icon_x = 0;
        bar.set_icon_painter([&](ktui::PaintContext&, ktui::Rect icon) { icon_x = icon.min_x; });
        ktui::PaintContext ctx(nullptr);
        bar.paint(ctx, size, "", true, true, false, false);
        CHECK(icon_x > right);
        win->set_ui_scale(0.75f);
        bar.paint(ctx, win->size(), "", true, true, false, false);
        CHECK(icon_x * win->ui_scale() > right);
        win->set_ui_scale(1.0f);
        bar.set_pin_button_visible(true);
        CHECK(bar.buttons_left(size, true) == size.x - ktui::WindowTitlebar::kButtonWidth);
        bar.set_minimize_button_visible(false);
        CHECK(!visible(NSWindowMiniaturizeButton) && visible(NSWindowCloseButton));
        win->set_show_titlebar(false);
        CHECK(!visible(NSWindowCloseButton) && !visible(NSWindowZoomButton));
        win->set_decorated(true);
        CHECK(visible(NSWindowCloseButton) && visible(NSWindowMiniaturizeButton));
        win->set_decorated(false);
        win->set_show_titlebar(true);
        CHECK(visible(NSWindowCloseButton) && !visible(NSWindowMiniaturizeButton));
        int requests = 0;
        win->on_close([&] { ++requests; return false; });
        [native performClose:nil];
        CHECK(requests == 1 && !win->is_closed());
        win->close();
    }
    return 0;
}
