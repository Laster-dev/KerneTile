#include <ktui/ktui.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/reconciliation.hpp>
#include <ktui/widgets/content_dialog/content_dialog_logic.hpp>
#include <ktui/widgets/scroll/scrollable_controller.hpp>
#include <ktui/widgets/toast/toast_logic.hpp>
#include "../KTUI/src/pal/headless_backend.hpp"

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string_view>
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

using namespace ktui;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #x); std::fflush(stderr); std::_Exit(1); } } while (false)

namespace {
struct Box final : RenderBox {
    Box() { is_focusable = true; set_size({120, 80}); }
    int pointers{}, keys{}, paints{};
    Fn<void()> unmounted, layout_cb, semantic, paint_cb;
    void on_unmounted() override { if (unmounted) unmounted(); }
    void perform_layout() override { if (layout_cb) layout_cb(); }
    void paint(PaintContext&) override { ++paints; if (paint_cb) paint_cb(); }
    InputMessageResult handle_input_message(const InputMessage& msg) override {
        if (msg.kind == InputMessageKind::Pointer) {
            ++pointers;
            return route_pointer_input(msg);
        }
        if (msg.kind == InputMessageKind::Keyboard) ++keys;
        if (msg.kind == InputMessageKind::Semantics && semantic) semantic();
        if (msg.kind == InputMessageKind::DragDrop) return route_drag_drop_input(msg);
        return InputMessageResult::Ignored;
    }
};

struct View final : Widget {
    std::shared_ptr<RenderBox> create_render_node() override { return std::make_shared<Box>(); }
    void update_render_node(std::shared_ptr<RenderBox>) override {}
};

Box* install(Window& w) {
    w.set_content(std::make_shared<View>());
    return static_cast<Box*>(w.root_render_box());
}

OverlayEntry overlay(std::shared_ptr<RenderBox> box) {
    OverlayEntry entry;
    entry.content = std::move(box);
    entry.size = {120, 80};
    entry.presentation_mode = PopupPresentationMode::InWindow;
    return entry;
}

template<class Event>
void pointer(Window& w, float x) {
    Event event;
    event.position = {x, 6};
    event.pointer = 3;
    event.button = PointerButton::Primary;
    w.event_dispatcher().dispatch_pointer_event(w.root_render_box(), event);
}

void mount() {
    Window w(1, nullptr, false);
    auto* root = install(w);
    auto branch = std::make_shared<Box>();
    auto sibling = std::make_shared<Box>();
    auto leaf = std::make_shared<Box>();
    branch->append_child(leaf.get());
    std::vector<std::shared_ptr<RenderBox>> storage;
    Reconciler::replace_children(*root, storage, {branch, sibling});
    const MountedBoxRef old(leaf.get());
    const WeakBoxRef live(leaf.get());
    Reconciler::replace_children(*root, storage, {sibling, branch});
    CHECK(old && live);
    auto& focus = w.focus_manager();
    focus.request_focus(leaf.get());
    focus.push_focus_scope(branch.get());
    w.drag_drop_manager().begin_drag(leaf.get(), {}, {});
    w.ensure_a11y_tree_synced();
    const auto id = leaf->a11y_id();
    CHECK(w.a11y_tree().find_box(id) == leaf.get());
#if KTUI_INSPECTOR_ACTIVE
    auto& inspector = w.inspector_state();
    inspector.selected_node = inspector.hovered_node = leaf.get();
#endif
    bool called = false;
    branch->unmounted = [&] {
        called = true;
        CHECK(!old && live && !MountedBoxRef(leaf.get()));
        CHECK(!focus.focused_node() && !focus.active_scope_root(nullptr));
        CHECK(!w.a11y_tree().find_box(id) && !w.find_semantic_node(id));
        CHECK(!w.drag_drop_manager().is_dragging() && !w.drag_drop_manager().payload().source);
#if KTUI_INSPECTOR_ACTIVE
        CHECK(!inspector.selected_node && !inspector.hovered_node);
#endif
    };
    {
        DeferredUnmountQueue::DispatchScope scope;
        Reconciler::replace_children(*root, storage, {sibling});
        CHECK(called && DeferredUnmountQueue::global().pending_count() > 0);
        branch->unmounted = nullptr;
        Reconciler::replace_children(*root, storage, {branch, sibling});
        CHECK(!old && live && MountedBoxRef(leaf.get()));
    }
    root->remove_child(branch.get());
    leaf.reset();
    CHECK(!old && !live);
    ScrollableController controller;
    auto host = std::make_shared<Box>();
    controller.attach(*host, {});
    host.reset();
    controller.detach();
    controller.attach(*sibling, {});
    controller.detach();
    CHECK(sibling->recognizers().empty());
}

void capture() {
    Window w(2, nullptr, false);
    auto* root = install(w);
    auto leaf = std::make_shared<Box>();
    root->append_child(leaf.get());
    LongPressGestureRecognizer press;
    int long_presses = 0;
    press.on_long_press = [&] { ++long_presses; };
    leaf->add_recognizer(&press);
    pointer<PointerDownEvent>(w, 4);
    CHECK(leaf->is_active && leaf->is_hovered && leaf->pointers == 1);
    CHECK(w.event_dispatcher().active_target(3) == leaf.get());
    CHECK(w.event_dispatcher().has_active_gestures());
    root->remove_child(leaf.get());
    CHECK(!leaf->is_active && !leaf->is_hovered && !w.event_dispatcher().active_target(3));
    CHECK(!press.binding_context() && !w.event_dispatcher().has_active_gestures());
    w.event_dispatcher().tick_gestures(std::chrono::steady_clock::now() + std::chrono::seconds(2));
    CHECK(!long_presses);
    root->append_child(leaf.get());
    pointer<PointerMoveEvent>(w, 7);
    pointer<PointerUpEvent>(w, 7);
    CHECK(leaf->pointers == 1);
    leaf->remove_recognizer(&press);
    pointer<PointerDownEvent>(w, 4);
    CHECK(leaf->pointers == 2);
    pointer<PointerUpEvent>(w, 4);
    CHECK(leaf->pointers == 3);
}

void hover() {
    Window w(3, nullptr, false);
    auto* root = install(w);
    const WeakBoxRef alive(root);
    bool entered = false;
    root->on_pointer_enter = [&](const auto&) {
        install(w);
        CHECK(alive);
        entered = true;
    };
    root->on_pointer_down = [](const auto&) { CHECK(false); };
    pointer<PointerDownEvent>(w, 4);
    CHECK(entered && !alive && !w.event_dispatcher().has_active_pointer(3));

    pointer<PointerHoverEvent>(w, 3);
    auto child = std::make_shared<Box>();
    w.root_render_box()->append_child(child.get());
    int hovers = 0;
    child->on_pointer_enter = [&](const auto&) {
        CHECK(DeferredUnmountQueue::global().is_dispatching());
        install(w);
    };
    child->on_pointer_hover = [&](const auto&) { ++hovers; };
    w.event_dispatcher().refresh_hover_after_frame(w.root_render_box());
    CHECK(!hovers && !child->is_hovered);
    auto* current = w.root_render_box();
    current->on_pointer_hover = [&](const auto&) { ++hovers; };
    pointer<PointerHoverEvent>(w, 4);
    CHECK(hovers == 1);
}

void drag() {
    Window w(4, nullptr, false);
    auto* root = install(w);
    auto source = std::make_shared<Box>();
    source->set_size({20, 40});
    source->is_draggable = true;
    source->drag_handlers().on_drag_start = [](DragEvent& e) { e.accepted = true; };
    auto target = std::make_shared<Box>();
    target->is_drop_target = true;
    target->set_offset({30, 0});
    root->append_child(source.get());
    root->append_child(target.get());
    auto& d = w.event_dispatcher();
    pointer<PointerDownEvent>(w, 4);
    pointer<PointerMoveEvent>(w, 45);
    CHECK(d.is_dragging() && d.active_drag_payload().source == source.get());
    root->remove_child(target.get());
    CHECK(!d.is_dragging() && !d.active_drag_payload().source);
    pointer<PointerUpEvent>(w, 45);
    root->append_child(target.get());

    auto& drag = w.drag_drop_manager();
    drag.begin_drag(source.get(), {}, {});
    drag.update_drag(root, {45, 5});
    CHECK(drag.current_target() == target.get());
    root->remove_child(target.get());
    CHECK(!drag.is_dragging() && !drag.payload().source && !drag.current_target());
    root->append_child(target.get());
    target->drag_handlers().on_drag_enter = [&](DragEvent&) { root->remove_child(source.get()); };
    target->drag_handlers().on_drag_over = [](DragEvent&) { CHECK(false); };
    drag.begin_drag(source.get(), {}, {});
    drag.update_drag(root, {45, 5});
    CHECK(!drag.is_dragging() && !drag.payload().source);

    root->append_child(source.get());
    source->drag_handlers().on_drag_start = [&](DragEvent& e) {
        root->remove_child(source.get());
        e.accepted = true;
    };
    pointer<PointerDownEvent>(w, 4);
    pointer<PointerMoveEvent>(w, 45);
    CHECK(!d.is_dragging() && !d.active_drag_payload().source);

    auto detached = std::make_shared<Box>();
    const WeakBoxRef lifetime(detached.get());
    detached->drag_handlers().on_drag_start = [&](DragEvent&) {
        CHECK(DeferredUnmountQueue::global().is_dispatching());
        DeferredUnmountQueue::global().defer(std::move(detached));
        CHECK(lifetime);
    };
    drag.begin_drag(detached.get(), {}, {});
    CHECK(!lifetime && !drag.is_dragging() && !drag.payload().source);
}

void focus() {
    Window w(5, std::make_unique<HeadlessWindow>(WindowDesc{}), false);
    auto* root = install(w);
    auto& focus = w.focus_manager();
    focus.request_focus(root);
    const auto id = ContentDialog::show(ContentDialogDesc{});
    auto* modal = w.overlay_manager().top_modal_content();
    CHECK(id && modal && focus.active_scope_root(nullptr) == modal);
    focus.request_focus(modal);
    w.hide_overlay(id);
    CHECK(focus.focused_node() == root && !focus.active_scope_root(nullptr));

    auto original = std::make_shared<Box>();
    root->append_child(original.get());
    focus.request_focus(original.get());
    auto next = std::make_shared<Box>();
    const auto layer = w.show_overlay(overlay(next));
    focus.push_focus_scope(next.get());
    focus.request_focus(next.get());
    root->remove_child(original.get());
    root->append_child(original.get());
    w.hide_overlay(layer);
    CHECK(!focus.focused_node());
    auto external = std::make_shared<Box>();
    focus.push_focus_scope(external.get());
    w.drag_drop_manager().begin_drag(original.get(), {}, {});
    w.close();
    CHECK(!focus.focused_node() && !focus.active_scope_root(nullptr));
    CHECK(!w.drag_drop_manager().is_dragging() && !w.drag_drop_manager().payload().source);
    CHECK(w.a11y_tree().nodes().empty());
}

void semantics() {
    Window w(6, nullptr, false);
    auto* root = install(w);
    auto leaf = std::make_shared<Box>();
    root->append_child(leaf.get());
    const auto id = leaf->a11y_id();
    w.focus_manager().request_focus(leaf.get());
    w.ensure_a11y_tree_synced();
    CHECK(w.focused_node_id() == id && w.hit_test_semantic_node({2, 2}) == id);
    leaf->semantic = [&] {
        root->remove_child(leaf.get());
        CHECK(!w.focused_node_id() && w.hit_test_semantic_node({2, 2}) != id);
        CHECK(!w.find_semantic_node(id) && !w.a11y_tree().find_box(id));
        root->append_child(leaf.get());
        w.ensure_a11y_tree_synced();
        CHECK(w.a11y_tree().find_box(id) == leaf.get());
    };
    CHECK(!w.perform_semantic_action(id, A11yAction{}));
    CHECK(!leaf->keys);
    {
        DeferredUnmountQueue::DispatchScope scope;
        const MountedBoxRef old_root(root);
        const WeakBoxRef live(root);
        install(w);
        CHECK(!old_root && live && !w.a11y_tree().find_box(id));
        CHECK(!w.perform_semantic_action(id, A11yAction{}));
    }

    // The reverse lookup must work using only an address, even after deletion.
    A11yTree snapshot;
    auto box = std::make_unique<Box>();
    auto* address = box.get();
    const auto old_id = box->a11y_id();
    snapshot.rebuild(address, w.overlay_manager(), address, 0, {120, 80}, "");
    CHECK(snapshot.focused_id() == old_id);
    box.reset();
    snapshot.forget_node(address);
    snapshot.forget_node(address);
    CHECK(!snapshot.focused_id() && !snapshot.find_box(old_id) && !snapshot.find_node(old_id));
    CHECK(snapshot.hit_test({1, 1}) == A11yTree::kRootId);

#if KTUI_INSPECTOR_ACTIVE
    Application app(create_platform_backend(true));
    auto owner = app.create_window({});
    auto* inspected = install(*owner);
    auto retained = std::make_shared<Box>();
    inspected->append_child(retained.get());
    UiInspector::toggle_devtools_window(owner.get());
    const auto key = std::to_string(retained->a11y_id()) + ":" + std::to_string(retained->mount_generation());
    auto& state = owner->inspector_state();
    UiInspector::select_devtools_node(owner.get(), key);
    CHECK(state.selected_node == retained.get());
    inspected->remove_child(retained.get());
    inspected->append_child(retained.get());
    UiInspector::select_devtools_node(owner.get(), key);
    CHECK(!state.selected_node);
    retained.reset();
    UiInspector::select_devtools_node(owner.get(), key);
    CHECK(!state.selected_node);
    owner->close();
#endif
}

void overlay_lifetime() {
    Window w(7, std::make_unique<HeadlessWindow>(WindowDesc{}), false);
    // The headless PAL normally paints synchronously inside show_overlay.
    // Drive the two snapshot passes explicitly so the layout callback runs in the first.
    w.platform_window()->on_paint_requested(nullptr);
    auto* root = install(w);
    auto layer = std::make_shared<Box>();
    const auto id = w.show_overlay(overlay(layer));
    const MountedBoxRef prior(layer.get());
    layer->layout_cb = [&] {
        w.hide_overlay(id);
        CHECK(!prior);
        w.show_overlay(overlay(layer));
    };
    PaintContext ctx;
    w.overlay_manager().layout_and_paint(ctx, {180, 100});
    CHECK(layer->paints == 0 && !prior && MountedBoxRef(layer.get()));
    layer->layout_cb = nullptr;
    w.overlay_manager().layout_and_paint(ctx, {180, 100});
    CHECK(layer->paints == 1);
    w.dismiss_all_overlays();
    const WeakBoxRef alive(root);
    root->paint_cb = [&] {
        install(w);
        CHECK(alive && DeferredUnmountQueue::global().is_dispatching());
    };
    w.render_frame(true);
    CHECK(!alive);
    auto* layout_root = static_cast<Box*>(w.root_render_box());
    layout_root->layout_cb = [&] { w.set_content(nullptr); };
    layout_root->mark_needs_layout();
    w.render_frame(true);
    CHECK(!w.root_render_box());

    auto* hover_root = install(w);
    pointer<PointerHoverEvent>(w, 6);
    auto child = std::make_shared<Box>();
    child->on_pointer_enter = [&](const auto&) { w.set_content(nullptr); };
    hover_root->append_child(child.get());
    w.render_frame(true);
    CHECK(!w.root_render_box());

    auto* ripple_root = install(w);
    w.start_theme_ripple(Theme::dark(), Theme::light(), {20, 20});
    ripple_root->paint_cb = [&] { w.set_content(nullptr); };
    w.render_frame(true);
    CHECK(!w.root_render_box());
}

void popup() {
    Window w(8, nullptr, false);
    PopupHandle moved;
    int closed = 0;
    {
        PopupHandle original;
        CHECK(original.open(w, overlay(std::make_shared<Box>()), [&] { ++closed; }));
        moved = std::move(original);
        CHECK(!original.is_open() && moved.is_open());
    }
    auto alive = moved.lifetime_token();
    w.hide_overlay(moved.id());
    CHECK(!moved.is_open() && alive && !*alive && closed == 1);
    moved.close();
    CHECK(closed == 1);
    Window other(9, nullptr, false);
    PopupHandle external;
    external.attach_external(&w, w.show_overlay(overlay(std::make_shared<Box>())));
    other.show_overlay(overlay(std::make_shared<Box>()));
    w.close();
    CHECK(Window::active_window() == &other);
    external.close();
    CHECK(other.has_active_overlay());
}

void windows() {
    std::optional<Window> slot;
    Window& first = slot.emplace(11, nullptr, false);
    auto* address = &first;
    const WindowRef old = first.ref();
    const auto id = first.show_overlay(overlay(std::make_shared<Box>()));
    PopupHandle stale;
    stale.attach_external(address, id);
    first.close();
    CHECK(!old && !stale.is_open() && !WindowRef(address));
    Window& replacement = slot.emplace(11, nullptr, false);
    CHECK(&replacement == address && !old && replacement.ref().get() == address);
    CHECK(replacement.show_overlay(overlay(std::make_shared<Box>())) == id);
    stale.close();
    CHECK(replacement.has_active_overlay());
    slot.reset();

    Window a(12, std::make_unique<HeadlessWindow>(WindowDesc{}), false);
    Window b(13, std::make_unique<HeadlessWindow>(WindowDesc{}), false);
    MotionSettings::set_animations_enabled(false);
    const auto id_a = Toast::show(ToastDesc{});
    b.handle_platform_event(PlatformEvent{});
    CHECK(Window::active_window() == &b);
    const auto id_b = Toast::show(ToastDesc{});
    CHECK(id_a && id_b && id_a != id_b);
    Toast::dismiss(id_a);
    PaintContext ctx;
    a.overlay_manager().layout_and_paint(ctx, a.size());
    CHECK(!a.has_active_overlay() && b.has_active_overlay());
    Toast::dismiss(id_b);
    b.overlay_manager().layout_and_paint(ctx, b.size());
    CHECK(!b.has_active_overlay());

    // Mounted controls in a non-active window must target their own window,
    // never active_window(), and tearing down attach_external popups in
    // derived destructors must not re-enter half-destroyed controls.
    WidgetPtr combo_w = ComboBox({"Alpha", "Beta"}).selected_index(0);
    WidgetPtr cmd_w = CommandBar({CommandBarItem("Run")})
        .secondary_commands({CommandBarItem("More")})
        .width(120.0f);
    WidgetPtr ctx_w = ContextMenuArea(TextBox("hello")).items({MenuFlyoutItem("Act")});
    a.set_content(VStack{combo_w, cmd_w, ctx_w});
    b.set_content(std::make_shared<View>());
    b.handle_platform_event(PlatformEvent{});
    CHECK(Window::active_window() == &b);

    auto combo = std::static_pointer_cast<RenderComboBox>(combo_w->render_node());
    combo->open_popup();
    CHECK(a.has_active_overlay() && !b.has_active_overlay());
    combo->close_popup(true);
    CHECK(!a.has_active_overlay());

    // Secondary click on ContextMenuArea in Window a while Window b is active
    auto area = std::static_pointer_cast<RenderContextMenuArea>(ctx_w->render_node());
    PointerDownEvent rclick;
    rclick.button = PointerButton::Secondary;
    rclick.position = {10.0f, area->global_offset().y + 4.0f};
    rclick.local_position = {10.0f, 4.0f};
    if (area->on_pointer_down) area->on_pointer_down(rclick);
    CHECK(a.has_active_overlay() && !b.has_active_overlay());

    // Destroying Window a's tree while ContextMenuArea's popup is open exercises
    // ~RenderContextMenuArea -> invalidate_alive_token() -> ~PopupHandle -> on_dismiss.
    combo_w.reset();
    cmd_w.reset();
    ctx_w.reset();
    area.reset();
    a.set_content(nullptr);
    a.dismiss_all_overlays();
    CHECK(!a.has_active_overlay() && !b.has_active_overlay());

    // Detached control kept alive in DeferredUnmountQueue must not fall back to active_window().
    {
        DeferredUnmountQueue::DispatchScope scope;
        WidgetPtr detached_cb_w = ComboBox({"One", "Two"});
        a.set_content(VStack{detached_cb_w});
        auto detached_cb = std::static_pointer_cast<RenderComboBox>(detached_cb_w->render_node());
        CHECK(detached_cb != nullptr);
        detached_cb_w.reset();
        a.set_content(nullptr);
        CHECK(Window::active_window() == &b);
        detached_cb->open_popup();
        CHECK(!a.has_active_overlay() && !b.has_active_overlay());
    }
}
} // namespace

int main(int argc, char** argv) {
#if defined(_MSC_VER) && defined(_DEBUG)
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
    Window::set_hardware_acceleration_enabled(false);
    if (argc != 2) return 2;
    const std::string_view scenario(argv[1]);
    if (scenario == "mount") mount();
    else if (scenario == "capture") capture();
    else if (scenario == "hover") hover();
    else if (scenario == "drag") drag();
    else if (scenario == "focus") focus();
    else if (scenario == "semantics") semantics();
    else if (scenario == "overlay") overlay_lifetime();
    else if (scenario == "popup") popup();
    else if (scenario == "windows") windows();
    else return 2;
    CHECK(DeferredUnmountQueue::global().pending_count() == 0);
    return 0;
}
