#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#if __has_include(<UniformTypeIdentifiers/UniformTypeIdentifiers.h>)
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#endif

#include "macos_backend.hpp"
#include "headless_backend.hpp"
#include <ktui/event/keyboard_keys.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace ktui {
class MacOSWindow;
class MacOSBackend;
} // namespace ktui

@interface KTUIMacOSView : NSView <NSTextInputClient, NSDraggingDestination>
@property (nonatomic, assign) ktui::MacOSWindow* ktuiWindow;
@property (nonatomic, strong) CAMetalLayer* metalLayer;
- (void)presentRGBA8:(const uint8_t*)rgba
               width:(uint32_t)width
              height:(uint32_t)height
              dirtyX:(uint32_t)dx
              dirtyY:(uint32_t)dy
              dirtyW:(uint32_t)dw
              dirtyH:(uint32_t)dh;
- (void)setMetalActive:(BOOL)active;
@end

@interface KTUIMacOSWindowDelegate : NSObject <NSWindowDelegate>
@property (nonatomic, assign) ktui::MacOSWindow* ktuiWindow;
@end

@interface KTUIMacOSAppActions : NSObject
@property (nonatomic, assign) ktui::MacOSBackend* backend;
- (void)onQuitMenu:(id)sender;
@end

namespace ktui {

namespace {

KeyModifiers macos_flags_to_modifiers(NSEventModifierFlags flags) {
    KeyModifiers mods{};
    mods.shift = (flags & NSEventModifierFlagShift) != 0;
    mods.ctrl  = (flags & NSEventModifierFlagControl) != 0;
    mods.alt   = (flags & NSEventModifierFlagOption) != 0;
    mods.meta  = (flags & NSEventModifierFlagCommand) != 0;
    return mods;
}

CGFloat primary_screen_height() {
    NSArray<NSScreen*>* screens = [NSScreen screens];
    if (screens.count > 0) {
        return screens[0].frame.size.height;
    }
    NSScreen* main_scr = [NSScreen mainScreen];
    return main_scr ? main_scr.frame.size.height : 1080.0;
}

size_t utf16_index_to_utf8_byte(NSString* str, NSUInteger utf16_idx) {
    if (!str || utf16_idx == 0) return 0;
    const NSUInteger clamped = std::min<NSUInteger>(utf16_idx, str.length);
    NSString* prefix = [str substringToIndex:clamped];
    return static_cast<size_t>([prefix lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);
}

} // namespace

// ==================== MacOSWindow ====================

class MacOSWindow final : public IPlatformWindow {
public:
    MacOSWindow(const WindowDesc& desc, MacOSBackend* backend)
        : m_backend(backend),
          m_title(desc.title),
          m_size(desc.size),
          m_min_size(desc.min_size),
          m_max_size(desc.max_size),
          m_position(desc.position),
          m_always_on_top(desc.always_on_top),
          m_resizable(desc.resizable),
          m_decorated(desc.decorated),
          m_is_popup(desc.type == WindowType::Popup)
    {
        @autoreleasepool {
            NSWindowStyleMask style = build_style_mask();

            const CGFloat w = std::max(1.0f, m_size.x);
            const CGFloat h = std::max(1.0f, m_size.y);
            const CGFloat scr_h = primary_screen_height();
            CGFloat x = 100.0;
            CGFloat y = 100.0;
            if (m_position.x >= 0.0f && m_position.y >= 0.0f) {
                x = static_cast<CGFloat>(m_position.x);
                y = scr_h - static_cast<CGFloat>(m_position.y) - h;
            }

            NSRect content_rect = NSMakeRect(x, y, w, h);
            m_window = [[NSWindow alloc] initWithContentRect:content_rect
                                                   styleMask:style
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
            if (!m_window) return;

            if (m_position.x < 0.0f || m_position.y < 0.0f) {
                [m_window center];
            }

            m_delegate = [[KTUIMacOSWindowDelegate alloc] init];
            m_delegate.ktuiWindow = this;
            m_window.delegate = m_delegate;

            m_view = [[KTUIMacOSView alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
            m_view.ktuiWindow = this;
            m_view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
            [m_view setWantsLayer:YES];
            [m_view registerForDraggedTypes:@[NSPasteboardTypeFileURL]];

            m_metal_layer = [CAMetalLayer layer];
            m_metal_layer.frame = m_view.bounds;
            m_metal_layer.autoresizingMask = kCALayerWidthSizable | kCALayerHeightSizable;
            m_metal_layer.hidden = YES;
            [m_view.layer addSublayer:m_metal_layer];
            m_view.metalLayer = m_metal_layer;

            m_window.contentView = m_view;
            m_window.acceptsMouseMovedEvents = YES;
            m_window.releasedWhenClosed = NO;

            if (desc.transparent) {
                m_window.opaque = NO;
                m_window.backgroundColor = [NSColor clearColor];
            }

            apply_chrome_style();
            set_title(m_title);
            set_min_size(m_min_size);
            set_max_size(m_max_size);
            set_always_on_top(m_always_on_top);

            if (desc.type == WindowType::Popup) {
                m_window.level = NSPopUpMenuWindowLevel;
                m_window.hasShadow = YES;
            }

            if (desc.parent_handle) {
                id parent_obj = (__bridge id)desc.parent_handle;
                if ([parent_obj isKindOfClass:[NSWindow class]]) {
                    [(NSWindow*)parent_obj addChildWindow:m_window ordered:NSWindowAbove];
                }
            }

            sync_metrics_from_nswindow();
        }
    }

    ~MacOSWindow() override {
        close();
    }

    Vec2 size() const override { return m_size; }

    void set_size(Vec2 new_size) override {
        m_size.x = std::clamp(new_size.x, m_min_size.x, m_max_size.x);
        m_size.y = std::clamp(new_size.y, m_min_size.y, m_max_size.y);
        if (m_window) {
            @autoreleasepool {
                [m_window setContentSize:NSMakeSize(m_size.x, m_size.y)];
                sync_metrics_from_nswindow();
            }
        }
        if (m_resize_handler) m_resize_handler(m_size);
    }

    Vec2 min_size() const override { return m_min_size; }
    void set_min_size(Vec2 min_sz) override {
        m_min_size = min_sz;
        if (m_window) {
            m_window.contentMinSize = NSMakeSize(std::max(1.0f, min_sz.x), std::max(1.0f, min_sz.y));
        }
    }

    Vec2 max_size() const override { return m_max_size; }
    void set_max_size(Vec2 max_sz) override {
        m_max_size = max_sz;
        if (m_window) {
            m_window.contentMaxSize = NSMakeSize(std::max(1.0f, max_sz.x), std::max(1.0f, max_sz.y));
        }
    }

    Vec2 position() const override { return m_position; }
    void set_position(Vec2 pos) override {
        m_position = pos;
        if (m_window) {
            @autoreleasepool {
                const CGFloat scr_h = primary_screen_height();
                const CGFloat win_h = m_window.frame.size.height;
                [m_window setFrameOrigin:NSMakePoint(pos.x, scr_h - pos.y - win_h)];
            }
        }
    }

    void center_on_screen() override {
        if (m_window) {
            @autoreleasepool {
                [m_window center];
                sync_metrics_from_nswindow();
            }
        }
    }

    Rect screen_bounds() const override {
        if (m_window) {
            @autoreleasepool {
                NSScreen* scr = m_window.screen ? m_window.screen : [NSScreen mainScreen];
                if (scr) {
                    NSRect f = scr.frame;
                    const CGFloat scr_h = primary_screen_height();
                    const float top = static_cast<float>(scr_h - NSMaxY(f));
                    return Rect::from_xywh(static_cast<float>(f.origin.x), top,
                                           static_cast<float>(f.size.width),
                                           static_cast<float>(f.size.height));
                }
            }
        }
        return Rect::from_xywh(0.0f, 0.0f, 1920.0f, 1080.0f);
    }

    void show() override {
        m_visible = true;
        if (m_window) {
            @autoreleasepool {
                [m_window makeKeyAndOrderFront:nil];
                if (!m_is_popup) {
                    if (@available(macOS 14.0, *)) {
                        [NSApp activate];
                    } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                        [NSApp activateIgnoringOtherApps:YES];
#pragma clang diagnostic pop
                    }
                }
                sync_metrics_from_nswindow();
                invalidate();
            }
        }
    }

    void hide() override {
        m_visible = false;
        if (m_window) {
            [m_window orderOut:nil];
        }
    }

    bool is_visible() const override {
        return m_window ? (m_window.visible != NO) : m_visible;
    }

    void minimize() override {
        if (m_window) {
            [m_window miniaturize:nil];
        }
    }

    void maximize() override {
        if (m_window) {
            if (m_window.isMiniaturized) {
                [m_window deminiaturize:nil];
            }
            if (!m_window.isZoomed) {
                [m_window zoom:nil];
            }
        }
    }

    void restore() override {
        if (m_window) {
            if (m_window.isMiniaturized) {
                [m_window deminiaturize:nil];
            } else if (m_window.isZoomed) {
                [m_window zoom:nil];
            }
        }
    }

    bool is_minimized() const override {
        return m_window ? (m_window.isMiniaturized != NO) : false;
    }

    bool is_maximized() const override {
        return m_window ? (m_window.isZoomed != NO) : false;
    }

    void set_fullscreen(bool fullscreen) override {
        if (m_window && (is_fullscreen() != fullscreen)) {
            [m_window toggleFullScreen:nil];
        }
    }

    bool is_fullscreen() const override {
        return m_window ? ((m_window.styleMask & NSWindowStyleMaskFullScreen) != 0) : false;
    }

    void activate() override {
        if (m_window) {
            [m_window makeKeyAndOrderFront:nil];
            if (@available(macOS 14.0, *)) {
                [NSApp activate];
            } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                [NSApp activateIgnoringOtherApps:YES];
#pragma clang diagnostic pop
            }
        }
    }

    bool is_active() const override {
        return m_window ? (m_window.isKeyWindow != NO) : false;
    }

    void focus() override { activate(); }
    bool has_focus() const override { return is_active(); }

    void set_always_on_top(bool always_on_top) override {
        m_always_on_top = always_on_top;
        if (m_window && !m_is_popup) {
            m_window.level = always_on_top ? NSFloatingWindowLevel : NSNormalWindowLevel;
        }
    }

    bool is_always_on_top() const override { return m_always_on_top; }

    void flash_taskbar(bool flash) override {
        if (flash) {
            [NSApp requestUserAttention:NSInformationalRequest];
        }
    }

    std::string title() const override { return m_title; }
    void set_title(const std::string& title) override {
        m_title = title;
        if (m_window) {
            NSString* s = [NSString stringWithUTF8String:m_title.c_str()];
            m_window.title = s ? s : @"";
        }
    }

    void set_icon(const std::string& icon_path) override {
        if (icon_path.empty()) return;
        @autoreleasepool {
            NSString* path = [NSString stringWithUTF8String:icon_path.c_str()];
            if (path) {
                NSImage* img = [[NSImage alloc] initWithContentsOfFile:path];
                if (img) {
                    [NSApp setApplicationIconImage:img];
                }
            }
        }
    }

    void set_resizable(bool resizable) override {
        m_resizable = resizable;
        if (m_window && !m_is_popup) {
            if (resizable) {
                m_window.styleMask |= NSWindowStyleMaskResizable;
            } else {
                m_window.styleMask &= ~NSWindowStyleMaskResizable;
            }
        }
    }

    bool is_resizable() const override { return m_resizable; }

    void set_opacity(float opacity) override {
        m_opacity = std::clamp(opacity, 0.0f, 1.0f);
        if (m_window) {
            m_window.alphaValue = m_opacity;
        }
    }

    float opacity() const override { return m_opacity; }

    void set_decorated(bool decorated) override {
        m_decorated = decorated;
        if (m_window && !m_is_popup) {
            m_window.styleMask = build_style_mask();
            apply_chrome_style();
        }
    }

    bool is_decorated() const override { return m_decorated; }

    void set_titlebar_hit_test_callback(Fn<TitlebarHitTest(PointF local_pos)> cb) override {
        m_hit_test_cb = std::move(cb);
    }

    float dpi_scale() const override { return m_dpi_scale; }
    float render_scale() const override { return m_dpi_scale; }
    uint32_t refresh_rate() const override { return m_refresh_rate; }

    void* get_native_handle() const override { return (__bridge void*)m_window; }
    void* get_compute_display() const override { return (__bridge void*)m_metal_layer; }

    void present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                              uint32_t dirty_x, uint32_t dirty_y,
                              uint32_t dirty_w, uint32_t dirty_h) override {
        if (!m_view || !rgba || width == 0 || height == 0) return;
        [m_view presentRGBA8:rgba
                       width:width
                      height:height
                      dirtyX:dirty_x
                      dirtyY:dirty_y
                      dirtyW:dirty_w
                      dirtyH:dirty_h];
    }

    void invalidate() override {
        if (m_paint_requested) {
            m_paint_requested();
        }
    }

    void on_paint_requested(Fn<void()> handler) override { m_paint_requested = std::move(handler); }

    void set_ime_enabled(bool enabled) override { m_ime_enabled = enabled; }
    void set_ime_cursor_rect(Rect cursor_rect) override { m_ime_cursor_rect = cursor_rect; }

    void set_a11y_bridge(IA11yBridge* bridge) override { m_a11y_bridge = bridge; }
    bool is_a11y_active() const noexcept override { return m_a11y_bridge != nullptr; }
    void notify_a11y_focus_changed(uint32_t node_id) override {
        if (!m_a11y_bridge || !m_window) return;
        m_a11y_bridge->ensure_a11y_tree_synced();
        if (const SemanticNode* sn = m_a11y_bridge->find_semantic_node(node_id)) {
            if (!sn->info.label.empty()) {
                notify_a11y_announcement(sn->info.label);
            }
        }
    }
    void notify_a11y_announcement(std::string_view text) override {
        if (text.empty() || !m_window) return;
        @autoreleasepool {
            NSString* msg = [[NSString alloc] initWithBytes:text.data()
                                                     length:text.size()
                                                   encoding:NSUTF8StringEncoding];
            if (msg) {
                NSDictionary* info = @{
                    NSAccessibilityAnnouncementKey: msg,
                    NSAccessibilityPriorityKey: @(NSAccessibilityPriorityHigh)
                };
                NSAccessibilityPostNotificationWithUserInfo(m_window, NSAccessibilityAnnouncementRequestedNotification, info);
            }
        }
    }

    void set_cursor(CursorShape cursor) override {
        if (m_cursor_shape == cursor) return;
        m_cursor_shape = cursor;
        NSCursor* nsc = [NSCursor arrowCursor];
        switch (cursor) {
            case CursorShape::IBeam:        nsc = [NSCursor IBeamCursor]; break;
            case CursorShape::PointingHand: nsc = [NSCursor pointingHandCursor]; break;
            case CursorShape::ResizeEW:     nsc = [NSCursor resizeLeftRightCursor]; break;
            case CursorShape::ResizeNS:     nsc = [NSCursor resizeUpDownCursor]; break;
            case CursorShape::Crosshair:    nsc = [NSCursor crosshairCursor]; break;
            case CursorShape::Forbidden:    nsc = [NSCursor operationNotAllowedCursor]; break;
            case CursorShape::ResizeNWSE:
            case CursorShape::ResizeNESW:
            case CursorShape::Defer:
            case CursorShape::Arrow:
            default:                        nsc = [NSCursor arrowCursor]; break;
        }
        [nsc set];
    }

    // ==================== macOS NSAccessibility 桥接 ====================
    void set_a11y_bridge(IA11yBridge* bridge) override {
        m_a11y_bridge = bridge;
    }

    bool is_a11y_active() const noexcept override {
        if (!m_a11y_bridge) return false;
        @autoreleasepool {
            return [[NSWorkspace sharedWorkspace] isVoiceOverEnabled] ? true : false;
        }
    }

    void notify_a11y_tree_updated() override {
        if (!m_view || !is_a11y_active()) return;
        @autoreleasepool {
            NSAccessibilityPostNotification(m_view, NSAccessibilityLayoutChangedNotification);
        }
    }

    void notify_a11y_focus_changed(uint32_t node_id) override {
        if (!m_view || !m_a11y_bridge || !is_a11y_active()) return;
        @autoreleasepool {
            if (const A11yNode* node = m_a11y_bridge->a11y_tree().find_node(node_id)) {
                std::string spoken = node->name;
                if (!node->value.empty()) {
                    if (!spoken.empty()) spoken += ", ";
                    spoken += node->value;
                }
                if (!spoken.empty()) {
                    notify_a11y_announcement(spoken);
                }
            }
            NSAccessibilityPostNotification(m_view, NSAccessibilityFocusedUIElementChangedNotification);
        }
    }

    void notify_a11y_announcement(std::string_view text) override {
        if (!m_window || text.empty()) return;
        @autoreleasepool {
            NSString* msg = [[NSString alloc] initWithBytes:text.data()
                                                     length:text.size()
                                                   encoding:NSUTF8StringEncoding];
            if (msg) {
                NSDictionary* info = @{
                    NSAccessibilityAnnouncementKey: msg,
                    NSAccessibilityPriorityKey: @(NSAccessibilityPriorityHigh)
                };
                NSAccessibilityPostNotificationWithUserInfo(
                    m_window, NSAccessibilityAnnouncementRequestedNotification, info);
            }
        }
    }

    void on_close_requested(Fn<bool()> handler) override { m_close_handler = std::move(handler); }
    void on_resized(Fn<void(Vec2)> handler) override { m_resize_handler = std::move(handler); }
    void on_moved(Fn<void(Vec2)> handler) override { m_move_handler = std::move(handler); }
    void on_dpi_changed(Fn<void(float)> handler) override { m_dpi_handler = std::move(handler); }
    void on_focus_changed(Fn<void(bool)> handler) override { m_focus_handler = std::move(handler); }

    void close() override {
        if (m_closed) return;
        m_closed = true;
        m_visible = false;
        if (m_view) {
            m_view.ktuiWindow = nullptr;
        }
        if (m_delegate) {
            m_delegate.ktuiWindow = nullptr;
        }
        if (m_window) {
            m_window.delegate = nil;
            [m_window orderOut:nil];
            [m_window close];
            m_window = nil;
        }
        m_view = nil;
        m_metal_layer = nil;
        m_delegate = nil;
    }

    // Internal callbacks invoked by KTUIMacOSView / KTUIMacOSWindowDelegate
    MacOSBackend* backend() const noexcept { return m_backend; }
    NSWindow* nswindow() const noexcept { return m_window; }
    bool ime_enabled() const noexcept { return m_ime_enabled; }
    Rect ime_cursor_rect() const noexcept { return m_ime_cursor_rect; }

    TitlebarHitTest hit_test_titlebar(PointF local_pos) const {
        if (m_hit_test_cb) {
            return m_hit_test_cb(local_pos);
        }
        return TitlebarHitTest::Client;
    }

    void handle_native_resize() {
        const Vec2 old_sz = m_size;
        sync_metrics_from_nswindow();
        if ((m_size.x != old_sz.x || m_size.y != old_sz.y) && m_resize_handler) {
            m_resize_handler(m_size);
        }
        invalidate();
    }

    void handle_native_move() {
        const Vec2 old_pos = m_position;
        sync_metrics_from_nswindow();
        if ((m_position.x != old_pos.x || m_position.y != old_pos.y) && m_move_handler) {
            m_move_handler(m_position);
        }
    }

    void handle_native_backing_change() {
        const float old_dpi = m_dpi_scale;
        sync_metrics_from_nswindow();
        if (std::fabs(m_dpi_scale - old_dpi) > 0.01f && m_dpi_handler) {
            m_dpi_handler(m_dpi_scale);
        }
        invalidate();
    }

    void handle_native_focus(bool focused) {
        if (m_focus_handler) {
            m_focus_handler(focused);
        }
    }

    bool handle_native_close_request() {
        if (m_close_handler && !m_close_handler()) {
            return false;
        }
        close();
        return true;
    }

    void dispatch_event(const PlatformEvent& pe);

private:
    NSWindowStyleMask build_style_mask() const {
        if (m_is_popup) {
            return NSWindowStyleMaskBorderless;
        }
        NSWindowStyleMask style = NSWindowStyleMaskTitled |
                                  NSWindowStyleMaskClosable |
                                  NSWindowStyleMaskMiniaturizable;
        if (m_resizable) {
            style |= NSWindowStyleMaskResizable;
        }
        if (!m_decorated) {
            style |= NSWindowStyleMaskFullSizeContentView;
        }
        return style;
    }

    void apply_chrome_style() {
        if (!m_window || m_is_popup) return;
        if (!m_decorated) {
            m_window.titlebarAppearsTransparent = YES;
            m_window.titleVisibility = NSWindowTitleHidden;
            [[m_window standardWindowButton:NSWindowCloseButton] setHidden:YES];
            [[m_window standardWindowButton:NSWindowMiniaturizeButton] setHidden:YES];
            [[m_window standardWindowButton:NSWindowZoomButton] setHidden:YES];
        } else {
            m_window.titlebarAppearsTransparent = NO;
            m_window.titleVisibility = NSWindowTitleVisible;
            [[m_window standardWindowButton:NSWindowCloseButton] setHidden:NO];
            [[m_window standardWindowButton:NSWindowMiniaturizeButton] setHidden:NO];
            [[m_window standardWindowButton:NSWindowZoomButton] setHidden:NO];
        }
    }

    void sync_metrics_from_nswindow() {
        if (!m_window) return;
        const NSRect content_frame = m_view
            ? m_view.bounds
            : [m_window contentRectForFrameRect:m_window.frame];
        m_size = Vec2{
            std::max(1.0f, static_cast<float>(content_frame.size.width)),
            std::max(1.0f, static_cast<float>(content_frame.size.height))
        };

        const CGFloat scr_h = primary_screen_height();
        const NSRect win_frame = m_window.frame;
        m_position = Vec2{
            static_cast<float>(win_frame.origin.x),
            static_cast<float>(scr_h - NSMaxY(win_frame))
        };

        const CGFloat scale = m_window.backingScaleFactor;
        m_dpi_scale = (scale >= 1.0) ? static_cast<float>(scale) : 1.0f;

        if (m_metal_layer) {
            m_metal_layer.contentsScale = m_dpi_scale;
        }
        if (m_view && m_view.layer) {
            m_view.layer.contentsScale = m_dpi_scale;
        }

        NSScreen* scr = m_window.screen ? m_window.screen : [NSScreen mainScreen];
        if (scr) {
            if (@available(macOS 12.0, *)) {
                const NSInteger fps = scr.maximumFramesPerSecond;
                if (fps >= 30 && fps <= 240) {
                    m_refresh_rate = static_cast<uint32_t>(fps);
                }
            }
        }
    }

    MacOSBackend* m_backend{nullptr};
    NSWindow* m_window{nil};
    KTUIMacOSView* m_view{nil};
    CAMetalLayer* m_metal_layer{nil};
    KTUIMacOSWindowDelegate* m_delegate{nil};

    std::string m_title;
    Vec2 m_size{800.0f, 600.0f};
    Vec2 m_min_size{100.0f, 100.0f};
    Vec2 m_max_size{16384.0f, 16384.0f};
    Vec2 m_position{100.0f, 100.0f};
    bool m_visible{false};
    bool m_always_on_top{false};
    bool m_resizable{true};
    bool m_decorated{false};
    bool m_is_popup{false};
    bool m_closed{false};
    bool m_ime_enabled{false};
    float m_opacity{1.0f};
    float m_dpi_scale{1.0f};
    uint32_t m_refresh_rate{60};
    Rect m_ime_cursor_rect{};
    CursorShape m_cursor_shape{CursorShape::Arrow};
    IA11yBridge* m_a11y_bridge{nullptr};

    Fn<TitlebarHitTest(PointF)> m_hit_test_cb;
    Fn<void()> m_paint_requested;
    Fn<bool()> m_close_handler;
    Fn<void(Vec2)> m_resize_handler;
    Fn<void(Vec2)> m_move_handler;
    Fn<void(float)> m_dpi_handler;
    Fn<void(bool)> m_focus_handler;
    IA11yBridge* m_a11y_bridge{nullptr};
};

// ==================== MacOSBackend ====================

class MacOSBackend final : public IPlatformBackend {
public:
    MacOSBackend() = default;
    ~MacOSBackend() override { shutdown(); }

    bool init() override {
        @autoreleasepool {
            [NSApplication sharedApplication];
            [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

            if (![NSApp mainMenu]) {
                m_app_actions = [[KTUIMacOSAppActions alloc] init];
                m_app_actions.backend = this;

                NSMenu* menubar = [[NSMenu alloc] init];
                NSMenuItem* app_item = [[NSMenuItem alloc] init];
                [menubar addItem:app_item];
                NSMenu* app_menu = [[NSMenu alloc] init];
                NSString* app_name = [[NSProcessInfo processInfo] processName];
                NSMenuItem* quit_item = [[NSMenuItem alloc]
                    initWithTitle:[NSString stringWithFormat:@"Quit %@", app_name]
                           action:@selector(onQuitMenu:)
                    keyEquivalent:@"q"];
                quit_item.target = m_app_actions;
                [app_menu addItem:quit_item];
                [app_item setSubmenu:app_menu];
                [NSApp setMainMenu:menubar];
            }

            if (!m_finished_launching) {
                [NSApp finishLaunching];
                m_finished_launching = true;
            }
        }
        return true;
    }

    void poll_events() override {
        m_dispatcher.process_tasks();
        m_vsync.step(1.0 / 60.0);

        @autoreleasepool {
            while (true) {
                NSEvent* ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                 untilDate:[NSDate distantPast]
                                                    inMode:NSDefaultRunLoopMode
                                                   dequeue:YES];
                if (!ev) break;
                [NSApp sendEvent:ev];
            }
            [NSApp updateWindows];
        }
    }

    void wait_events(uint32_t timeout_ms = 0) override {
        m_dispatcher.process_tasks();

        @autoreleasepool {
            NSDate* until = (timeout_ms == 0)
                ? [NSDate distantFuture]
                : [NSDate dateWithTimeIntervalSinceNow:static_cast<double>(timeout_ms) / 1000.0];
            NSEvent* ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                             untilDate:until
                                                inMode:NSDefaultRunLoopMode
                                               dequeue:YES];
            if (ev) {
                [NSApp sendEvent:ev];
            }
        }
        poll_events();
    }

    void wake() override {
        @autoreleasepool {
            NSEvent* ev = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                             location:NSMakePoint(0, 0)
                                        modifierFlags:0
                                            timestamp:0
                                         windowNumber:0
                                              context:nil
                                              subtype:0
                                                data1:0
                                                data2:0];
            if (ev) {
                [NSApp postEvent:ev atStart:NO];
            }
        }
    }

    bool quit_requested() const noexcept override { return m_quit_requested; }

    void post_quit(int /*exit_code*/ = 0) override {
        m_quit_requested = true;
        wake();
    }

    std::unique_ptr<IPlatformWindow> create_window(const WindowDesc& desc) override {
        return std::make_unique<MacOSWindow>(desc, this);
    }

    IPlatformDispatcher& get_dispatcher() override { return m_dispatcher; }
    IVSyncSource& get_vsync_source() override { return m_vsync; }
    IFontResolver& get_font_resolver() override { return m_font_resolver; }

    std::string get_clipboard_text() const override {
        @autoreleasepool {
            NSPasteboard* pb = [NSPasteboard generalPasteboard];
            NSString* str = [pb stringForType:NSPasteboardTypeString];
            if (str) {
                const char* utf8 = [str UTF8String];
                return utf8 ? std::string(utf8) : std::string{};
            }
        }
        return {};
    }

    void set_clipboard_text(const std::string& utf8_text) override {
        @autoreleasepool {
            NSPasteboard* pb = [NSPasteboard generalPasteboard];
            [pb clearContents];
            NSString* str = [[NSString alloc] initWithBytes:utf8_text.data()
                                                     length:utf8_text.size()
                                                   encoding:NSUTF8StringEncoding];
            if (str) {
                [pb setString:str forType:NSPasteboardTypeString];
            }
        }
    }

    void set_event_callback(Fn<void(const PlatformEvent&)> callback) override {
        m_event_callback = std::move(callback);
    }

    void dispatch(const PlatformEvent& pe) {
        if (m_event_callback) {
            m_event_callback(pe);
        }
    }

    void shutdown() override {
        if (m_app_actions) {
            m_app_actions.backend = nullptr;
            m_app_actions = nil;
        }
    }

private:
    HeadlessDispatcher m_dispatcher;
    HeadlessVSyncSource m_vsync;
    DefaultFontResolver m_font_resolver;
    KTUIMacOSAppActions* m_app_actions{nil};
    Fn<void(const PlatformEvent&)> m_event_callback;
    bool m_finished_launching{false};
    bool m_quit_requested{false};
};

void MacOSWindow::dispatch_event(const PlatformEvent& pe) {
    if (m_backend) {
        m_backend->dispatch(pe);
    }
}

std::unique_ptr<IPlatformBackend> create_apple_platform_backend() {
    return std::make_unique<MacOSBackend>();
}

// ==================== Native Dialog / Clipboard / Wallpaper Helpers ====================

FileDialogResult macos_show_file_dialog(const FileDialogOptions& opt) {
    FileDialogResult result;
    @autoreleasepool {
        auto apply_filters = [&](NSSavePanel* panel) {
            if (opt.filters.empty()) return;
            NSMutableArray<NSString*>* exts = [NSMutableArray array];
            for (const auto& f : opt.filters) {
                std::string p = f.pattern;
                size_t pos = 0;
                while (pos < p.size()) {
                    size_t sc = p.find(';', pos);
                    std::string tok = (sc == std::string::npos) ? p.substr(pos) : p.substr(pos, sc - pos);
                    if (tok == "*" || tok == "*.*") {
                        return;
                    }
                    if (tok.size() >= 3 && tok[0] == '*' && tok[1] == '.') {
                        NSString* ext = [NSString stringWithUTF8String:tok.substr(2).c_str()];
                        if (ext && ext.length > 0) [exts addObject:ext];
                    }
                    if (sc == std::string::npos) break;
                    pos = sc + 1;
                }
            }
            if (exts.count == 0) return;
#if __has_include(<UniformTypeIdentifiers/UniformTypeIdentifiers.h>)
            if (@available(macOS 11.0, *)) {
                NSMutableArray<UTType*>* ut_types = [NSMutableArray array];
                for (NSString* ext in exts) {
                    UTType* ut = [UTType typeWithFilenameExtension:ext];
                    if (ut) [ut_types addObject:ut];
                }
                if (ut_types.count > 0) {
                    panel.allowedContentTypes = ut_types;
                    return;
                }
            }
#endif
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            panel.allowedFileTypes = exts;
#pragma clang diagnostic pop
        };

        if (opt.kind == FileDialogKind::SaveFile) {
            NSSavePanel* panel = [NSSavePanel savePanel];
            if (!opt.title.empty()) {
                NSString* t = [NSString stringWithUTF8String:opt.title.c_str()];
                panel.title = t ? t : @"";
            }
            if (!opt.default_name.empty()) {
                NSString* n = [NSString stringWithUTF8String:opt.default_name.c_str()];
                panel.nameFieldStringValue = n ? n : @"";
            }
            if (!opt.default_dir.empty()) {
                NSString* dir = [NSString stringWithUTF8String:opt.default_dir.c_str()];
                if (dir) panel.directoryURL = [NSURL fileURLWithPath:dir isDirectory:YES];
            }
            apply_filters(panel);
            if ([panel runModal] == NSModalResponseOK && panel.URL) {
                const char* p = panel.URL.path.UTF8String;
                if (p && *p) {
                    result.paths.emplace_back(p);
                    result.accepted = true;
                }
            }
        } else {
            NSOpenPanel* panel = [NSOpenPanel openPanel];
            panel.canChooseFiles = (opt.kind != FileDialogKind::SelectFolder);
            panel.canChooseDirectories = (opt.kind == FileDialogKind::SelectFolder);
            panel.allowsMultipleSelection = (opt.kind == FileDialogKind::OpenMultipleFiles);
            if (!opt.title.empty()) {
                NSString* t = [NSString stringWithUTF8String:opt.title.c_str()];
                panel.title = t ? t : @"";
            }
            if (!opt.default_dir.empty()) {
                NSString* dir = [NSString stringWithUTF8String:opt.default_dir.c_str()];
                if (dir) panel.directoryURL = [NSURL fileURLWithPath:dir isDirectory:YES];
            }
            if (opt.kind != FileDialogKind::SelectFolder) {
                apply_filters(panel);
            }
            if ([panel runModal] == NSModalResponseOK) {
                for (NSURL* url in panel.URLs) {
                    const char* p = url.path.UTF8String;
                    if (p && *p) result.paths.emplace_back(p);
                }
                result.accepted = !result.paths.empty();
            }
        }
    }
    return result;
}

bool macos_clipboard_has_image() {
    @autoreleasepool {
        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        return [pb canReadObjectForClasses:@[[NSImage class]] options:@{}] != NO;
    }
}

ClipboardImage macos_clipboard_get_image() {
    ClipboardImage out;
    @autoreleasepool {
        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        NSArray<NSImage*>* imgs = [pb readObjectsForClasses:@[[NSImage class]] options:@{}];
        if (imgs.count == 0) return out;
        NSImage* img = imgs[0];
        CGImageRef cg = [img CGImageForProposedRect:nil context:nil hints:nil];
        if (!cg) return out;
        const size_t w = CGImageGetWidth(cg);
        const size_t h = CGImageGetHeight(cg);
        if (w == 0 || h == 0 || w > 4096 || h > 4096) return out;

        out.width = static_cast<uint32_t>(w);
        out.height = static_cast<uint32_t>(h);
        out.rgba8.assign(w * h * 4u, 0);

        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        constexpr CGBitmapInfo kRgbaBitmapInfo =
            static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast) |
            static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big);
        CGContextRef ctx = CGBitmapContextCreate(
            out.rgba8.data(), w, h, 8, w * 4u, cs, kRgbaBitmapInfo);
        CGColorSpaceRelease(cs);
        if (!ctx) {
            out = ClipboardImage{};
            return out;
        }
        CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), cg);
        CGContextRelease(ctx);
    }
    return out;
}

bool macos_clipboard_set_image(const ClipboardImage& image) {
    if (!image.valid()) return false;
    @autoreleasepool {
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGDataProviderRef provider = CGDataProviderCreateWithData(
            nullptr, image.rgba8.data(), image.rgba8.size(), nullptr);
        constexpr CGBitmapInfo kRgbaBitmapInfo =
            static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast) |
            static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big);
        CGImageRef cg = CGImageCreate(
            image.width, image.height, 8, 32, static_cast<size_t>(image.width) * 4u, cs,
            kRgbaBitmapInfo,
            provider, nullptr, false, kCGRenderingIntentDefault);
        CGDataProviderRelease(provider);
        CGColorSpaceRelease(cs);
        if (!cg) return false;

        NSImage* nsimg = [[NSImage alloc] initWithCGImage:cg size:NSMakeSize(image.width, image.height)];
        CGImageRelease(cg);
        if (!nsimg) return false;

        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        return [pb writeObjects:@[nsimg]] != NO;
    }
}

bool macos_clipboard_has_files() {
    @autoreleasepool {
        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        NSDictionary* opts = @{NSPasteboardURLReadingFileURLsOnlyKey: @YES};
        return [pb canReadObjectForClasses:@[[NSURL class]] options:opts] != NO;
    }
}

std::vector<std::string> macos_clipboard_get_files() {
    std::vector<std::string> out;
    @autoreleasepool {
        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        NSDictionary* opts = @{NSPasteboardURLReadingFileURLsOnlyKey: @YES};
        NSArray<NSURL*>* urls = [pb readObjectsForClasses:@[[NSURL class]] options:opts];
        for (NSURL* u in urls) {
            const char* p = u.path.UTF8String;
            if (p && *p) out.emplace_back(p);
        }
    }
    return out;
}

bool macos_clipboard_set_files(const std::vector<std::string>& paths) {
    if (paths.empty()) return false;
    @autoreleasepool {
        NSMutableArray<NSURL*>* urls = [NSMutableArray arrayWithCapacity:paths.size()];
        for (const auto& p : paths) {
            NSString* s = [NSString stringWithUTF8String:p.c_str()];
            if (s) {
                [urls addObject:[NSURL fileURLWithPath:s]];
            }
        }
        if (urls.count == 0) return false;
        NSPasteboard* pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        return [pb writeObjects:urls] != NO;
    }
}

std::string macos_get_desktop_wallpaper_path() {
    @autoreleasepool {
        NSScreen* scr = [NSScreen mainScreen];
        if (!scr) return {};
        NSURL* url = [[NSWorkspace sharedWorkspace] desktopImageURLForScreen:scr];
        if (url && url.isFileURL) {
            const char* p = url.path.UTF8String;
            if (p && *p) return std::string(p);
        }
    }
    return {};
}

} // namespace ktui

// ==================== Objective-C Class Implementations ====================

@implementation KTUIMacOSAppActions
- (void)onQuitMenu:(id)sender {
    (void)sender;
    if (self.backend) {
        self.backend->post_quit(0);
    }
}
@end

@implementation KTUIMacOSWindowDelegate
- (void)windowDidResize:(NSNotification*)notification {
    (void)notification;
    if (self.ktuiWindow) {
        self.ktuiWindow->handle_native_resize();
    }
}

- (void)windowDidMove:(NSNotification*)notification {
    (void)notification;
    if (self.ktuiWindow) {
        self.ktuiWindow->handle_native_move();
    }
}

- (void)windowDidChangeBackingProperties:(NSNotification*)notification {
    (void)notification;
    if (self.ktuiWindow) {
        self.ktuiWindow->handle_native_backing_change();
    }
}

- (void)windowDidBecomeKey:(NSNotification*)notification {
    (void)notification;
    if (self.ktuiWindow) {
        self.ktuiWindow->handle_native_focus(true);
    }
}

- (void)windowDidResignKey:(NSNotification*)notification {
    (void)notification;
    if (self.ktuiWindow) {
        self.ktuiWindow->handle_native_focus(false);
    }
}

- (BOOL)windowShouldClose:(NSWindow*)sender {
    (void)sender;
    if (self.ktuiWindow) {
        return self.ktuiWindow->handle_native_close_request() ? YES : NO;
    }
    return YES;
}
@end

@implementation KTUIMacOSView {
    NSMutableString* _markedText;
    NSRange _markedRange;
    NSRange _selectedRange;
    std::vector<uint8_t> _presentBuf;
    uint32_t _presentW;
    uint32_t _presentH;
    NSTrackingArea* _trackingArea;
}

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self) {
        _markedText = [[NSMutableString alloc] init];
        _markedRange = NSMakeRange(NSNotFound, 0);
        _selectedRange = NSMakeRange(0, 0);
        _presentW = 0;
        _presentH = 0;
    }
    return self;
}

- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)canBecomeKeyView { return YES; }

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_trackingArea) {
        [self removeTrackingArea:_trackingArea];
        _trackingArea = nil;
    }
    NSTrackingAreaOptions opts = NSTrackingMouseMoved |
                                 NSTrackingMouseEnteredAndExited |
                                 NSTrackingActiveAlways |
                                 NSTrackingInVisibleRect;
    _trackingArea = [[NSTrackingArea alloc] initWithRect:self.bounds
                                                 options:opts
                                                   owner:self
                                                userInfo:nil];
    [self addTrackingArea:_trackingArea];
}

- (void)setMetalActive:(BOOL)active {
    if (self.metalLayer) {
        self.metalLayer.hidden = !active;
    }
}

- (void)presentRGBA8:(const uint8_t*)rgba
               width:(uint32_t)width
              height:(uint32_t)height
              dirtyX:(uint32_t)dx
              dirtyY:(uint32_t)dy
              dirtyW:(uint32_t)dw
              dirtyH:(uint32_t)dh {
    if (!rgba || width == 0 || height == 0) return;

    [self setMetalActive:NO];

    const size_t total_bytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    if (_presentW != width || _presentH != height || _presentBuf.size() != total_bytes) {
        _presentW = width;
        _presentH = height;
        _presentBuf.assign(rgba, rgba + total_bytes);
    } else if (dx < width && dy < height && dw > 0 && dh > 0) {
        const uint32_t cw = std::min(dw, width - dx);
        const uint32_t ch = std::min(dh, height - dy);
        const size_t copy_bytes = static_cast<size_t>(cw) * 4u;
        for (uint32_t row = 0; row < ch; ++row) {
            const size_t off = (static_cast<size_t>(dy + row) * width + dx) * 4u;
            std::memcpy(_presentBuf.data() + off, rgba + off, copy_bytes);
        }
    }

    CFDataRef cf_data = CFDataCreate(kCFAllocatorDefault, _presentBuf.data(),
                                     static_cast<CFIndex>(total_bytes));
    if (!cf_data) return;
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(cf_data);
    CFRelease(cf_data);
    if (!provider) return;

    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    constexpr CGBitmapInfo kRgbaBitmapInfo =
        static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast) |
        static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big);
    CGImageRef cg_img = CGImageCreate(
        width, height, 8, 32, static_cast<size_t>(width) * 4u, cs,
        kRgbaBitmapInfo,
        provider, nullptr, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(cs);
    CGDataProviderRelease(provider);
    if (!cg_img) return;

    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    if (self.window) {
        self.layer.contentsScale = self.window.backingScaleFactor;
    }
    self.layer.contents = (__bridge id)cg_img;
    [CATransaction commit];
    CGImageRelease(cg_img);
}

- (ktui::PointF)localPointFromEvent:(NSEvent*)event {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    return ktui::PointF{static_cast<float>(p.x), static_cast<float>(p.y)};
}

- (void)emitPointer:(ktui::PlatformEventType)type
              event:(NSEvent*)event
             button:(ktui::PointerButton)btn
            buttons:(uint32_t)mask {
    if (!self.ktuiWindow) return;
    ktui::PlatformEvent pe{};
    pe.type = type;
    pe.window_handle = self.ktuiWindow->get_native_handle();
    pe.position = [self localPointFromEvent:event];
    pe.button = btn;
    pe.buttons = mask;
    pe.device_kind = ktui::PointerDeviceKind::Mouse;
    pe.modifiers = ktui::macos_flags_to_modifiers(event.modifierFlags);
    pe.timestamp_ms = static_cast<uint64_t>(event.timestamp * 1000.0);
    self.ktuiWindow->dispatch_event(pe);
}

static uint32_t macos_pressed_buttons() noexcept {
    NSUInteger pressed = [NSEvent pressedMouseButtons];
    uint32_t mask = ktui::PointerButtons::kNone;
    if (pressed & (1u << 0)) mask |= ktui::PointerButtons::kPrimary;
    if (pressed & (1u << 1)) mask |= ktui::PointerButtons::kSecondary;
    if (pressed & (1u << 2)) mask |= ktui::PointerButtons::kMiddle;
    if (pressed & (1u << 3)) mask |= ktui::PointerButtons::kBack;
    if (pressed & (1u << 4)) mask |= ktui::PointerButtons::kForward;
    return mask;
}

- (void)mouseDown:(NSEvent*)event {
    if (self.ktuiWindow && !self.ktuiWindow->is_decorated()) {
        ktui::PointF local_pt = [self localPointFromEvent:event];
        ktui::TitlebarHitTest ht = self.ktuiWindow->hit_test_titlebar(local_pt);
        if (ht == ktui::TitlebarHitTest::Caption) {
            if (event.clickCount == 2 && self.ktuiWindow->is_resizable()) {
                [self.window performZoom:nil];
                return;
            }
            [self.window performWindowDragWithEvent:event];
            return;
        }
    }
    [self emitPointer:ktui::PlatformEventType::PointerDown event:event
               button:ktui::PointerButton::Primary
              buttons:(macos_pressed_buttons() | ktui::PointerButtons::kPrimary)];
}

- (void)mouseUp:(NSEvent*)event {
    [self emitPointer:ktui::PlatformEventType::PointerUp event:event
               button:ktui::PointerButton::Primary buttons:macos_pressed_buttons()];
}

- (void)rightMouseDown:(NSEvent*)event {
    [self emitPointer:ktui::PlatformEventType::PointerDown event:event
               button:ktui::PointerButton::Secondary
              buttons:(macos_pressed_buttons() | ktui::PointerButtons::kSecondary)];
}

- (void)rightMouseUp:(NSEvent*)event {
    [self emitPointer:ktui::PlatformEventType::PointerUp event:event
               button:ktui::PointerButton::Secondary buttons:macos_pressed_buttons()];
}

- (void)otherMouseDown:(NSEvent*)event {
    ktui::PointerButton btn = (event.buttonNumber == 3) ? ktui::PointerButton::Back
                            : (event.buttonNumber == 4) ? ktui::PointerButton::Forward
                                                        : ktui::PointerButton::Auxiliary;
    [self emitPointer:ktui::PlatformEventType::PointerDown event:event
               button:btn buttons:(macos_pressed_buttons() | ktui::PointerButtons::from_button(btn))];
}

- (void)otherMouseUp:(NSEvent*)event {
    ktui::PointerButton btn = (event.buttonNumber == 3) ? ktui::PointerButton::Back
                            : (event.buttonNumber == 4) ? ktui::PointerButton::Forward
                                                        : ktui::PointerButton::Auxiliary;
    [self emitPointer:ktui::PlatformEventType::PointerUp event:event
               button:btn buttons:macos_pressed_buttons()];
}

- (void)mouseMoved:(NSEvent*)event {
    [self emitPointer:ktui::PlatformEventType::PointerHover event:event
               button:ktui::PointerButton::None buttons:ktui::PointerButtons::kNone];
}

- (void)mouseDragged:(NSEvent*)event {
    [self emitPointer:ktui::PlatformEventType::PointerMove event:event
               button:ktui::PointerButton::Primary
              buttons:(macos_pressed_buttons() | ktui::PointerButtons::kPrimary)];
}

- (void)rightMouseDragged:(NSEvent*)event {
    [self emitPointer:ktui::PlatformEventType::PointerMove event:event
               button:ktui::PointerButton::Secondary
              buttons:(macos_pressed_buttons() | ktui::PointerButtons::kSecondary)];
}

- (void)otherMouseDragged:(NSEvent*)event {
    [self emitPointer:ktui::PlatformEventType::PointerMove event:event
               button:ktui::PointerButton::Auxiliary buttons:macos_pressed_buttons()];
}

- (void)mouseExited:(NSEvent*)event {
    (void)event;
    if (!self.ktuiWindow) return;
    ktui::PlatformEvent pe{};
    pe.type = ktui::PlatformEventType::PointerRemoved;
    pe.window_handle = self.ktuiWindow->get_native_handle();
    pe.device_kind = ktui::PointerDeviceKind::Mouse;
    pe.position = ktui::PointF{-1.0f, -1.0f};
    self.ktuiWindow->dispatch_event(pe);
}

- (void)magnifyWithEvent:(NSEvent*)event {
    if (!self.ktuiWindow) return;
    ktui::PlatformEvent pe{};
    pe.window_handle = self.ktuiWindow->get_native_handle();
    pe.device_kind = ktui::PointerDeviceKind::Trackpad;
    pe.pointer_id = 100u;
    pe.position = [self localPointFromEvent:event];
    pe.scale = 1.0f + static_cast<float>(event.magnification);
    pe.modifiers = ktui::macos_flags_to_modifiers(event.modifierFlags);
    pe.timestamp_ms = static_cast<uint64_t>(event.timestamp * 1000.0);
    if (event.phase == NSEventPhaseBegan) pe.type = ktui::PlatformEventType::PointerPanZoomStart;
    else if (event.phase == NSEventPhaseEnded || event.phase == NSEventPhaseCancelled) pe.type = ktui::PlatformEventType::PointerPanZoomEnd;
    else pe.type = ktui::PlatformEventType::PointerPanZoomUpdate;
    self.ktuiWindow->dispatch_event(pe);
}

- (void)scrollWheel:(NSEvent*)event {
    if (!self.ktuiWindow) return;
    ktui::PlatformEvent pe{};
    pe.type = ktui::PlatformEventType::PointerScroll;
    pe.window_handle = self.ktuiWindow->get_native_handle();
    pe.position = [self localPointFromEvent:event];
    const float mult = event.hasPreciseScrollingDeltas ? 1.0f : 12.0f;
    pe.delta = ktui::Vec2{
        -static_cast<float>(event.scrollingDeltaX) * mult,
        -static_cast<float>(event.scrollingDeltaY) * mult
    };
    pe.modifiers = ktui::macos_flags_to_modifiers(event.modifierFlags);
    pe.timestamp_ms = static_cast<uint64_t>(event.timestamp * 1000.0);
    self.ktuiWindow->dispatch_event(pe);
}

static uint32_t first_char_cp(NSString* s) noexcept {
    return (s && s.length > 0) ? static_cast<uint32_t>([s characterAtIndex:0]) : 0u;
}

- (void)keyDown:(NSEvent*)event {
    if (!self.ktuiWindow) return;

    const bool had_marked = [self hasMarkedText] != NO;
    const ktui::KeyModifiers mods = ktui::macos_flags_to_modifiers(event.modifierFlags);
    const ktui::PhysicalKeyboardKey phys = ktui::key_map::macos_keycode_to_physical(event.keyCode);
    const ktui::LogicalKeyboardKey logi = ktui::key_map::macos_keycode_to_logical(
        event.keyCode, first_char_cp(event.charactersIgnoringModifiers));

    if (!had_marked) {
        ktui::PlatformEvent pe_down{};
        pe_down.type = event.isARepeat ? ktui::PlatformEventType::KeyRepeat : ktui::PlatformEventType::KeyDown;
        pe_down.window_handle = self.ktuiWindow->get_native_handle();
        pe_down.physical_key = phys;
        pe_down.logical_key = logi;
        pe_down.modifiers = mods;
        pe_down.timestamp_ms = static_cast<uint64_t>(event.timestamp * 1000.0);
        self.ktuiWindow->dispatch_event(pe_down);
    }

    if (self.ktuiWindow && !mods.ctrl && !mods.meta && !mods.alt) {
        if (self.ktuiWindow->ime_enabled()) {
            [self interpretKeyEvents:@[event]];
        } else if (!had_marked && event.characters && event.characters.length > 0) {
            unichar ch0 = [event.characters characterAtIndex:0];
            if (ch0 >= 0x20 && ch0 != 0x7F && !(ch0 >= 0xF700 && ch0 <= 0xF8FF)) {
                const char* utf8 = [event.characters UTF8String];
                if (utf8 && *utf8) {
                    ktui::PlatformEvent pe_commit{};
                    pe_commit.type = ktui::PlatformEventType::ImeCommit;
                    pe_commit.window_handle = self.ktuiWindow->get_native_handle();
                    pe_commit.text = utf8;
                    pe_commit.modifiers = mods;
                    self.ktuiWindow->dispatch_event(pe_commit);
                }
            }
        }
    }
}

- (void)keyUp:(NSEvent*)event {
    if (!self.ktuiWindow) return;
    ktui::PlatformEvent pe{};
    pe.type = ktui::PlatformEventType::KeyUp;
    pe.window_handle = self.ktuiWindow->get_native_handle();
    pe.physical_key = ktui::key_map::macos_keycode_to_physical(event.keyCode);
    pe.logical_key = ktui::key_map::macos_keycode_to_logical(
        event.keyCode, first_char_cp(event.charactersIgnoringModifiers));
    pe.modifiers = ktui::macos_flags_to_modifiers(event.modifierFlags);
    pe.timestamp_ms = static_cast<uint64_t>(event.timestamp * 1000.0);
    self.ktuiWindow->dispatch_event(pe);
}

- (void)flagsChanged:(NSEvent*)event {
    if (!self.ktuiWindow) return;
    const ktui::KeyModifiers mods = ktui::macos_flags_to_modifiers(event.modifierFlags);
    const ktui::PhysicalKeyboardKey phys = ktui::key_map::macos_keycode_to_physical(event.keyCode);
    const ktui::LogicalKeyboardKey logi = ktui::key_map::macos_keycode_to_logical(event.keyCode, 0u);
    bool pressed = false;
    if (ktui::LogicalKey::is_shift(logi)) pressed = mods.shift;
    else if (ktui::LogicalKey::is_control(logi)) pressed = mods.ctrl;
    else if (ktui::LogicalKey::is_alt(logi)) pressed = mods.alt;
    else if (ktui::LogicalKey::is_meta(logi)) pressed = mods.meta;

    ktui::PlatformEvent pe{};
    pe.type = pressed ? ktui::PlatformEventType::KeyDown : ktui::PlatformEventType::KeyUp;
    pe.window_handle = self.ktuiWindow->get_native_handle();
    pe.physical_key = phys;
    pe.logical_key = logi;
    pe.modifiers = mods;
    pe.timestamp_ms = static_cast<uint64_t>(event.timestamp * 1000.0);
    self.ktuiWindow->dispatch_event(pe);
}

// ==================== NSTextInputClient ====================

- (void)doCommandBySelector:(SEL)selector {
    (void)selector;
}

- (BOOL)hasMarkedText {
    return _markedText.length > 0;
}

- (NSRange)markedRange {
    return _markedText.length > 0 ? _markedRange : NSMakeRange(NSNotFound, 0);
}

- (NSRange)selectedRange {
    return _selectedRange;
}

- (void)setMarkedText:(id)string
        selectedRange:(NSRange)selectedRange
     replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    NSString* str = [string isKindOfClass:[NSAttributedString class]]
        ? [(NSAttributedString*)string string]
        : (NSString*)string;
    [_markedText setString:(str ? str : @"")];
    _markedRange = (_markedText.length > 0) ? NSMakeRange(0, _markedText.length) : NSMakeRange(NSNotFound, 0);
    _selectedRange = selectedRange;

    if (self.ktuiWindow) {
        ktui::PlatformEvent pe{};
        pe.type = ktui::PlatformEventType::ImeComposition;
        pe.window_handle = self.ktuiWindow->get_native_handle();
        const char* utf8 = [_markedText UTF8String];
        pe.text = utf8 ? utf8 : "";
        pe.ime_cursor_byte = ktui::utf16_index_to_utf8_byte(_markedText, selectedRange.location);
        self.ktuiWindow->dispatch_event(pe);
    }
}

- (void)unmarkText {
    if (_markedText.length > 0) {
        [_markedText setString:@""];
        _markedRange = NSMakeRange(NSNotFound, 0);
        _selectedRange = NSMakeRange(0, 0);
        if (self.ktuiWindow) {
            ktui::PlatformEvent pe{};
            pe.type = ktui::PlatformEventType::ImeComposition;
            pe.window_handle = self.ktuiWindow->get_native_handle();
            pe.ime_cursor_byte = 0;
            self.ktuiWindow->dispatch_event(pe);
        }
    }
}

- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText {
    return @[];
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range
                                               actualRange:(NSRangePointer)actualRange {
    (void)range;
    (void)actualRange;
    return nil;
}

- (void)insertText:(id)string replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    NSString* str = [string isKindOfClass:[NSAttributedString class]]
        ? [(NSAttributedString*)string string]
        : (NSString*)string;
    [_markedText setString:@""];
    _markedRange = NSMakeRange(NSNotFound, 0);
    _selectedRange = NSMakeRange(0, 0);

    if (!self.ktuiWindow || !str || str.length == 0) return;
    unichar ch0 = [str characterAtIndex:0];
    if (ch0 < 0x20 || ch0 == 0x7F || (ch0 >= 0xF700 && ch0 <= 0xF8FF)) {
        return;
    }
    const char* utf8 = [str UTF8String];
    if (utf8 && *utf8) {
        ktui::PlatformEvent pe{};
        pe.type = ktui::PlatformEventType::ImeCommit;
        pe.window_handle = self.ktuiWindow->get_native_handle();
        pe.text = utf8;
        self.ktuiWindow->dispatch_event(pe);
    }
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    (void)point;
    return NSNotFound;
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    if (actualRange) *actualRange = NSMakeRange(0, 0);
    if (!self.ktuiWindow || !self.window) return NSZeroRect;

    const ktui::Rect r = self.ktuiWindow->ime_cursor_rect();
    const NSRect local_rect = NSMakeRect(r.min_x, r.min_y,
                                         std::max(1.0f, r.width()),
                                         std::max(16.0f, r.height()));
    const NSRect win_rect = [self convertRect:local_rect toView:nil];
    return [self.window convertRectToScreen:win_rect];
}

// ==================== NSDraggingDestination ====================

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    (void)sender;
    return NSDragOperationCopy;
}

- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
    (void)sender;
    return NSDragOperationCopy;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    if (!self.ktuiWindow) return NO;
    NSPasteboard* pb = [sender draggingPasteboard];
    NSDictionary* opts = @{NSPasteboardURLReadingFileURLsOnlyKey: @YES};
    NSArray<NSURL*>* urls = [pb readObjectsForClasses:@[[NSURL class]] options:opts];
    if (urls.count == 0) return NO;

    ktui::PlatformEvent pe{};
    pe.type = ktui::PlatformEventType::FileDrop;
    pe.window_handle = self.ktuiWindow->get_native_handle();
    NSPoint pt = [self convertPoint:[sender draggingLocation] fromView:nil];
    pe.position = ktui::PointF{static_cast<float>(pt.x), static_cast<float>(pt.y)};
    for (NSURL* u in urls) {
        const char* path = u.path.UTF8String;
        if (path && *path) {
            pe.dropped_files.emplace_back(path);
        }
    }
    if (pe.dropped_files.empty()) return NO;
    self.ktuiWindow->dispatch_event(pe);
    return YES;
}

@end

// ==================== macOS Native System Tray (NSStatusBar + NSMenu) ====================

@interface KTUIMacOSTrayTarget : NSObject
@property (nonatomic, assign) ktui::Fn<void(size_t)>* callbackPtr;
- (void)onMenuItem:(id)sender;
@end

@implementation KTUIMacOSTrayTarget
- (void)onMenuItem:(id)sender {
    if (!self.callbackPtr || !(*self.callbackPtr)) return;
    NSMenuItem* item = (NSMenuItem*)sender;
    (*self.callbackPtr)(static_cast<size_t>(item.tag));
}
@end

namespace ktui {

struct MacOSTrayHolder {
    NSStatusItem* status_item{nil};
    KTUIMacOSTrayTarget* target{nil};
    Fn<void(size_t)> menu_callback;
};

void* macos_tray_create(const std::string& tooltip, const std::string& icon_path) {
    @autoreleasepool {
        auto* holder = new MacOSTrayHolder();
        holder->status_item = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
        if (!holder->status_item) {
            delete holder;
            return nullptr;
        }
        NSStatusBarButton* btn = holder->status_item.button;
        if (btn) {
            if (!icon_path.empty()) {
                NSString* nsPath = [NSString stringWithUTF8String:icon_path.c_str()];
                NSImage* img = [[NSImage alloc] initWithContentsOfFile:nsPath];
                if (img) {
                    img.size = NSMakeSize(18, 18);
                    btn.image = img;
                }
            }
            if (!btn.image) {
                btn.title = @"KT";
            }
            if (!tooltip.empty()) {
                btn.toolTip = [NSString stringWithUTF8String:tooltip.c_str()];
            }
        }
        holder->target = [[KTUIMacOSTrayTarget alloc] init];
        holder->target.callbackPtr = &holder->menu_callback;
        return holder;
    }
}

void macos_tray_destroy(void* handle) {
    if (!handle) return;
    @autoreleasepool {
        auto* holder = static_cast<MacOSTrayHolder*>(handle);
        if (holder->status_item) {
            [[NSStatusBar systemStatusBar] removeStatusItem:holder->status_item];
            holder->status_item = nil;
        }
        holder->target = nil;
        delete holder;
    }
}

void macos_tray_set_tooltip(void* handle, const std::string& tooltip) {
    if (!handle) return;
    @autoreleasepool {
        auto* holder = static_cast<MacOSTrayHolder*>(handle);
        if (holder->status_item && holder->status_item.button) {
            holder->status_item.button.toolTip = [NSString stringWithUTF8String:tooltip.c_str()];
        }
    }
}

void macos_tray_set_menu(void* handle, const std::vector<std::pair<std::string, bool>>& items,
                         Fn<void(size_t)> on_select) {
    if (!handle) return;
    @autoreleasepool {
        auto* holder = static_cast<MacOSTrayHolder*>(handle);
        holder->menu_callback = std::move(on_select);
        NSMenu* menu = [[NSMenu alloc] init];
        for (size_t i = 0; i < items.size(); ++i) {
            if (items[i].second) {
                [menu addItem:[NSMenuItem separatorItem]];
            } else {
                NSString* title = [NSString stringWithUTF8String:items[i].first.c_str()];
                NSMenuItem* mi = [[NSMenuItem alloc] initWithTitle:title
                                                            action:@selector(onMenuItem:)
                                                     keyEquivalent:@""];
                mi.target = holder->target;
                mi.tag = static_cast<NSInteger>(i);
                [menu addItem:mi];
            }
        }
        holder->status_item.menu = menu;
    }
}

} // namespace ktui

#endif // defined(__APPLE__)
