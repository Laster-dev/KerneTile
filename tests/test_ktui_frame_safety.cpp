#include <ktui/ktui.hpp>
#include <ktui/presentation/local_raster.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/image_buffer.hpp>
#include "../KTUI/src/pal/headless_backend.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace ktui;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #x); std::abort(); } } while (false)

namespace {
struct Node final : RenderBox, ITextInputClient {
    bool disabled = false;
    Fn<void()> on_action;
    Fn<void()> on_layout;
    Fn<void(PaintContext&)> on_paint;
    int* key_events = nullptr;

    Node() { is_focusable = true; set_repaint_boundary(true); }
    void perform_layout() override {
        set_size({constraints().min_width, constraints().min_height});
        if (on_layout) on_layout();
    }
    ITextInputClient* as_text_input_client() noexcept override { return this; }
    bool is_focus_disabled() const noexcept override { return disabled; }
    Rect get_ime_cursor_rect() const override { return {}; }
    void on_ime_preedit(const std::string&, size_t) override {}
    void on_ime_commit(const std::string&) override {}
    void paint(PaintContext& ctx) override { if (on_paint) on_paint(ctx); }
    InputMessageResult handle_input_message(const InputMessage& msg) override {
        if (msg.kind == InputMessageKind::Semantics && on_action) on_action();
        if (msg.kind == InputMessageKind::Keyboard && key_events) ++*key_events;
        return InputMessageResult::Ignored;
    }
};

struct Root final : Widget {
    std::shared_ptr<RenderBox> create_render_node() override { return std::make_shared<Node>(); }
    void update_render_node(std::shared_ptr<RenderBox>) override {}
};

struct Surface final : HeadlessWindow {
    using HeadlessWindow::HeadlessWindow;
    std::vector<uint8_t> pixels;
    bool replace = false;
    uint32_t last_width = 0;
    uint8_t* acquire_native_bgra8_surface(uint32_t w, uint32_t h, bool& fresh) override {
        fresh = replace || pixels.size() != size_t(w) * h * 4;
        if (fresh) pixels.assign(size_t(w) * h * 4, 0x57);
        replace = false;
        return pixels.data();
    }
    void present_native_bgra8_region(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t w, uint32_t) override {
        last_width = w;
    }
};

void check_margins() {
    kernetile::RendererConfig cfg{};
    cfg.width = 53;
    cfg.height = 37;
    cfg.force_cpu_fallback = true;
    auto r = kernetile::KerneTileRenderer::create(cfg);
    r->begin_frame();
    r->draw_rect({0, 0, 53, 37}, {1, 0, 0, 1});
    std::vector<uint8_t> pixels(53 * 37 * 4);
    for (int i = 0; i < 16; ++i) {
        const int x0 = i, y0 = 15 - i, x1 = 53 - i, y1 = 22 + i;
        std::fill(pixels.begin(), pixels.end(), uint8_t{0x57});
        ktui::detail::raster_bgra_strip(*r, pixels.data(), 53, 37, x0, y0, x1, y1);
        for (int y = 0; y < 37; ++y) for (int x = 0; x < 53; ++x) {
            const bool inside = x >= x0 && x < x1 && y >= y0 && y < y1;
            for (int c = 0; c < 4; ++c) {
                CHECK(pixels[(y * 53 + x) * 4 + c] == (inside ? (c >= 2 ? 255 : 0) : 0x57));
            }
        }
    }
    CHECK(r->supports_local_paint({0, 0, 53, 37}, 0, 1));
    r->draw_shadowed_box({4, 4, 47, 29}, {0, 0, 0, 1}, 0, 5, 1, {0, 1});
    CHECK(!r->supports_local_paint({0, 0, 53, 37}, 0, r->recorded_primitive_count()));
    PaintContext ctx(r.get(), 1.25f, true);
    Node n;
    ctx.push_clip({0, 0, 30, 25}, 6);
    ctx.register_direct_repaint_candidate(&n, {0, 0, 30, 25}, true);
    CHECK(!ctx.direct_repaint_candidate().valid);
    ctx.pop_clip();
}

void check_window() {
    WindowDesc desc{};
    desc.size = {143, 113};
    desc.decorated = true;
    auto platform = std::make_unique<Surface>(desc);
    auto* surface = platform.get();
    Window w(10, std::move(platform), false);
    w.set_backdrop(WindowBackdrop::None);
    w.set_content(std::make_shared<Root>());
    auto* box = static_cast<Node*>(w.root_render_box());
    int keys = 0;
    box->key_events = &keys;
    const auto life = box->alive_token();
    const auto id = box->a11y_id();
    w.ensure_a11y_tree_synced();
    CHECK(w.a11y_tree().find_box(id) == box);
    box->on_action = [&] {
        CHECK(DeferredUnmountQueue::global().is_dispatching());
        w.set_content(std::make_shared<Root>());
        DeferredUnmountQueue::global().flush();
        CHECK(!life.expired());
        CHECK(w.a11y_tree().find_box(id) == nullptr);
    };
    w.perform_semantic_action(id, A11yAction{});
    CHECK(keys == 0 && life.expired());
    box = static_cast<Node*>(w.root_render_box());
    auto client = std::make_shared<Node>();
    box->append_child(client.get());
    w.focus_manager().request_focus(client.get());
    w.sync_ime_state();
    CHECK(surface->ime_enabled());
    client->disabled = true;
    w.render_frame();
    CHECK(!surface->ime_enabled());
    client->disabled = false;
    w.sync_ime_state();
    CHECK(surface->ime_enabled());
    w.drag_drop_manager().begin_drag(client.get(), {}, {});
    box->remove_child(client.get());
    CHECK(!surface->ime_enabled() && !w.focus_manager().focused_node());
    CHECK(!w.drag_drop_manager().is_dragging() && !w.drag_drop_manager().payload().source);
    w.render_frame();
    const auto clean = surface->pixels;
    surface->replace = true;
    w.render_frame(true);
    CHECK(clean == surface->pixels);
    bool change = false, overlay = false, overflow = false;
    box->on_paint = [&](PaintContext& ctx) {
        const size_t before = ctx.recorded_primitive_count();
        const Rect rect{13, 11, 76, 55};
        ctx.draw_rect(rect, change ? Color{1, 0, 0, 1} : Color{0, 1, 0, 1});
        ctx.register_local_widget_repaint(box, rect, before, ctx.recorded_primitive_count());
        if (overflow) {
            overflow = false;
            uint8_t one = 0;
            ctx.renderer()->draw_alpha_mask(123, {1, 2, 3, 4}, 8192, 1, &one, {1, 1, 1, 1});
        }
        if (overlay) {
            overlay = false;
            OverlayEntry entry{};
            entry.content = std::make_shared<Node>();
            w.show_overlay(std::move(entry));
        }
    };
    auto paint = [&] {
        change = !change;
        surface->last_width = 0;
        box->mark_needs_paint();
        w.render_frame();
    };
    paint();
    paint();
    CHECK(surface->last_width == 63);
    overflow = true;
    paint();
    CHECK(surface->last_width == 143 && !overflow);
    paint();
    paint();
    CHECK(surface->last_width == 63);
    overlay = true;
    paint();
    CHECK(surface->last_width == 143 && w.has_active_overlay());
    w.dismiss_all_overlays();
    surface->set_dpi_scale(1.25f);
    w.render_frame();
    CHECK(surface->last_width == 179);
    surface->set_dpi_scale(1.0f);
    w.render_frame();
    paint();
    paint();
    surface->replace = true;
    paint();
    CHECK(surface->last_width == 143);
    const auto rebuilt = surface->pixels;
    CHECK(std::find(rebuilt.begin(), rebuilt.end(), uint8_t{0x57}) == rebuilt.end());
    int calls = 0;
    w.on_close([&] {
        ++calls;
        surface->close();
        w.on_close([] { return true; });
        return calls > 1;
    });
    surface->close();
    CHECK(!w.is_closed() && calls == 1);
    surface->close();
    CHECK(w.is_closed() && calls == 2 && Window::active_window() != &w);
}

void check_close_requests() {
    WindowDesc desc{};
    Window w(14, std::make_unique<Surface>(desc));
    PlatformEvent event{};
    event.type = PlatformEventType::WindowCloseRequested;
    int calls = 0, added = 0;
    w.on_close([&] {
        ++calls;
        if (calls == 1) {
            w.on_close([&] { ++added; return true; });
            w.handle_platform_event(event);
        }
        return calls >= 3;
    });
    w.handle_platform_event(event); // A window with no content must still handle WM_DELETE_WINDOW.
    CHECK(!w.is_closed() && calls == 1 && added == 0);
    w.titlebar().on_close();
    CHECK(!w.is_closed() && calls == 2 && added == 1);
    w.handle_platform_event(event);
    CHECK(w.is_closed() && calls == 3 && added == 2);
}

void check_titlebar_detach() {
    auto platform = std::make_unique<Surface>(WindowDesc{});
    auto* surface = platform.get();
    Window w(15, std::move(platform));
    w.set_content(std::make_shared<Root>());
    w.set_titlebar_center_widget(std::make_shared<Root>());
    auto pinned = std::static_pointer_cast<Node>(w.titlebar_center_box());
    w.focus_manager().request_focus(pinned.get());
    w.sync_ime_state();
    w.drag_drop_manager().begin_drag(pinned.get(), {}, {});
    CHECK(surface->ime_enabled() && w.drag_drop_manager().is_dragging());
    pinned->on_layout = [&] { w.set_titlebar_center_widget(nullptr); };
    pinned->on_paint = [](PaintContext&) { CHECK(false); };
    w.render_frame();
    CHECK(!w.titlebar_center_box() && !w.focus_manager().focused_node());
    CHECK(!surface->ime_enabled() && !w.drag_drop_manager().is_dragging());
    w.set_titlebar_center_widget(std::make_shared<Root>());
    w.close();
    CHECK(!w.titlebar_center_box());
}

void check_callbacks() {
    Dispatcher dispatcher;
    HeadlessDispatcher platform;
    HeadlessVSyncSource frames;
    int calls = 0;
    auto task = [&] {
        CHECK(DeferredUnmountQueue::global().is_dispatching());
        ++calls;
        Window w(11, nullptr, false);
        w.set_content(std::make_shared<Root>());
        auto life = w.root_render_box()->alive_token();
        w.set_content(nullptr);
        CHECK(!life.expired());
    };
    dispatcher.post_task(task);
    dispatcher.process_tasks();
    platform.post_task(task);
    platform.process_tasks();
    dispatcher.run_on_ui_thread(task);
    frames.request_frame([&](double) { task(); });
    frames.step(0.016);
    CHECK(calls == 4 && !DeferredUnmountQueue::global().pending_count());
    struct Tick final : IAnimationTickable {
        void update_animation(float) override {
            CHECK(DeferredUnmountQueue::global().is_dispatching());
            AnimationManager::instance().unregister_tickable(this);
        }
        bool is_animation_settled() const override { CHECK(false); return true; }
    } tick;
    AnimationManager::instance().register_tickable(&tick);
    AnimationManager::instance().tick_all(0.01f);
    Window w(12, nullptr, false);
    OverlayEntry entry;
    entry.content = std::make_shared<Node>();
    auto* observer = entry.content.get();
    w.overlay_manager().show(std::move(entry));
    w.focus_manager().request_focus(observer);
    // Destruction with a focused overlay must keep focus targets alive during teardown.
}

void check_popup_order() {
    struct PopupSurface final : HeadlessWindow {
        using HeadlessWindow::HeadlessWindow;
        void* get_native_handle() const override { return const_cast<PopupSurface*>(this); }
    };
    struct PopupBackend final : HeadlessBackend {
        PopupSurface* last = nullptr;
        bool supports_os_popup() const noexcept override { return true; }
        std::unique_ptr<IPlatformWindow> create_window(const WindowDesc& desc) override {
            auto surface = std::make_unique<PopupSurface>(desc);
            last = surface.get();
            return surface;
        }
    };
    auto backend = std::make_unique<PopupBackend>();
    auto* platform = backend.get();
    Application app(std::move(backend));
    auto owner = app.create_window({});
    owner->set_content(std::make_shared<Root>());
    int dismissed = 0;
    auto show_popup = [&]() {
        OverlayEntry entry;
        entry.content = std::make_shared<Node>();
        entry.size = {140, 110};
        entry.presentation_mode = PopupPresentationMode::OsWindow;
        entry.on_dismiss = [&] { ++dismissed; owner->flush_closing_os_popups(); };
        CHECK(owner->show_overlay(std::move(entry)) != 0);
        auto* popup = owner->find_os_popup_by_native_handle(platform->last);
        CHECK(popup && popup->owner_window() == owner.get());
        return popup;
    };
    auto* popup = show_popup();
    popup->platform_window()->close();
    CHECK(dismissed == 1 && !owner->has_active_overlay());
    owner->flush_closing_os_popups();
    popup = show_popup();
    auto external = owner->open_os_popup({0, 0, 140, 110}, std::make_shared<Node>());
    CHECK(external && external->owner_window() == owner.get());
    owner->close();
    CHECK(dismissed == 2 && !owner->has_active_overlay());
    CHECK(!popup->owner_window() && !external->owner_window());
    CHECK(Window::active_window() == nullptr);
    owner->flush_closing_os_popups();
    owner->close();
    CHECK(dismissed == 2);
}

void check_devtools() {
#if KTUI_INSPECTOR_ACTIVE
    Application app(create_platform_backend(true));
    auto owner = app.create_window({});
    owner->set_content(std::make_shared<Root>());
    UiInspector::toggle_devtools_window(owner.get());
    auto tools = app.windows().back();
    CHECK(tools != owner && owner->inspector_state().enabled);
    tools->close();
    CHECK(!owner->inspector_state().enabled && !owner->inspector_state().devtools_host);
    UiInspector::toggle_devtools_window(owner.get());
    tools = app.windows().back();
    tools->on_close([] { return false; });
    tools->platform_window()->close();
    CHECK(owner->inspector_state().enabled && !tools->is_closed());
    owner->close();
    CHECK(tools->is_closed() && !owner->inspector_state().devtools_host);
#endif
}

#if defined(_WIN32)
void check_native_popup_order() {
    Application app;
    WindowDesc desc{};
    desc.size = {320, 220};
    desc.custom_titlebar = false;
    auto owner = app.create_window(desc);
    owner->set_content(std::make_shared<Root>());
    auto hwnd = static_cast<HWND>(owner->platform_window()->get_native_handle());
    CHECK(IsWindow(hwnd));
    // Exercise native DPI dispatch without moving a visible window or changing desktop settings.
    int dpi_calls = 0;
    owner->on_dpi_changed([&](float dpi) {
        ++dpi_calls;
        CHECK(dpi == owner->platform_window()->dpi_scale());
    });
    RECT suggested{100, 100, 580, 430};
    for (int dpi : {144, 120, 96}) {
        SendMessageW(hwnd, WM_DPICHANGED, MAKELONG(dpi, dpi), reinterpret_cast<LPARAM>(&suggested));
        CHECK(owner->platform_window()->dpi_scale() == dpi / 96.0f);
    }
    CHECK(dpi_calls == 3);
    int dismissed = 0;
    auto show = [&] {
        OverlayEntry entry;
        entry.content = std::make_shared<Node>();
        entry.size = {120, 80};
        entry.global_pos = {-30000, -30000};
        entry.presentation_mode = PopupPresentationMode::OsWindow;
        entry.on_dismiss = [&] { ++dismissed; owner->flush_closing_os_popups(); };
        CHECK(owner->show_overlay(std::move(entry)) != 0);
        struct Lookup { Window* owner; HWND popup; } lookup{owner.get(), nullptr};
        EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM arg) -> BOOL {
            auto& item = *reinterpret_cast<Lookup*>(arg);
            if (!item.owner->find_os_popup_by_native_handle(h)) return TRUE;
            item.popup = h;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&lookup));
        CHECK(IsWindow(lookup.popup));
        return lookup.popup;
    };
    HWND first = show();
    auto* popup = owner->find_os_popup_by_native_handle(first);
    int requests = 0;
    popup->on_close([&] { return ++requests > 1; });
    SendMessageW(first, WM_CLOSE, 0, 0);
    CHECK(requests == 1 && !dismissed && IsWindow(first) && owner->has_active_overlay());
    SendMessageW(first, WM_CLOSE, 0, 0);
    CHECK(requests == 2 && dismissed == 1 && !IsWindow(first) && !owner->has_active_overlay());
    owner->flush_closing_os_popups();
    HWND second = show();
    // Hidden owners are normally omitted by the Win32 backend. Exercise the OS-owned path too.
    SetWindowLongPtrW(second, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(hwnd));
    CHECK(GetWindow(second, GW_OWNER) == hwnd);
    auto external = owner->open_os_popup({-30000, -30000, -29900, -29920}, std::make_shared<Node>());
    CHECK(external);
    auto child = static_cast<HWND>(external->platform_window()->get_native_handle());
    SetWindowLongPtrW(child, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(hwnd));
    CHECK(GetWindow(child, GW_OWNER) == hwnd);
    int child_requests = 0;
    external->on_close([&] { ++child_requests; return false; });
    SendMessageW(child, WM_CLOSE, 0, 0);
    CHECK(child_requests == 1 && IsWindow(child) && !external->is_closed());
    SendMessageW(hwnd, WM_CLOSE, 0, 0);
    owner->flush_closing_os_popups();
    CHECK(dismissed == 2 && !IsWindow(hwnd) && !IsWindow(second) && !IsWindow(child));
    CHECK(child_requests == 2 && !external->owner_window());
    CHECK(external->is_closed() && !external->root_render_box());
}
#endif

void check_security_and_memory_safety() {
    // 1. Color SVG pixel lifetime safety (invalid SVG + >256 unique SVGs in one CPU frame)
    {
        kernetile::RendererConfig cfg{};
        cfg.width = 64;
        cfg.height = 64;
        cfg.force_cpu_fallback = true;
        auto r = kernetile::KerneTileRenderer::create(cfg);
        CHECK(r != nullptr);
        PaintContext ctx(r.get(), 1.0f, true);
        std::vector<uint8_t> fb(64u * 64u * 4u, 0);

        r->begin_frame();
        // Invalid SVG must not enqueue a dangling pixel buffer
        SvgEngine::draw_svg_xml_color(ctx, "<svg width=\"0\" height=\"0\"><broken", Rect{0, 0, 16, 16}, 1.0f);
        // Attribute-injection path_d must be rejected safely
        SvgEngine::draw_svg_path(ctx, "M0 0\"/><rect width=\"10\" height=\"10\" fill=\"red", 16.0f, 16.0f,
                                 Rect{0, 0, 16, 16}, Color::white());
        // >256 unique color SVGs in one frame must not UAF when internal cache evicts
        for (int i = 0; i < 270; ++i) {
            std::string xml = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 8 8\" width=\"8\" height=\"8\">"
                              "<rect x=\"0\" y=\"0\" width=\"8\" height=\"8\" fill=\"rgb(" +
                              std::to_string((i * 7) % 256) + "," +
                              std::to_string((i * 13) % 256) + "," +
                              std::to_string((i * 29) % 256) + ")\"/></svg>";
            SvgEngine::draw_svg_xml_color(ctx, xml, Rect{0, 0, 8, 8}, 1.0f);
        }
        r->end_frame();
        r->render_to_rgba8(fb.data());
        // Verify something non-transparent was actually rasterized in the 8x8 tile
        CHECK(fb[(4u * 64u + 4u) * 4u + 3u] > 0u);
    }

    // 2. Password must never leak into accessibility SemanticInfo::value even when visually revealed
    {
        auto tb = std::make_shared<RenderTextBox>();
        tb->set_is_password(true);
        tb->set_text("S3cr3tP@ss!");
        tb->set_password_revealed(false);
        {
            SemanticInfo info{};
            tb->describe_semantics(info);
            CHECK(info.role == A11yRole::PasswordField);
            CHECK((info.state & A11yState_Password) != 0);
            CHECK(info.value.empty());
        }
        tb->set_password_revealed(true);
        {
            SemanticInfo info{};
            tb->describe_semantics(info);
            CHECK(info.role == A11yRole::PasswordField);
            CHECK((info.state & A11yState_Password) != 0);
            CHECK(info.value.empty());
        }
        // Also verify through Window's synced A11yTree
        WindowDesc desc{};
        desc.size = {240, 120};
        Window w(21, std::make_unique<Surface>(desc), false);
        struct PassWidget final : Widget {
            std::shared_ptr<RenderTextBox> node;
            std::shared_ptr<RenderBox> create_render_node() override { return node; }
            void update_render_node(std::shared_ptr<RenderBox>) override {}
        };
        auto pw = std::make_shared<PassWidget>();
        pw->node = tb;
        w.set_content(pw);
        w.render_frame();
        w.ensure_a11y_tree_synced();
        const SemanticNode* sn = w.a11y_tree().find_node(tb->a11y_id());
        CHECK(sn != nullptr);
        CHECK(sn->info.role == A11yRole::PasswordField);
        CHECK(sn->info.value.empty());
    }

    // 3. ICO DIB decoder INT32_MIN height must fail cleanly without signed-overflow UB
    {
        std::vector<uint8_t> ico(6u + 16u + 40u, 0u);
        // ICONDIR: reserved=0, type=1 (ICO), count=1
        ico[2] = 1u;
        ico[4] = 1u;
        // ICONDIRENTRY: w=1, h=1, bytes_in_res=40, image_offset=22
        ico[6] = 1u;
        ico[7] = 1u;
        ico[14] = 40u;
        ico[18] = 22u;
        // BITMAPINFOHEADER at offset 22: biSize=40, biWidth=1, biHeight=INT32_MIN, biBitCount=32
        ico[22] = 40u;
        ico[26] = 1u;
        ico[33] = 0x80u; // 0x80000000 = INT32_MIN little-endian
        ico[36] = 32u;
        CHECK(!ImageBuffer::load_memory(ico.data(), ico.size()));
    }

    // 4. Hyperlink URI safety rejects ASCII control characters
    {
        CHECK(RenderHyperlinkButton::is_safe_system_uri("https://example.com/path?a=1"));
        CHECK(!RenderHyperlinkButton::is_safe_system_uri("https://example.com/\r\nInjected"));
        CHECK(!RenderHyperlinkButton::is_safe_system_uri("https://example.com/\nfoo"));
        std::string with_nul = "https://example.com/";
        with_nul.push_back('\0');
        with_nul += "extra";
        CHECK(!RenderHyperlinkButton::is_safe_system_uri(with_nul));
    }
}
} // namespace

int main() {
    Window::set_hardware_acceleration_enabled(false);
    check_margins();
    check_window();
    check_close_requests();
    check_titlebar_detach();
    check_callbacks();
    check_popup_order();
    check_devtools();
    check_security_and_memory_safety();
#if defined(_WIN32)
    check_native_popup_order();
#endif
    std::puts("Window lifetime, dispatch, and CPU frame regressions passed");
}
