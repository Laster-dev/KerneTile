#include "test_common.hpp"
#include <ktui/ktui.hpp>
#include <ktui/tree/reconciliation.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace ktui;

namespace {

int g_failed = 0;

void check(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << std::endl;
        ++g_failed;
    }
}

#include "review_form_cases.hpp"
#include "review_radio_cases.hpp"
#include "review_dispatch_cases.hpp"

void test_style_resolvers_dark_and_light() {
    std::cout << "[Unit] 样式解析器 Dark/Light 双主题一致性..." << std::endl;
    const Theme dark = Theme::dark();
    const Theme light = Theme::light();

    // ButtonStyleResolver
    {
        ButtonStyleConfig bcfg;
        bcfg.variant = ButtonVariant::Accent;
        ButtonInteractiveState idle{};
        ButtonInteractiveState hovered{};
        hovered.is_hovered = true;
        auto s_dark = ButtonStyleResolver::resolve(bcfg, idle, dark);
        auto s_dark_hov = ButtonStyleResolver::resolve(bcfg, hovered, dark);
        auto s_light = ButtonStyleResolver::resolve(bcfg, idle, light);
        check(s_dark.height > 0.0f && s_light.height > 0.0f, "Button resolved height > 0");
        check(s_dark.background.a > 0.0f && s_light.background.a > 0.0f, "Accent button visible bg");
        check(s_dark.background != s_dark_hov.background, "Button hover changes background");
    }

    // ComboBoxStyleResolver
    {
        ComboBoxStyleConfig ccfg;
        ComboBoxInteractiveState st{};
        auto s_dark = ComboBoxStyleResolver::resolve(ccfg, st, dark);
        auto s_light = ComboBoxStyleResolver::resolve(ccfg, st, light);
        check(s_dark.height >= 24.0f && s_dark.popup_corner_radius > 0.0f, "ComboBox dark style valid");
        check(s_light.text != s_dark.text, "ComboBox text color adapts to dark/light theme");
    }

    // DataGridStyleResolver
    {
        auto s_dark = DataGridStyleResolver::resolve(dark);
        auto s_light = DataGridStyleResolver::resolve(light);
        check(s_dark.font_size > 0.0f && s_light.font_size > 0.0f, "DataGrid font_size > 0");
        check(s_dark.text_primary != s_light.text_primary, "DataGrid text_primary adapts to theme");
    }

    // NavigationViewStyleResolver
    {
        auto s_dark = NavigationViewStyleResolver::resolve(dark);
        auto s_light = NavigationViewStyleResolver::resolve(light);
        check(s_dark.item_height > 0.0f && s_light.item_height > 0.0f, "NavigationView item height > 0");
        check(s_dark.content_surface_bg != s_light.content_surface_bg, "NavigationView surface adapts to theme");
    }

    // TextBoxStyleResolver
    {
        TextBoxData td;
        TextBoxInteractiveState st{};
        auto s_dark = TextBoxStyleResolver::resolve(td, st, dark);
        auto s_light = TextBoxStyleResolver::resolve(td, st, light);
        check(s_dark.height > 0.0f && s_light.height > 0.0f, "TextBox height > 0");
    }
}

void test_zero_size_and_empty_collection_invariants() {
    std::cout << "[Unit] 零尺寸约束与空集合布局不变量..." << std::endl;
    const BoxConstraints zero = BoxConstraints::tight(Vec2{0.0f, 0.0f});
    const BoxConstraints loose = BoxConstraints::loose(Vec2{400.0f, 300.0f});

    auto verify_layout = [&](const WidgetPtr& w, const char* name) {
        auto node = w->create_render_node();
        check(node != nullptr, name);
        if (!node) return;
        node->layout(zero, false);
        check(std::isfinite(node->size().x) && std::isfinite(node->size().y), name);
        check(node->size().x >= 0.0f && node->size().y >= 0.0f, name);
        node->layout(loose, false);
        check(std::isfinite(node->size().x) && std::isfinite(node->size().y), name);
        check(node->size().x >= 0.0f && node->size().y >= 0.0f, name);
    };

    verify_layout(Button("ZeroBtn"), "Button zero/loose layout");
    verify_layout(Text("Line 1\nLine 2\n中文多行边界测试"), "Text multiline layout");
    verify_layout(ComboBox().selected_index(-1), "ComboBox empty items layout");
    verify_layout(DataGrid(), "DataGrid empty layout");
    verify_layout(TreeView(), "TreeView empty layout");
    verify_layout(VirtualList().item_count(0), "VirtualList empty layout");
    verify_layout(TabView(), "TabView empty layout");
    verify_layout(NavigationView(), "NavigationView empty layout");
}

void test_data_grid_sorting_and_selection_bounds() {
    std::cout << "[Unit] DataGrid 排序与选区边界..." << std::endl;
    WidgetPtr w = DataGrid({
        DataGridColumn("Name").width(120.0f).sortable(true),
        DataGridColumn("Score").width(80.0f).sortable(true)
    }, {
        {"Charlie", "30"},
        {"Alice", "90"},
        {"Bob", "60"}
    })
        .width(240.0f)
        .height(180.0f);
    auto node = std::static_pointer_cast<RenderDataGrid>(w->create_render_node());
    node->layout(BoxConstraints::loose(Vec2{300.0f, 220.0f}), false);
    check(node->row_count() == 3, "DataGrid row_count == 3");

    node->sort_by_column(0);
    check(node->sorted_column() == 0 && node->sort_direction() == DataGridSortDirection::Ascending,
          "DataGrid first sort ascending");
    node->sort_by_column(0);
    check(node->sort_direction() == DataGridSortDirection::Descending,
          "DataGrid second sort descending");
    node->sort_by_column(0);
    check(node->sorted_column() == -1 && node->sort_direction() == DataGridSortDirection::None,
          "DataGrid third sort resets to none");

    // 越界列号不得崩溃
    node->sort_by_column(99);
    check(node->sorted_column() == -1, "DataGrid out-of-bounds sort ignored safely");
}

void test_state_handle_lifecycle_safety() {
    std::cout << "[Unit] State<T> 共享句柄生命周期安全..." << std::endl;
    WidgetPtr w;
    std::shared_ptr<RenderText> node;
    {
        State<std::string> local_state{"initial"};
        w = Text("").bind(&RenderText::set_text, local_state);
        node = std::static_pointer_cast<RenderText>(w->create_render_node());
        w->set_render_node(node);
        local_state.set("updated");
        check(node->text() == "updated", "State<T> propagates update to bound RenderText");
    }
    // local_state 已离开作用域，但 BoundWidget 仍共同持有底层 Property，更新渲染节点不会 UAF
    w->update_render_node(node);
    check(node != nullptr && node->text() == "updated", "BoundWidget keeps State<T> alive safely");
}

void test_reactive_derived_computed() {
    std::cout << "[Unit] 响应式 Derived<T> 自动依赖追踪与 Memoization..." << std::endl;
    State<std::string> first{"Kerne"};
    State<std::string> last{"Tile"};
    int notify_count = 0;
    auto full = ktui::computed([&]() { return first.get() + "-" + last.get(); }, first, last);
    check(full.get() == "Kerne-Tile", "Derived initial value computed");

    full.subscribe([&](const std::string&) { ++notify_count; });
    WidgetPtr text_w = Text("").bind(&RenderText::set_text, full);
    auto node = std::static_pointer_cast<RenderText>(text_w->create_render_node());
    check(node->text() == "Kerne-Tile", "Derived binds directly to RenderText");

    first.set("KTUI");
    check(full.get() == "KTUI-Tile" && node->text() == "KTUI-Tile" && notify_count == 1,
          "Derived updates bound widget when dependency changes");

    // 重复写入相同值时应被 Memoization 过滤，不产生冗余通知
    first.set("KTUI");
    check(notify_count == 1, "Derived memoizes identical value without redundant notification");
}

void test_reconciler_keyed_in_place_fast_path() {
    std::cout << "[Unit] Reconciler O(N) 原地 Keyed Diff 快路径..." << std::endl;
    RenderDecoratedBox parent;
    std::vector<std::shared_ptr<RenderBox>> storage;
    std::vector<std::string> keys;

    struct Spec { std::string key; int val; };
    struct TrackedBox : RenderDecoratedBox {
        int mounts = 0, unmounts = 0;
        void on_mounted() override { ++mounts; }
        void on_unmounted() override { ++unmounts; }
    };
    std::vector<Spec> specs{{"a", 1}, {"b", 2}, {"c", 3}};
    int created = 0, updated = 0;

    Reconciler::sync_owned_children_keyed(
        &parent, storage, keys, specs,
        [](const Spec& s) { return s.key; },
        [&](const Spec&) { ++created; return make_render_node<TrackedBox>(); },
        [&](RenderBox*, const Spec&) { ++updated; }
    );
    check(created == 3 && updated == 0 && storage.size() == 3, "Initial keyed sync creates 3 nodes");
    RenderBox* orig_b = storage[1].get();
    const auto a = std::static_pointer_cast<TrackedBox>(storage[0]);
    const auto b = std::static_pointer_cast<TrackedBox>(storage[1]);
    const auto c = std::static_pointer_cast<TrackedBox>(storage[2]);

    // 相同 Key 顺序更新：必须命中原地快路径（零重建，指针地址完全不变）
    specs[1].val = 20;
    Reconciler::sync_owned_children_keyed(
        &parent, storage, keys, specs,
        [](const Spec& s) { return s.key; },
        [&](const Spec&) { ++created; return make_render_node<RenderDecoratedBox>(); },
        [&](RenderBox*, const Spec&) { ++updated; }
    );
    check(created == 3 && updated == 3 && storage[1].get() == orig_b,
          "Identical key order updates in-place without recreating nodes");

    // 重排 + 新增：复用 b，新增 d，释放 a
    std::vector<Spec> reordered{{"c", 3}, {"b", 22}, {"d", 4}};
    Reconciler::sync_owned_children_keyed(
        &parent, storage, keys, reordered,
        [](const Spec& s) { return s.key; },
        [&](const Spec&) { ++created; return make_render_node<RenderDecoratedBox>(); },
        [&](RenderBox*, const Spec&) { ++updated; }
    );
    check(created == 4 && storage.size() == 3 && storage[1].get() == orig_b,
          "Keyed reorder reuses existing node b and creates only d");
    check(a->unmounts == 1 && !a->parent() && b->mounts == 1 && c->mounts == 1
          && b->unmounts == 0 && c->unmounts == 0, "Only removed keys unmount");
    check(parent.child_count() == 3 && parent.first_child() == c.get() && !c->prev_sibling()
          && c->next_sibling() == b.get() && b->prev_sibling() == c.get()
          && b->next_sibling() == parent.last_child() && parent.last_child()->prev_sibling() == b.get()
          && !parent.last_child()->next_sibling(), "Keyed move preserves both sibling directions");
}

void test_frame_telemetry_ring_buffer() {
    std::cout << "[Unit] FrameTelemetry 120 帧零分配遥测环..." << std::endl;
    FrameTelemetry tel;
    check(tel.frame_count() == 0 && tel.avg_frame_ms() == 0.0f, "Empty telemetry returns 0");
    for (int i = 1; i <= 20; ++i) {
        tel.record(1.0f, 2.0f, static_cast<float>(i));
    }
    check(tel.frame_count() == 20 && tel.sample_count() == 20, "Recorded 20 samples");
    check(std::abs(tel.avg_layout_ms() - 1.0f) < 0.01f && std::abs(tel.avg_paint_ms() - 2.0f) < 0.01f,
          "Average layout/paint ms accurate");
    check(tel.p95_frame_ms() >= 19.0f && tel.estimated_fps() > 0.0f,
          "P95 frame time and FPS computed accurately");
}

void test_uax14_word_wrap_and_kinsoku() {
    std::cout << "[Test] UAX #14 word wrap & CJK kinsoku..." << std::endl;
    // 英文按词折行：避免把 "Gallery" 劈成两半
    const float w_hello_ktui = TextMeasure::measure_width("Hello KTUI ", 14.0f);
    const auto en_lines = TextMeasure::wrap_lines("Hello KTUI Gallery", 14.0f, w_hello_ktui + 2.0f);
    check(en_lines.size() == 2, "English sentence wraps at word boundary into 2 lines");
    if (en_lines.size() == 2) {
        check(en_lines[0] == "Hello KTUI" && en_lines[1] == "Gallery",
              "Word wrap preserves whole words without splitting 'Gallery'");
    }

    // 中文避头标点：句号不允许出现在第二行行首
    const std::string cjk = "\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C\xE3\x80\x82\xE6\xB5\x8B\xE8\xAF\x95"; // 你好世界。测试
    const float w_4chars = TextMeasure::measure_width("\xE4\xBD\xA0\xE5\xA5\xBD\xE4\xB8\x96\xE7\x95\x8C", 14.0f);
    const auto zh_lines = TextMeasure::wrap_lines(cjk, 14.0f, w_4chars + 0.5f);
    check(zh_lines.size() >= 2, "CJK text wraps into multiple lines");
    if (zh_lines.size() >= 2) {
        const bool starts_with_period = zh_lines[1].rfind("\xE3\x80\x82", 0) == 0;
        check(!starts_with_period, "CJK kinsoku forbids '。' at start of wrapped line");
    }
}

void test_deferred_unmount_and_repaint_boundary() {
    std::cout << "[Test] DeferredUnmountQueue & RepaintBoundary..." << std::endl;
    bool destroyed = false;
    struct WatchNode : public RenderNode {
        bool* flag;
        explicit WatchNode(bool* f) : flag(f) {}
        ~WatchNode() override { *flag = true; }
    };

    {
        DeferredUnmountQueue::DispatchScope scope;
        auto node = std::make_shared<WatchNode>(&destroyed);
        DeferredUnmountQueue::global().defer(std::move(node));
        check(!destroyed && DeferredUnmountQueue::global().pending_count() >= 1,
              "Deferred node stays alive during active dispatch scope");
    }
    check(destroyed && DeferredUnmountQueue::global().pending_count() == 0,
          "Deferred node destroyed immediately when dispatch scope ends");

    // RepaintBoundary 阻断向上标脏 m_needs_paint
    RenderNode root, boundary, leaf;
    root.append_child(&boundary);
    boundary.append_child(&leaf);
    boundary.set_repaint_boundary(true);
    root.clear_dirty_recursive();
    leaf.mark_needs_paint();
    check(leaf.needs_paint() && boundary.needs_paint(),
          "Leaf and its RepaintBoundary marked needs_paint");
    check(!root.needs_paint() && root.child_needs_paint(),
          "RepaintBoundary blocks ancestor needs_paint while flagging child_needs_paint");
}

void test_transform_and_opacity_scopes() {
    std::cout << "[Test] PaintContext TransformScope & OpacityScope..." << std::endl;
    PaintContext ctx(nullptr, 1.0f, true);
    check(ctx.current_opacity() == 1.0f && !ctx.is_invisible(), "Initial opacity is 1.0");
    {
        PaintContext::OpacityScope op1(ctx, 0.5f);
        check(std::abs(ctx.current_opacity() - 0.5f) < 1e-4f, "Outer opacity 0.5");
        {
            PaintContext::OpacityScope op2(ctx, 0.0f);
            check(ctx.is_invisible(), "Zero opacity marks context invisible");
            ctx.draw_rect(Rect::from_xywh(0, 0, 10, 10), Color{1, 1, 1, 1});
            check(ctx.primitive_count() == 0, "Invisible opacity culls draw_rect");
        }
        check(std::abs(ctx.current_opacity() - 0.5f) < 1e-4f, "Opacity restored after scope exit");
    }
    {
        PaintContext::TransformScope tr(ctx, Mat2D::scaling(2.0f, 2.0f));
        check(std::abs(ctx.current_transform().approx_scale() - 2.0f) < 1e-4f, "TransformScope applies scale");
    }
    check(ctx.current_transform().is_identity(), "TransformScope restores identity on exit");
}

void test_text_block_selection_and_zstack_alignment() {
    std::cout << "[Test] TextBlock selection/clipboard & ZStack bounded alignment..." << std::endl;

    // 1. TextBlock 排版、选区、双击选词、Ctrl+A / Ctrl+C 与禁用选区
    {
        std::string last_sel;
        WidgetPtr w = TextBlock("Hello KerneTile 世界\nSecond line sample")
            .font_size(14.0f)
            .bold(true)
            .italic(true)
            .underline(true)
            .strikethrough(true)
            .overflow(TextOverflow::Wrap)
            .text_alignment(TextAlignment::Left)
            .is_text_selection_enabled(true)
            .on_selection_changed([&](const std::string& s) { last_sel = s; });

        auto node = std::static_pointer_cast<RenderTextBlock>(w->create_render_node());
        check(node != nullptr && node->is_focusable, "Selectable TextBlock is focusable");
        check(node->cursor_shape == CursorShape::IBeam, "Selectable TextBlock uses IBeam cursor");

        node->layout(BoxConstraints::loose(Vec2{360.0f, 300.0f}), false);
        check(node->size().x > 0.0f && node->size().y > 24.0f, "Multi-line TextBlock has positive layout size");

        // Ctrl+A & Ctrl+C
        Clipboard::set_text("");
        KeyEvent ka{};
        ka.type = PlatformEventType::KeyDown;
        ka.logical_key = LogicalKey::key_a;
        ka.modifiers.ctrl = true;
        InputMessage ctrl_a;
        ctrl_a.kind = InputMessageKind::Keyboard;
        ctrl_a.key_event = &ka;
        check(node->handle_input_message(ctrl_a) == InputMessageResult::Handled, "Ctrl+A handled");
        check(node->has_selection() && node->selected_text() == node->text(), "Ctrl+A selects full text");
        check(last_sel == node->text(), "on_selection_changed receives full text");

        KeyEvent kc{};
        kc.type = PlatformEventType::KeyDown;
        kc.logical_key = LogicalKey::key_c;
        kc.modifiers.ctrl = true;
        InputMessage ctrl_c;
        ctrl_c.kind = InputMessageKind::Keyboard;
        ctrl_c.key_event = &kc;
        check(node->handle_input_message(ctrl_c) == InputMessageResult::Handled, "Ctrl+C handled");
        check(Clipboard::get_text() == node->text(), "Ctrl+C writes selected text to clipboard");

        KeyEvent ke{};
        ke.type = PlatformEventType::KeyDown;
        ke.logical_key = LogicalKey::escape;
        InputMessage esc;
        esc.kind = InputMessageKind::Keyboard;
        esc.key_event = &ke;
        check(node->handle_input_message(esc) == InputMessageResult::Handled, "Esc clears selection");
        check(!node->has_selection() && last_sel.empty(), "Selection cleared on Esc");

        // 鼠标拖选与禁用选中隔离
        PointerEvent p_down{};
        p_down.kind_tag = PointerEventKind::Down;
        p_down.type = PlatformEventType::PointerDown;
        p_down.button = PointerButton::Primary;
        p_down.device_kind = PointerDeviceKind::Mouse;
        p_down.position = PointF{2.0f, 8.0f};
        p_down.local_position = PointF{2.0f, 8.0f};
        InputMessage m_down;
        m_down.kind = InputMessageKind::Pointer;
        m_down.pointer = &p_down;
        node->handle_input_message(m_down);

        PointerEvent p_move{};
        p_move.kind_tag = PointerEventKind::Move;
        p_move.type = PlatformEventType::PointerMove;
        p_move.button = PointerButton::Primary;
        p_move.device_kind = PointerDeviceKind::Mouse;
        p_move.position = PointF{120.0f, 8.0f};
        p_move.local_position = PointF{120.0f, 8.0f};
        InputMessage m_move;
        m_move.kind = InputMessageKind::Pointer;
        m_move.pointer = &p_move;
        node->handle_input_message(m_move);
        check(node->has_selection() && !node->selected_text().empty(), "Mouse drag selects non-empty text");

        PointerEvent p_up{};
        p_up.kind_tag = PointerEventKind::Up;
        p_up.type = PlatformEventType::PointerUp;
        p_up.button = PointerButton::Primary;
        p_up.device_kind = PointerDeviceKind::Mouse;
        p_up.position = PointF{120.0f, 8.0f};
        p_up.local_position = PointF{120.0f, 8.0f};
        InputMessage m_up;
        m_up.kind = InputMessageKind::Pointer;
        m_up.pointer = &p_up;
        node->handle_input_message(m_up);

        // 连续两次点击选中整词 "Hello"
        PointerEvent d1{};
        d1.kind_tag = PointerEventKind::Down;
        d1.type = PlatformEventType::PointerDown;
        d1.button = PointerButton::Primary;
        d1.device_kind = PointerDeviceKind::Mouse;
        d1.position = PointF{10.0f, 8.0f};
        d1.local_position = PointF{10.0f, 8.0f};
        InputMessage md1;
        md1.kind = InputMessageKind::Pointer;
        md1.pointer = &d1;
        node->handle_input_message(md1);
        node->handle_input_message(md1);
        check(node->selected_text() == "Hello", "Double-click selects whole word 'Hello'");

        node->set_is_text_selection_enabled(false);
        check(!node->is_focusable && !node->has_selection(), "Disabling selection clears selection and focusable flag");
    }

    // 2. ZStack 显式 .height() 配合九宫格 BottomLeft 与 StackFit::Expand
    {
        WidgetPtr tile = Box().size(100.0f, 30.0f);
        WidgetPtr badge = Positioned(Box().size(40.0f, 20.0f)).right(6.0f).bottom(6.0f);
        WidgetPtr z = ZStack { tile, badge }
            .height(140.0f)
            .padding(10.0f)
            .alignment(Alignment::bottom_left());

        auto z_node = std::static_pointer_cast<RenderZStack>(z->create_render_node());
        auto tile_node = tile->render_node();
        auto badge_node = badge->render_node();
        check(z_node && tile_node && badge_node, "ZStack and children created");

        z_node->layout(BoxConstraints{400.0f, 400.0f, 0.0f, 140.0f}, false);
        check(std::abs(z_node->size().x - 400.0f) < 0.5f && std::abs(z_node->size().y - 140.0f) < 0.5f,
              "ZStack respects explicit height(140)");
        // inner_size = {380, 120}, tile = {100, 30}, BottomLeft => offset = {10, 10 + (120 - 30)} = {10, 100}
        check(std::abs(tile_node->offset().x - 10.0f) < 0.5f && std::abs(tile_node->offset().y - 100.0f) < 0.5f,
              "ZStack BottomLeft places non-positioned child at bottom of 140px stage");
        // Positioned badge at right(6).bottom(6) => {10 + (380 - 6 - 40), 10 + (120 - 6 - 20)} = {344, 104}
        check(std::abs(badge_node->offset().x - 344.0f) < 0.5f && std::abs(badge_node->offset().y - 104.0f) < 0.5f,
              "Positioned badge stays anchored at bottom-right corner");

        z_node->set_fit(StackFit::Expand);
        z_node->layout(BoxConstraints{400.0f, 400.0f, 0.0f, 140.0f}, false);
        check(std::abs(tile_node->size().x - 380.0f) < 0.5f && std::abs(tile_node->size().y - 120.0f) < 0.5f,
              "StackFit::Expand stretches non-positioned child to inner_size");
        check(std::abs(badge_node->size().x - 40.0f) < 0.5f && std::abs(badge_node->size().y - 20.0f) < 0.5f,
              "StackFit::Expand leaves Positioned child size unchanged");
    }
}

void test_media_widgets_property_bindings() {
    std::cout << "[TEST] Media widgets single-property setters & bindings..." << std::endl;

    // 1. Svg 属性绑定（dimensions, fill, stroke_width, preserve_color）
    {
        WidgetPtr w = Svg("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><circle cx='12' cy='12' r='8' fill='#10B981'/></svg>")
            .preserve_color(true)
            .size(48.0f);
        auto node = std::static_pointer_cast<RenderSvg>(w->create_render_node());
        check(node != nullptr, "RenderSvg node created");
        node->set_dimensions(64.0f, 64.0f);
        node->set_fill(false);
        node->set_stroke_width(2.0f);
        node->set_preserve_color(false);
        node->layout(BoxConstraints{0.0f, 200.0f, 0.0f, 200.0f}, false);
        check(std::abs(node->size().x - 64.0f) < 0.5f && std::abs(node->size().y - 64.0f) < 0.5f,
              "RenderSvg set_dimensions updates layout size");
    }

    // 2. PersonPicture 单属性绑定（display_name, initials, diameter, presence）
    {
        WidgetPtr w = PersonPicture("Jane Doe").diameter(52.0f).presence(PersonPresence::Available);
        auto node = std::static_pointer_cast<RenderPersonPicture>(w->create_render_node());
        check(node && node->initials() == "JD", "PersonPicture initial extraction 'JD'");
        node->set_display_name("Lin Siyuan");
        check(node->initials() == "LS", "PersonPicture set_display_name updates initials to 'LS'");
        node->set_initials("KT");
        node->set_display_name("Another Name");
        check(node->initials() == "KT", "Explicit initials are preserved across set_display_name");
        node->set_initials("");
        check(node->initials() == "AN", "Clearing explicit initials restores auto-extraction");
        node->set_diameter(80.0f);
        node->set_presence(PersonPresence::Busy);
        node->layout(BoxConstraints{0.0f, 200.0f, 0.0f, 200.0f}, false);
        check(std::abs(node->size().x - 80.0f) < 0.5f && std::abs(node->size().y - 80.0f) < 0.5f,
              "RenderPersonPicture set_diameter updates layout size");
    }

    // 3. Chart 单属性绑定（donut_ratio, show_grid, show_points, y_range）
    {
        WidgetPtr w = Chart(ChartType::Donut)
            .slices({ChartSlice("A", 3.0f), ChartSlice("B", 7.0f)})
            .height(200.0f);
        auto node = std::static_pointer_cast<RenderChart>(w->create_render_node());
        check(node != nullptr, "RenderChart node created");
        node->set_donut_ratio(0.72f);
        node->set_show_grid(false);
        node->set_show_points(true);
        node->set_y_range(0.0f, 100.0f);
        node->layout(BoxConstraints{300.0f, 300.0f, 0.0f, 400.0f}, false);
        check(std::abs(node->size().x - 300.0f) < 0.5f && std::abs(node->size().y - 200.0f) < 0.5f,
              "RenderChart lays out with height(200)");
    }

    // 4. CommandBar, TabView & BreadcrumbBar 新增单属性绑定验证
    {
        WidgetPtr cb_w = CommandBar({CommandBarItem("保存")}).width(400.0f);
        auto cb_node = std::static_pointer_cast<RenderCommandBar>(cb_w->create_render_node());
        check(cb_node != nullptr, "RenderCommandBar node created");
        cb_node->set_default_label_position(CommandBarDefaultLabelPosition::Bottom);
        cb_node->layout(BoxConstraints{0.0f, 800.0f, 0.0f, 200.0f}, false);
        check(std::abs(cb_node->size().x - 400.0f) < 0.5f && std::abs(cb_node->size().y - 56.0f) < 0.5f,
              "RenderCommandBar Bottom mode height is 56px");
        cb_node->set_width(240.0f);
        cb_node->set_default_label_position(CommandBarDefaultLabelPosition::Collapsed);
        cb_node->layout(BoxConstraints{0.0f, 800.0f, 0.0f, 200.0f}, false);
        check(std::abs(cb_node->size().x - 240.0f) < 0.5f && std::abs(cb_node->size().y - 40.0f) < 0.5f,
              "RenderCommandBar set_width & Collapsed mode layout correctly");

        WidgetPtr tv_w = TabView({TabViewItem("Tab1").id("t1")}).height(180.0f);
        auto tv_node = std::static_pointer_cast<RenderTabView>(tv_w->create_render_node());
        check(tv_node != nullptr, "RenderTabView node created");
        tv_node->set_add_tab_button_visible(false);
        tv_node->layout(BoxConstraints{320.0f, 320.0f, 0.0f, 400.0f}, false);
        check(std::abs(tv_node->size().y - 180.0f) < 0.5f, "RenderTabView maintains height(180)");

        WidgetPtr bb_w = BreadcrumbBar({BreadcrumbItem("root").id("r"), BreadcrumbItem("dir").id("d")}).font_size(14.0f);
        auto bb_node = std::static_pointer_cast<RenderBreadcrumbBar>(bb_w->create_render_node());
        check(bb_node != nullptr && bb_node->full_path("/") == "root/dir", "RenderBreadcrumbBar created");
        bb_node->set_font_size(18.0f);
        bb_node->layout(BoxConstraints{0.0f, 400.0f, 0.0f, 100.0f}, false);
        check(bb_node->size().x > 0.0f && bb_node->size().y > 0.0f, "RenderBreadcrumbBar lays out after set_font_size");
    }

    // 5. InfoBadge, InfoBar & Tooltip 新增单属性绑定验证
    {
        WidgetPtr ib_w = InfoBadge(105).max_value(99).severity(InfoBadgeSeverity::Critical);
        auto ib_node = std::static_pointer_cast<RenderInfoBadge>(ib_w->create_render_node());
        check(ib_node && ib_node->formatted_text() == "99+", "InfoBadge formats 105 with max_value(99) as '99+'");
        ib_node->set_max_value(199);
        ib_node->set_severity(InfoBadgeSeverity::Success);
        check(ib_node->formatted_text() == "105", "InfoBadge set_max_value(199) updates formatted_text to '105'");
        ib_node->set_value(-1);
        check(ib_node->formatted_text().empty(), "InfoBadge dot mode (-1) has empty formatted_text");

        WidgetPtr bar_w = InfoBar("Init").title("T").is_closable(true);
        auto bar_node = std::static_pointer_cast<RenderInfoBar>(bar_w->create_render_node());
        check(bar_node && bar_node->is_open(), "RenderInfoBar created open");
        bar_node->set_is_closable(false);
        bar_node->set_title("Updated");
        bar_node->set_message("New message");
        bar_node->set_severity(InfoBarSeverity::Warning);
        check(bar_node->severity() == InfoBarSeverity::Warning, "RenderInfoBar severity updated");

        WidgetPtr tip_w = Tooltip(Box().size(40.0f, 24.0f)).text("Old Tip").delay_sec(0.4f);
        auto tip_node = std::static_pointer_cast<RenderTooltipArea>(tip_w->create_render_node());
        check(tip_node && tip_node->text() == "Old Tip", "Tooltip initialized text");
        tip_node->set_text("New Tip");
        tip_node->set_delay_sec(0.15f);
        check(tip_node->text() == "New Tip", "RenderTooltipArea set_text updated");
    }

    // 6. 回归测试：ZStack 包裹尺寸、ProgressRing 底轨开关、Tooltip 多行折行、shared_ptr<Property> 跨作用域绑定
    {
        WidgetPtr btn_box = Box().size(120.0f, 40.0f);
        WidgetPtr badge = Positioned(Box().size(16.0f, 16.0f)).right(0.0f).top(0.0f);
        WidgetPtr zs = ZStack { btn_box, badge };
        auto zs_node = std::static_pointer_cast<RenderZStack>(zs->create_render_node());
        auto badge_node = badge->render_node();
        zs_node->layout(BoxConstraints{0.0f, 800.0f, 0.0f, 400.0f}, false);
        check(std::abs(zs_node->size().x - 120.0f) < 0.5f && std::abs(zs_node->size().y - 40.0f) < 0.5f,
              "ZStack Loose with Positioned wraps non-positioned child size (120x40), not max_width(800)");
        check(std::abs(badge_node->offset().x - 104.0f) < 0.5f && std::abs(badge_node->offset().y - 0.0f) < 0.5f,
              "Positioned badge anchors tightly to right edge of wrapped ZStack (x=104)");

        ProgressRingData pr_data{};
        pr_data.indeterminate = false;
        pr_data.value = 0.58f;
        pr_data.show_track = false;
        auto pr_style = ProgressRingStyleResolver::resolve(pr_data, ProgressRingInteractiveState{}, Theme::dark());
        check(!pr_style.show_track, "ProgressRingStyleResolver respects show_track=false in determinate mode");

        RenderTooltipPopup long_tip("即使控件靠近宿主窗口边缘，也可突破主窗口绘制完整 ToolTip 提示文案并且自动多行折行展示");
        Vec2 tip_sz = long_tip.compute_ideal_size();
        check(tip_sz.x <= 320.0f + 0.5f && tip_sz.y > 38.0f,
              "RenderTooltipPopup wraps long text into multi-line height within 320px width");

        WidgetPtr info_w;
        WidgetPtr toggle_w;
        {
            auto local_closable = std::make_shared<Property<bool>>(true);
            info_w = InfoBar("Body").is_closable(true).bind(&RenderInfoBar::set_is_closable, local_closable);
            toggle_w = ToggleSwitch().bind_two_way(local_closable);
            local_closable->set(false);
        }
        auto info_node = std::static_pointer_cast<RenderInfoBar>(info_w->create_render_node());
        auto toggle_node = toggle_w->create_render_node();
        check(info_node && !info_node->is_closable() && toggle_node,
              "shared_ptr<Property<bool>> binding stays alive and applies false to RenderInfoBar");
    }
}

void test_nav_scroll_click_progress_ring_sdf_and_state_binding() {
    std::cout << "[Unit] NavigationView 滚动首击、ProgressRing SDF 与 State<T> 绑定回归..." << std::endl;

    // 1. NavigationView 首次滚动左侧栏后指针点击不应跳回原点选错页面
    {
        std::vector<NavigationViewItem> items;
        for (int i = 0; i < 20; ++i) {
            items.emplace_back("item_" + std::to_string(i), "Item " + std::to_string(i), NavigationIcon::Home);
        }
        State<std::string> selected{"item_0"};
        WidgetPtr nav_w = NavigationView(items)
            .pane_display_mode(NavigationPaneDisplayMode::Left)
            .is_pane_open(true)
            .is_search_box_visible(false)
            .bind_two_way(selected);

        auto nav_node = std::static_pointer_cast<RenderNavigationView>(nav_w->create_render_node());
        nav_node->layout(BoxConstraints::tight(Vec2{800.0f, 260.0f}), false);

        PaintContext headless_ctx(nullptr);
        // 推进初始展开动画至稳态 (RenderNavigationView 使用 steady_clock 推进展开动画)
        for (int f = 0; f < 20; ++f) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
            nav_node->paint(headless_ctx);
        }

        EventDispatcher disp;
        FocusManager focus_mgr;

        FrameClock::global().enable_virtual_time(0.0);

        for (int k = 0; k < 4; ++k) {
            PointerScrollEvent wheel;
            wheel.position = PointF{60.0f, 120.0f};
            wheel.local_position = PointF{60.0f, 120.0f};
            wheel.delta = PointF{0.0f, 120.0f};
            disp.dispatch_pointer_event(nav_node.get(), wheel);
        }
        for (int f = 0; f < 24; ++f) {
            FrameClock::global().advance_virtual(0.016f);
            nav_node->paint(headless_ctx);
        }

        // 模拟 Window::PointerDown 先以 keyboard_initiated=false 请求焦点，再分发 Tap 事件
        focus_mgr.request_focus(nav_node.get(), false);

        PointerDownEvent down;
        down.pointer = 1;
        down.button = PointerButton::Primary;
        down.buttons = PointerButtons::kPrimary;
        down.position = PointF{60.0f, 120.0f};
        down.local_position = PointF{60.0f, 120.0f};
        disp.dispatch_pointer_event(nav_node.get(), down);

        PointerUpEvent up;
        up.pointer = 1;
        up.button = PointerButton::Primary;
        up.buttons = PointerButtons::kNone;
        up.position = PointF{60.0f, 120.0f};
        up.local_position = PointF{60.0f, 120.0f};
        disp.dispatch_pointer_event(nav_node.get(), up);

        FrameClock::global().disable_virtual_time();

        const std::string picked = selected.get();
        check(picked != "item_0" && picked != "item_1" && picked != "item_2" && picked != "item_3",
              "Pointer focus after initial menu scroll preserves scroll offset and selects scrolled item");
    }

    // 2. ProgressRing 解析圆形 SDF 抗锯齿光栅验证 (1 个 draw_image 图元 + 平滑半透明 AA 边缘 + 同心底轨/弧线)
    {
        auto renderer = kernetile::KerneTileRenderer::create(kernetile::RendererConfig{
            .width = 64,
            .height = 64,
            .atlas_size = 512,
            .color_atlas_size = 256,
            .force_cpu_fallback = true,
        });
        RenderProgressRing ring;
        ring.set_indeterminate(false);
        ring.set_value(0.5f, false);
        ring.set_ring_size(48.0f);
        ring.set_stroke_width(4.0f);
        ring.set_show_track(true);
        ring.layout(BoxConstraints::tight(Vec2{48.0f, 48.0f}), false);

        PaintContext ctx(renderer.get());
        renderer->begin_frame();
        ring.paint(ctx);
        renderer->end_frame();

        check(ctx.primitive_count() == 1, "ProgressRing emits 1 unified analytic SDF draw_image primitive");

        std::vector<uint8_t> rgba(64u * 64u * 4u, 0);
        renderer->render_to_rgba8(rgba.data());
        auto alpha_at = [&](uint32_t x, uint32_t y) {
            return rgba[(static_cast<size_t>(y) * 64u + x) * 4u + 3u];
        };
        // 圆环中心 (24,24) 必须完全透明，外环右侧弧 (x=46, y=24) 应有高不透明度
        check(alpha_at(24, 24) == 0, "ProgressRing center pixel remains transparent");
        check(alpha_at(46, 24) > 200, "ProgressRing right arc midpoint rendered solidly");
    }

    // 3. State<T> 跨作用域持久化生命周期与双向绑定验证
    {
        WidgetPtr toggle_w;
        WidgetPtr bar_w;
        {
            State<bool> flag{true};
            toggle_w = ToggleSwitch().bind_two_way(flag);
            bar_w = InfoBar("Notice").bind(&RenderInfoBar::set_is_closable, flag);
            flag.set(false);
        }
        auto bar_node = std::static_pointer_cast<RenderInfoBar>(bar_w->create_render_node());
        auto tog_node = toggle_w->create_render_node();
        check(bar_node && !bar_node->is_closable() && tog_node,
              "State<bool> outlives builder scope and keeps one-way and two-way bindings active");
    }
}

void test_pluggable_button_style_and_events() {
    std::cout << "[Unit] Button 三层分离 + 可插拔 IButtonStyle (单控件 / 局部 / 全局)..." << std::endl;

    struct MockMaterialButtonStyle final : public IButtonStyle {
        float pill_radius{18.0f};
        float fixed_height{44.0f};
        int event_count{0};
        int press_down_count{0};
        int press_up_count{0};
        int double_click_count{0};

        MockMaterialButtonStyle() = default;
        MockMaterialButtonStyle(float r, float h) : pill_radius(r), fixed_height(h) {}

        Vec2 measure(const ButtonData&,
                     const ButtonInteractiveState&,
                     const ButtonStyleConfig&,
                     const BoxConstraints& constraints,
                     const Theme&,
                     RenderBox*) override {
            return constraints.constrain(Vec2{120.0f, fixed_height});
        }

        void paint(PaintContext&,
                   const Rect&,
                   const ButtonData&,
                   const ButtonInteractiveState&,
                   const ButtonStyleConfig&,
                   const Theme&,
                   const SurfaceMaterial*,
                   RenderBox*,
                   StyleHost&) override {}

        void on_event(const ButtonStyleEvent& ev,
                      const ButtonData&,
                      const ButtonInteractiveState&,
                      const ButtonStyleConfig&,
                      const Theme&,
                      StyleHost&) override {
            ++event_count;
            if (ev.kind == ButtonStyleEvent::Kind::PressDown) ++press_down_count;
            if (ev.kind == ButtonStyleEvent::Kind::PressUp) ++press_up_count;
            if (ev.kind == ButtonStyleEvent::Kind::DoubleClick) ++double_click_count;
        }

        float surface_corner_radius(const ButtonStyleConfig&,
                                    const ButtonInteractiveState&,
                                    const Theme&) const noexcept override {
            return pill_radius;
        }
    };

    // 1. 单控件 .style<T>() 与带参数原型 .style(T{...})
    {
        WidgetPtr w1 = Button("Material").style<MockMaterialButtonStyle>();
        auto n1 = std::static_pointer_cast<RenderButton>(w1->create_render_node());
        n1->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(n1->size().y - 44.0f) < 0.01f, "Per-widget .style<T>() measures with custom style");
        check(std::abs(n1->surface_corner_radius() - 18.0f) < 0.01f, "Per-widget .style<T>() reports custom corner radius");

        WidgetPtr w2 = Button("Custom").style(MockMaterialButtonStyle(22.0f, 50.0f));
        auto n2 = std::static_pointer_cast<RenderButton>(w2->create_render_node());
        n2->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(n2->size().y - 50.0f) < 0.01f && std::abs(n2->surface_corner_radius() - 22.0f) < 0.01f,
              "Per-widget .style(prototype) preserves custom parameters");
    }

    // 2. 局部 StyleScopeGuard 覆盖与退出自动恢复
    {
        WidgetPtr before_w = Button("Before");
        auto before_n = std::static_pointer_cast<RenderButton>(before_w->create_render_node());
        before_n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(before_n->surface_corner_radius() - 4.0f) < 0.01f, "Default button uses FluentButtonStyle (r=4)");

        {
            StyleScopeGuard scope;
            scope.use<IButtonStyle>(MockMaterialButtonStyle(20.0f, 48.0f));
            WidgetPtr scoped_w = Button("Scoped");
            auto scoped_n = std::static_pointer_cast<RenderButton>(scoped_w->create_render_node());
            scoped_n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
            check(std::abs(scoped_n->size().y - 48.0f) < 0.01f &&
                  std::abs(scoped_n->surface_corner_radius() - 20.0f) < 0.01f,
                  "StyleScopeGuard overrides button style within scope");
        }

        WidgetPtr after_w = Button("After");
        auto after_n = std::static_pointer_cast<RenderButton>(after_w->create_render_node());
        after_n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(after_n->surface_corner_radius() - 4.0f) < 0.01f, "StyleScopeGuard restores default style on exit");
    }

    // 3. 全局 ktui::use_style + 逻辑层按下/抬起/单击/双击事件派发到样式层
    {
        ktui::use_style<IButtonStyle, MockMaterialButtonStyle>();

        int presses = 0;
        int releases = 0;
        int clicks = 0;
        int dbl_clicks = 0;
        WidgetPtr w = Button("Global")
            .on_press([&] { ++presses; })
            .on_release([&] { ++releases; })
            .on_click([&] { ++clicks; })
            .on_double_click([&] { ++dbl_clicks; });
        auto node = std::static_pointer_cast<RenderButton>(w->create_render_node());
        node->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(node->size().y - 44.0f) < 0.01f, "Global ktui::use_style applies to newly created Button");

        PointerEvent enter{};
        enter.local_position = PointF{20.0f, 20.0f};
        node->on_pointer_enter(enter);

        auto do_click = [&]() {
            PointerEvent down{};
            down.button = PointerButton::Primary;
            down.local_position = PointF{20.0f, 20.0f};
            node->on_pointer_down(down);

            PointerEvent up{};
            up.button = PointerButton::Primary;
            up.local_position = PointF{20.0f, 20.0f};
            node->on_pointer_up(up);
        };

        do_click();
        do_click();

        auto* custom_style = static_cast<MockMaterialButtonStyle*>(node->style());
        check(presses == 2 && releases == 2 && clicks == 2 && dbl_clicks == 1,
              "Button logic fires press, release, click, and double-click callbacks");
        check(custom_style && custom_style->press_down_count == 2 &&
              custom_style->press_up_count == 2 && custom_style->double_click_count == 1,
              "Button logic forwards PressDown, PressUp and DoubleClick semantic events to IButtonStyle");

        // 3b. 经由完整 EventDispatcher + GestureArena 管线派发：验证单次松开不会触发 2 次 on_release / PressUp (Issue #10)
        {
            int disp_presses = 0;
            int disp_releases = 0;
            int disp_clicks = 0;
            int disp_dbl_clicks = 0;
            WidgetPtr dw = Button("Dispatcher")
                .on_press([&] { ++disp_presses; })
                .on_release([&] { ++disp_releases; })
                .on_click([&] { ++disp_clicks; })
                .on_double_click([&] { ++disp_dbl_clicks; });
            auto dnode = std::static_pointer_cast<RenderButton>(dw->create_render_node());
            dnode->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));

            EventDispatcher dispatcher;
            auto dispatch_click = [&](uint32_t pointer_id) {
                PointerEvent down{};
                down.kind_tag = PointerEventKind::Down;
                down.pointer = pointer_id;
                down.button = PointerButton::Primary;
                down.buttons = PointerButtons::kPrimary;
                down.position = PointF{20.0f, 20.0f};
                dispatcher.dispatch_pointer_event(dnode.get(), down);

                PointerEvent up{};
                up.kind_tag = PointerEventKind::Up;
                up.pointer = pointer_id;
                up.button = PointerButton::Primary;
                up.buttons = PointerButtons::kNone;
                up.position = PointF{20.0f, 20.0f};
                dispatcher.dispatch_pointer_event(dnode.get(), up);
            };

            dispatch_click(1);
            auto* dstyle = static_cast<MockMaterialButtonStyle*>(dnode->style());
            check(disp_presses == 1 && disp_releases == 1 && disp_clicks == 1 && disp_dbl_clicks == 0,
                  "EventDispatcher single click fires on_press/on_release/on_click exactly once (Issue #10)");
            check(dstyle && dstyle->press_down_count == 1 && dstyle->press_up_count == 1,
                  "EventDispatcher single click fires PressDown/PressUp style events exactly once");

            dispatch_click(2);
            check(disp_presses == 2 && disp_releases == 2 && disp_clicks == 2 && disp_dbl_clicks == 1,
                  "EventDispatcher double click fires on_release exactly once per release");
            check(dstyle && dstyle->press_down_count == 2 && dstyle->press_up_count == 2 &&
                  dstyle->double_click_count == 1,
                  "EventDispatcher double click fires PressUp exactly twice and DoubleClick once");
        }

        ktui::reset_style<IButtonStyle>();
    }

    // 4. 全基础输入控件可插拔样式接口 (Checkbox / ToggleSwitch / Radio / Slider / SegmentedControl / ComboBox / DropDown / Split)
    {
        struct CustomCheckboxStyle final : public ICheckboxStyle {
            Vec2 measure(const CheckboxData&, const CheckboxInteractiveState&, const CheckboxStyleConfig&,
                         const BoxConstraints& c, const Theme&) override { return c.constrain(Vec2{111.0f, 26.0f}); }
            void paint(PaintContext&, const Rect&, const CheckboxData&, const CheckboxInteractiveState&,
                       const CheckboxStyleConfig&, const Theme&, StyleHost&) override {}
        };
        struct CustomSwitchStyle final : public IToggleSwitchStyle {
            Vec2 measure(const ToggleSwitchData&, const ToggleSwitchInteractiveState&, const ToggleSwitchStyleConfig&,
                         const BoxConstraints& c, const Theme&) override { return c.constrain(Vec2{72.0f, 30.0f}); }
            void paint(PaintContext&, const Rect&, const ToggleSwitchData&, const ToggleSwitchInteractiveState&,
                       const ToggleSwitchStyleConfig&, const Theme&, StyleHost&) override {}
        };
        struct CustomSliderStyle final : public ISliderStyle {
            Vec2 measure(const SliderData&, const SliderInteractiveState&, const SliderStyleConfig&,
                         const BoxConstraints& c, const Theme&) override { return c.constrain(Vec2{210.0f, 36.0f}); }
            void paint(PaintContext&, const Rect&, const SliderData&, const SliderInteractiveState&,
                       const SliderStyleConfig&, const Theme&, StyleHost&) override {}
        };
        struct CustomComboStyle final : public IComboBoxStyle {
            Vec2 measure(const ComboBoxData&, const ComboBoxInteractiveState&, const ComboBoxStyleConfig&,
                         const BoxConstraints& c, const Theme&) override { return c.constrain(Vec2{195.0f, 38.0f}); }
            void paint_trigger(PaintContext&, const Rect&, const ComboBoxData&, const ComboBoxInteractiveState&,
                               const ComboBoxStyleConfig&, const Theme&, StyleHost&) override {}
            void paint_popup(PaintContext&, const Rect&, const ComboBoxPopupPaintState&,
                             const ComboBoxStyleConfig&, const Theme&) override {}
        };

        auto cb_w = WidgetPtr(Checkbox("Agree").style<CustomCheckboxStyle>());
        auto cb_n = std::static_pointer_cast<RenderCheckbox>(cb_w->create_render_node());
        cb_n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(cb_n->size().x - 111.0f) < 0.01f, "Checkbox pluggable ICheckboxStyle measure");

        auto sw_w = WidgetPtr(ToggleSwitch("Wi-Fi").style<CustomSwitchStyle>());
        auto sw_n = std::static_pointer_cast<RenderToggleSwitch>(sw_w->create_render_node());
        sw_n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(sw_n->size().x - 72.0f) < 0.01f, "ToggleSwitch pluggable IToggleSwitchStyle measure");

        auto sl_w = WidgetPtr(Slider(50.0f).style<CustomSliderStyle>());
        auto sl_n = std::static_pointer_cast<RenderSlider>(sl_w->create_render_node());
        sl_n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(sl_n->size().x - 210.0f) < 0.01f, "Slider pluggable ISliderStyle measure");

        auto cm_w = WidgetPtr(ComboBox({"A", "B"}).style<CustomComboStyle>());
        auto cm_n = std::static_pointer_cast<RenderComboBox>(cm_w->create_render_node());
        cm_n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(cm_n->size().x - 195.0f) < 0.01f, "ComboBox pluggable IComboBoxStyle measure");
    }
}

void test_pluggable_collection_and_dialog_styles() {
    std::cout << "[Unit] 集合类控件 (VirtualList / TreeView / DataGrid) 与 ContentDialog 可插拔样式..." << std::endl;

    // 1. VirtualList
    {
        struct CustomVirtualListStyle final : public IVirtualListStyle {
            Vec2 measure(const VirtualListStyleConfig&, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{260.0f, 180.0f});
            }
            void paint_container(PaintContext&, const Rect&, const VirtualListStyleConfig&, const Theme&) override {}
        };
        auto vl_w = WidgetPtr(VirtualList(100)
                                  .item_height(32.0f)
                                  .item_builder([](size_t) -> WidgetPtr { return TextBlock("row"); })
                                  .style<CustomVirtualListStyle>());
        auto vl_n = std::static_pointer_cast<RenderVirtualList>(vl_w->create_render_node());
        vl_n->layout(BoxConstraints::loose(Vec2{400.0f, 400.0f}));
        check(std::abs(vl_n->size().x - 260.0f) < 0.01f && std::abs(vl_n->size().y - 180.0f) < 0.01f,
              "VirtualList pluggable IVirtualListStyle measure");
        WidgetPtr plain = VirtualList(100).height(120.f).item_builder([](size_t) -> WidgetPtr { return Text("plain"); });
        plain->update_render_node(vl_n);
        vl_n->layout(BoxConstraints::loose(Vec2{400.f, 400.f}));
        check(!vl_n->style_tag() && std::abs(vl_n->size().y - 120.f) < 0.01f,
              "Replacing a custom list style restores the default measurement");
    }

    // 2. TreeView
    {
        struct CustomTreeViewStyle final : public ITreeViewStyle {
            float row_height() const noexcept override { return 40.0f; }
            Vec2 measure(const TreeViewStyleConfig&, float, bool, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{280.0f, 220.0f});
            }
            void paint(PaintContext&, const Rect&, const TreeViewPaintState&,
                       const TreeViewStyleConfig&, const Theme&, StyleHost&) override {}
        };
        std::vector<TreeViewNode> roots;
        roots.push_back(TreeViewNode("root", "Root"));
        auto tv_w = WidgetPtr(TreeView(std::move(roots)).style<CustomTreeViewStyle>());
        auto tv_n = std::static_pointer_cast<RenderTreeView>(tv_w->create_render_node());
        tv_n->layout(BoxConstraints::loose(Vec2{400.0f, 400.0f}));
        check(std::abs(tv_n->size().x - 280.0f) < 0.01f && std::abs(tv_n->size().y - 220.0f) < 0.01f,
              "TreeView pluggable ITreeViewStyle measure");
    }

    // 3. DataGrid
    {
        struct CustomDataGridStyle final : public IDataGridStyle {
            float header_height() const noexcept override { return 44.0f; }
            Vec2 measure(const DataGridStyleConfig&, const BoxConstraints& c) const noexcept override {
                return c.constrain(Vec2{320.0f, 240.0f});
            }
            void paint(PaintContext&, Vec2, const DataGridStyleConfig&,
                       const DataGridPaintState&, const Theme&, StyleHost&) override {}
        };
        auto dg_w = WidgetPtr(DataGrid({DataGridColumn("Name", 120.0f)}, {{"Alice"}, {"Bob"}})
                                  .style<CustomDataGridStyle>());
        auto dg_n = std::static_pointer_cast<RenderDataGrid>(dg_w->create_render_node());
        dg_n->layout(BoxConstraints::loose(Vec2{500.0f, 500.0f}));
        check(std::abs(dg_n->size().x - 320.0f) < 0.01f && std::abs(dg_n->size().y - 240.0f) < 0.01f,
              "DataGrid pluggable IDataGridStyle measure");
    }

    // 4. ContentDialog (via StyleScopeGuard)
    {
        struct CustomDialogStyle final : public IContentDialogStyle {
            Vec2 measure(const ContentDialogData&, const ContentDialogStyleConfig&,
                         const BoxConstraints& c, Vec2, const Theme&) const override {
                return c.constrain(Vec2{380.0f, 210.0f});
            }
            bool paint(PaintContext&, const Rect&, Vec2, Vec2, const ContentDialogData&,
                       const ContentDialogInteractiveState&, const ContentDialogStyleConfig&,
                       const Theme&, std::vector<ContentDialogButtonHit>&, StyleHost&) override {
                return false;
            }
        };
        StyleScopeGuard scope;
        scope.use<IContentDialogStyle, CustomDialogStyle>();
        ContentDialogDesc desc;
        desc.title = "Confirm";
        desc.content = "Proceed?";
        RenderContentDialog dlg(desc, nullptr);
        dlg.layout(BoxConstraints::loose(Vec2{800.0f, 600.0f}));
        check(std::abs(dlg.size().x - 380.0f) < 0.01f && std::abs(dlg.size().y - 210.0f) < 0.01f,
              "ContentDialog pluggable IContentDialogStyle via StyleScopeGuard");
    }
}

void test_pluggable_layout_widget_styles() {
    std::cout << "[Unit] 布局类可视控件 (SplitView / Expander / SettingsCard / SettingsExpander) 可插拔样式..." << std::endl;

    // 1. SplitView
    {
        struct CustomSplitStyle final : public ISplitViewStyle {
            int paint_calls{0};
            void paint_splitter(PaintContext&, Rect, const SplitViewStyleConfig&,
                                const SplitViewInteractiveState&, const Theme&) override {
                ++paint_calls;
            }
        };
        auto sv_w = WidgetPtr(SplitView(TextBlock("L"), TextBlock("R")).style<CustomSplitStyle>());
        auto sv_n = std::static_pointer_cast<RenderSplitView>(sv_w->create_render_node());
        sv_n->layout(BoxConstraints::tight(Vec2{400.0f, 200.0f}));
        check(sv_n->style() != nullptr, "SplitView pluggable ISplitViewStyle installed");
    }

    // 2. Expander
    {
        struct CustomExpanderStyle final : public IExpanderStyle {
            float header_height(const ExpanderData&, const ExpanderStyleConfig&) const noexcept override { return 64.0f; }
            float expand_progress() const noexcept override { return 0.0f; }
            void sync_expanded(bool, bool, StyleHost&) override {}
            void paint_frame_and_header(PaintContext&, Vec2, float, float, const ExpanderData&,
                                        const ExpanderInteractiveState&, const ExpanderStyleConfig&,
                                        const Theme&, StyleHost&) override {}
        };
        auto ex_w = WidgetPtr(Expander("Advanced", TextBlock("Body")).style<CustomExpanderStyle>());
        auto ex_n = std::static_pointer_cast<RenderExpander>(ex_w->create_render_node());
        ex_n->layout(BoxConstraints::loose(Vec2{400.0f, 300.0f}));
        check(std::abs(ex_n->size().y - 64.0f) < 0.01f, "Expander pluggable IExpanderStyle custom header height");
    }

    // 3. SettingsCard
    {
        struct CustomSettingsCardStyle final : public ISettingsCardStyle {
            float corner_radius(const SettingsCardData&) const noexcept override { return 12.0f; }
            SettingsCardLayoutMetrics layout(const SettingsCardData&, const SettingsCardStyleConfig&,
                                             const BoxConstraints& c, RenderBox*) const override {
                SettingsCardLayoutMetrics m;
                m.total_size = c.constrain(Vec2{360.0f, 76.0f});
                return m;
            }
            void paint(PaintContext&, const Rect&, const SettingsCardData&, const SettingsCardInteractiveState&,
                       const SettingsCardStyleConfig&, const SettingsCardLayoutMetrics&, RenderBox*, const Theme&) override {}
        };
        auto sc_w = WidgetPtr(SettingsCard("Display").style<CustomSettingsCardStyle>());
        auto sc_n = std::static_pointer_cast<RenderSettingsCard>(sc_w->create_render_node());
        sc_n->layout(BoxConstraints::loose(Vec2{500.0f, 200.0f}));
        check(std::abs(sc_n->size().y - 76.0f) < 0.01f && std::abs(sc_n->surface_corner_radius() - 12.0f) < 0.01f,
              "SettingsCard pluggable ISettingsCardStyle layout & corner radius");
    }

    // 4. SettingsExpander
    {
        struct CustomSettingsExpanderStyle final : public ISettingsExpanderStyle {
            float expand_progress() const noexcept override { return 0.0f; }
            void sync_expanded(bool, bool, StyleHost&) override {}
            SettingsExpanderLayoutMetrics layout(const SettingsExpanderData&, const SettingsExpanderStyleConfig&,
                                                 const BoxConstraints& c, RenderBox*,
                                                 const std::vector<std::shared_ptr<RenderBox>>&) const override {
                SettingsExpanderLayoutMetrics m;
                m.header_h = 82.0f;
                m.total_size = c.constrain(Vec2{360.0f, 82.0f});
                return m;
            }
            void paint(PaintContext&, const Rect&, const SettingsExpanderData&, const SettingsExpanderInteractiveState&,
                       const SettingsExpanderStyleConfig&, const SettingsExpanderLayoutMetrics&, RenderBox*,
                       const std::vector<std::shared_ptr<RenderBox>>&, const Theme&, StyleHost&) override {}
        };
        auto se_w = WidgetPtr(SettingsExpander("Privacy").style<CustomSettingsExpanderStyle>());
        auto se_n = std::static_pointer_cast<RenderSettingsExpander>(se_w->create_render_node());
        se_n->layout(BoxConstraints::loose(Vec2{500.0f, 300.0f}));
        check(std::abs(se_n->size().y - 82.0f) < 0.01f,
              "SettingsExpander pluggable ISettingsExpanderStyle layout");
    }
}

void test_pluggable_navigation_widget_styles() {
    std::cout << "[Unit] 导航类控件 (BreadcrumbBar / TabView / NavigationView) 可插拔样式..." << std::endl;

    // 1. BreadcrumbBar
    {
        struct CustomBreadcrumbStyle final : public IBreadcrumbBarStyle {
            BreadcrumbBarLayoutResult layout(const std::vector<BreadcrumbItem>&, const BreadcrumbBarStyleConfig&,
                                             const BoxConstraints& c) const override {
                BreadcrumbBarLayoutResult r;
                r.size = c.constrain(Vec2{240.0f, 40.0f});
                return r;
            }
            void paint(PaintContext&, Vec2, const std::vector<BreadcrumbItem>&, const std::vector<BreadcrumbSlot>&,
                       const BreadcrumbBarInteractiveState&, const BreadcrumbBarStyleConfig&, const Theme&) override {}
        };
        auto bb_w = WidgetPtr(BreadcrumbBar({"Home", "Docs"}).style<CustomBreadcrumbStyle>());
        auto bb_n = std::static_pointer_cast<RenderBreadcrumbBar>(bb_w->create_render_node());
        bb_n->layout(BoxConstraints::loose(Vec2{500.0f, 100.0f}));
        check(std::abs(bb_n->size().x - 240.0f) < 0.01f && std::abs(bb_n->size().y - 40.0f) < 0.01f,
              "BreadcrumbBar pluggable IBreadcrumbBarStyle layout");
    }

    // 2. TabView
    {
        struct CustomTabViewStyle final : public ITabViewStyle {
            TabViewStripLayout layout_strip(float width, const std::vector<TabViewItem>&,
                                            const TabViewStyleConfig&) const override {
                TabViewStripLayout s;
                s.strip_height = 46.0f;
                s.tab_rects.push_back(Rect::from_xywh(0.0f, 0.0f, width * 0.5f, 46.0f));
                return s;
            }
            void paint(PaintContext&, Vec2, const std::vector<TabViewItem>&, int, const TabViewStripLayout&,
                       const TabViewInteractiveState&, const TabViewStyleConfig&, RenderBox*,
                       const Theme&, StyleHost&) override {}
        };
        auto tv_w = WidgetPtr(TabView({TabViewItem("Tab 1")}).height(120.0f).style<CustomTabViewStyle>());
        auto tv_n = std::static_pointer_cast<RenderTabView>(tv_w->create_render_node());
        tv_n->layout(BoxConstraints::loose(Vec2{400.0f, 400.0f}));
        check(tv_n->style() != nullptr && std::abs(tv_n->size().y - 120.0f) < 0.01f,
              "TabView pluggable ITabViewStyle installed");
    }

    // 3. NavigationView
    {
        struct CustomNavStyle final : public INavigationViewStyle {
            void paint_content_area(PaintContext&, const NavigationViewPaintState&,
                                    const ResolvedNavigationViewStyle&, const Theme&) override {}
            void paint_left_pane(PaintContext&, const NavigationViewPaintState&,
                                 const ResolvedNavigationViewStyle&, const Theme&, StyleHost&) override {}
            void paint_top_nav(PaintContext&, const NavigationViewPaintState&,
                               const ResolvedNavigationViewStyle&, const Theme&, StyleHost&) override {}
        };
        auto nv_w = WidgetPtr(NavigationView({NavigationViewItem("home", "Home")}).style<CustomNavStyle>());
        auto nv_n = std::static_pointer_cast<RenderNavigationView>(nv_w->create_render_node());
        nv_n->layout(BoxConstraints::tight(Vec2{800.0f, 600.0f}));
        check(nv_n->style() != nullptr, "NavigationView pluggable INavigationViewStyle installed");
    }
}

void test_pluggable_menu_and_toolbar_styles() {
    std::cout << "[Unit] 菜单与工具栏类控件 (CommandBar / MenuBar / MenuFlyout) 可插拔样式..." << std::endl;

    // 1. CommandBar
    {
        struct CustomCommandBarStyle final : public ICommandBarStyle {
            CommandBarLayoutResult layout(const std::string&, const std::vector<CommandBarItem>&,
                                          const std::vector<CommandBarItem>&, const CommandBarStyleConfig&,
                                          const BoxConstraints& c) const override {
                CommandBarLayoutResult r;
                r.size = c.constrain(Vec2{300.0f, 48.0f});
                return r;
            }
            void paint(PaintContext&, Vec2, const std::string&, const std::vector<CommandBarItem>&,
                       const CommandBarLayoutResult&, const CommandBarInteractiveState&,
                       const CommandBarStyleConfig&, const Theme&) override {}
        };
        auto cb_w = WidgetPtr(CommandBar({CommandBarItem("New")}).style<CustomCommandBarStyle>());
        auto cb_n = std::static_pointer_cast<RenderCommandBar>(cb_w->create_render_node());
        cb_n->layout(BoxConstraints::loose(Vec2{500.0f, 100.0f}));
        check(std::abs(cb_n->size().x - 300.0f) < 0.01f && std::abs(cb_n->size().y - 48.0f) < 0.01f,
              "CommandBar pluggable ICommandBarStyle layout");
    }

    // 2. MenuBar
    {
        struct CustomMenuBarStyle final : public IMenuBarStyle {
            float bar_height() const noexcept override { return 38.0f; }
            MenuBarLayoutResult layout(const std::vector<MenuBarItem>&, const BoxConstraints& c) const override {
                MenuBarLayoutResult r;
                r.size = c.constrain(Vec2{320.0f, 38.0f});
                return r;
            }
            void paint(PaintContext&, Vec2, const std::vector<MenuBarItem>&, const std::vector<Rect>&,
                       const MenuBarInteractiveState&, const Theme&, StyleHost&) override {}
        };
        auto mb_w = WidgetPtr(MenuBar({MenuBarItem("File")}).style<CustomMenuBarStyle>());
        auto mb_n = std::static_pointer_cast<RenderMenuBar>(mb_w->create_render_node());
        mb_n->layout(BoxConstraints::loose(Vec2{500.0f, 100.0f}));
        check(std::abs(mb_n->size().x - 320.0f) < 0.01f && std::abs(mb_n->size().y - 38.0f) < 0.01f,
              "MenuBar pluggable IMenuBarStyle layout");
    }

    // 3. MenuFlyout (via StyleScopeGuard)
    {
        struct CustomMenuFlyoutStyle final : public IMenuFlyoutStyle {
            Vec2 measure_ideal_size(const std::vector<MenuFlyoutItem>&, bool,
                                    const std::vector<std::shared_ptr<RenderBox>>&,
                                    const std::vector<std::shared_ptr<RenderBox>>&) const override {
                return Vec2{210.0f, 96.0f};
            }
            MenuFlyoutLayoutResult layout(const std::vector<MenuFlyoutItem>&, bool,
                                          const std::vector<std::shared_ptr<RenderBox>>&,
                                          const std::vector<std::shared_ptr<RenderBox>>&) const override {
                MenuFlyoutLayoutResult r;
                r.size = Vec2{210.0f, 96.0f};
                return r;
            }
            void paint(PaintContext&, Vec2, const std::vector<MenuFlyoutItem>&, bool, const std::vector<Rect>&,
                       const std::vector<std::shared_ptr<RenderBox>>&, const std::vector<std::shared_ptr<RenderBox>>&,
                       const MenuFlyoutInteractiveState&, const Theme&, StyleHost&) override {}
        };
        StyleScopeGuard scope;
        scope.use<IMenuFlyoutStyle, CustomMenuFlyoutStyle>();
        RenderMenuFlyout mf({MenuFlyoutItem("Cut"), MenuFlyoutItem("Copy")}, nullptr);
        Vec2 sz = mf.compute_ideal_size();
        check(std::abs(sz.x - 210.0f) < 0.01f && std::abs(sz.y - 96.0f) < 0.01f,
              "MenuFlyout pluggable IMenuFlyoutStyle via StyleScopeGuard");
    }
}

void test_pluggable_status_and_feedback_styles() {
    std::cout << "[Unit] 状态与反馈类控件 (InfoBadge / InfoBar / ProgressBar / ProgressRing / Toast / Tooltip) 可插拔样式..." << std::endl;

    // 1. InfoBadge
    {
        struct CustomInfoBadgeStyle final : public IInfoBadgeStyle {
            Vec2 measure(const InfoBadgeData&, const BoxConstraints& c) const override {
                return c.constrain(Vec2{28.0f, 22.0f});
            }
            void paint(PaintContext&, Vec2, const InfoBadgeData&, const Theme&) override {}
        };
        auto w = WidgetPtr(InfoBadge(9).style<CustomInfoBadgeStyle>());
        auto n = std::static_pointer_cast<RenderInfoBadge>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{100.0f, 100.0f}));
        check(std::abs(n->size().x - 28.0f) < 0.01f && std::abs(n->size().y - 22.0f) < 0.01f,
              "InfoBadge pluggable IInfoBadgeStyle layout");
    }

    // 2. InfoBar
    {
        struct CustomInfoBarStyle final : public IInfoBarStyle {
            Vec2 measure(const InfoBarData&, const BoxConstraints& c) const noexcept override {
                return c.constrain(Vec2{360.0f, 56.0f});
            }
            void paint(PaintContext&, const Rect&, const InfoBarData&, const InfoBarInteractiveState&,
                       const Theme&, InfoBarHitRegions&) override {}
        };
        auto w = WidgetPtr(InfoBar("Alert").style<CustomInfoBarStyle>());
        auto n = std::static_pointer_cast<RenderInfoBar>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{500.0f, 100.0f}));
        check(std::abs(n->size().x - 360.0f) < 0.01f && std::abs(n->size().y - 56.0f) < 0.01f,
              "InfoBar pluggable IInfoBarStyle layout");
    }

    // 3. ProgressBar
    {
        struct CustomProgressBarStyle final : public IProgressBarStyle {
            std::unique_ptr<IProgressBarStyle> clone() const override {
                return std::make_unique<CustomProgressBarStyle>();
            }
            Vec2 measure(const ProgressBarData&, const ProgressBarInteractiveState&,
                         const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{240.0f, 16.0f});
            }
            void paint(PaintContext&, Vec2, const ProgressBarData&, const ProgressBarInteractiveState&,
                       const Theme&, StyleHost&) override {}
        };
        auto w = WidgetPtr(ProgressBar(0.6f).style<CustomProgressBarStyle>());
        auto n = std::static_pointer_cast<RenderProgressBar>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{400.0f, 100.0f}));
        check(std::abs(n->size().x - 240.0f) < 0.01f && std::abs(n->size().y - 16.0f) < 0.01f,
              "ProgressBar pluggable IProgressBarStyle layout");
    }

    // 4. ProgressRing
    {
        struct CustomProgressRingStyle final : public IProgressRingStyle {
            std::unique_ptr<IProgressRingStyle> clone() const override {
                return std::make_unique<CustomProgressRingStyle>();
            }
            Vec2 measure(const ProgressRingData&, const ProgressRingInteractiveState&,
                         const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{44.0f, 44.0f});
            }
            void paint(PaintContext&, Vec2, const ProgressRingData&, const ProgressRingInteractiveState&,
                       const Theme&, StyleHost&) override {}
        };
        auto w = WidgetPtr(ProgressRing(0.4f).style<CustomProgressRingStyle>());
        auto n = std::static_pointer_cast<RenderProgressRing>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{100.0f, 100.0f}));
        check(std::abs(n->size().x - 44.0f) < 0.01f && std::abs(n->size().y - 44.0f) < 0.01f,
              "ProgressRing pluggable IProgressRingStyle layout");
    }

    // 5. Toast (via StyleScopeGuard)
    {
        struct CustomToastStyle final : public IToastStyle {
            std::unique_ptr<IToastStyle> clone() const override {
                return std::make_unique<CustomToastStyle>();
            }
            Vec2 measure(const ToastDesc&, const Theme&) const override {
                return Vec2{310.0f, 64.0f};
            }
            ToastHitRegions compute_hit_regions(Vec2, const ToastDesc&, const Theme&) const override {
                return ToastHitRegions{};
            }
            void paint(PaintContext&, Vec2, const ToastDesc&, const ToastInteractiveState&,
                       const Theme&, StyleHost&, ToastHitRegions&) override {}
        };
        StyleScopeGuard scope;
        scope.use<IToastStyle, CustomToastStyle>();
        ToastDesc desc;
        desc.message = "Saved";
        RenderToast toast(desc, nullptr);
        Vec2 sz = toast.compute_size();
        check(std::abs(sz.x - 310.0f) < 0.01f && std::abs(sz.y - 64.0f) < 0.01f,
              "Toast pluggable IToastStyle via StyleScopeGuard");
    }

    // 6. Tooltip (via StyleScopeGuard & Tooltip::style<T>())
    {
        struct CustomTooltipStyle final : public ITooltipStyle {
            std::unique_ptr<ITooltipStyle> clone() const override {
                return std::make_unique<CustomTooltipStyle>();
            }
            Vec2 measure(const TooltipData&, const Theme&) const override {
                return Vec2{128.0f, 30.0f};
            }
            void paint(PaintContext&, Vec2, const TooltipData&, const TooltipInteractiveState&,
                       const Theme&, StyleHost&) override {}
        };
        {
            StyleScopeGuard scope;
            scope.use<ITooltipStyle, CustomTooltipStyle>();
            RenderTooltipPopup popup("Hello Tooltip");
            Vec2 sz = popup.compute_ideal_size();
            check(std::abs(sz.x - 128.0f) < 0.01f && std::abs(sz.y - 30.0f) < 0.01f,
                  "TooltipPopup pluggable ITooltipStyle via StyleScopeGuard");
        }
        auto tw = WidgetPtr(Tooltip("Tip", Button("Hover")).style<CustomTooltipStyle>());
        auto tn = std::static_pointer_cast<RenderTooltipArea>(tw->create_render_node());
        check(static_cast<bool>(tn->style_factory()), "TooltipArea installed custom style factory");
    }
}

void test_pluggable_text_and_input_styles() {
    std::cout << "[Unit] 文本与输入类控件 (Text / Label / TextBlock / TextBox / PasswordBox / TextArea / NumberBox / AutoSuggestBox) 可插拔样式..." << std::endl;

    // 1. Text
    {
        struct CustomTextStyle final : public ITextStyle {
            std::unique_ptr<ITextStyle> clone() const override { return std::make_unique<CustomTextStyle>(); }
            Vec2 layout(const TextData&, const BoxConstraints& c, const Theme&) override {
                return c.constrain(Vec2{111.0f, 20.0f});
            }
            void paint(PaintContext&, Vec2, const TextData&, const Theme&) override {}
        };
        auto w = WidgetPtr(Text("Hello").style<CustomTextStyle>());
        auto n = std::static_pointer_cast<RenderText>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(n->size().x - 111.0f) < 0.01f && std::abs(n->size().y - 20.0f) < 0.01f,
              "Text pluggable ITextStyle layout");
    }

    // 2. Label
    {
        struct CustomLabelStyle final : public ILabelStyle {
            std::unique_ptr<ILabelStyle> clone() const override { return std::make_unique<CustomLabelStyle>(); }
            Vec2 measure(const LabelData&, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{95.0f, 26.0f});
            }
            void paint(PaintContext&, Vec2, const LabelData&, const Theme&) override {}
        };
        auto w = WidgetPtr(Label("Tag").style<CustomLabelStyle>());
        auto n = std::static_pointer_cast<RenderLabel>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(n->size().x - 95.0f) < 0.01f && std::abs(n->size().y - 26.0f) < 0.01f,
              "Label pluggable ILabelStyle layout");
    }

    // 3. TextBlock
    {
        struct CustomTextBlockStyle final : public ITextBlockStyle {
            std::unique_ptr<ITextBlockStyle> clone() const override { return std::make_unique<CustomTextBlockStyle>(); }
            TextBlockLayoutResult layout(const TextBlockData&, const BoxConstraints& c, const Theme&) const override {
                TextBlockLayoutResult r;
                r.size = c.constrain(Vec2{180.0f, 40.0f});
                r.resolved_line_height = 20.0f;
                return r;
            }
            float line_start_x(Vec2, const TextBlockData&, float) const noexcept override { return 0.0f; }
            void paint(PaintContext&, Vec2, const TextBlockData&, const TextBlockSelectionState&,
                       const std::vector<TextBlockVisualLine>&, float, const Theme&) override {}
        };
        auto w = WidgetPtr(TextBlock("Paragraph").style<CustomTextBlockStyle>());
        auto n = std::static_pointer_cast<RenderTextBlock>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{300.0f, 100.0f}));
        check(std::abs(n->size().x - 180.0f) < 0.01f && std::abs(n->size().y - 40.0f) < 0.01f,
              "TextBlock pluggable ITextBlockStyle layout");
    }

    // 4. TextBox
    {
        struct CustomTextBoxStyle final : public ITextBoxStyle {
            std::unique_ptr<ITextBoxStyle> clone() const override { return std::make_unique<CustomTextBoxStyle>(); }
            Vec2 measure(const TextBoxData&, const TextBoxInteractiveState&, const ResolvedTextBoxStyle&,
                         float, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{220.0f, 36.0f});
            }
            void paint(PaintContext&, const Rect&, const TextBoxData&, const TextBoxInteractiveState&,
                       const ResolvedTextBoxStyle&, const TextBoxPaintState&, const Theme&, StyleHost&) override {}
        };
        auto w = WidgetPtr(TextBox("Edit").style<CustomTextBoxStyle>());
        auto n = std::static_pointer_cast<RenderTextBox>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{400.0f, 100.0f}));
        check(std::abs(n->size().x - 220.0f) < 0.01f && std::abs(n->size().y - 36.0f) < 0.01f,
              "TextBox pluggable ITextBoxStyle layout");
    }

    // 5. PasswordBox
    {
        struct CustomPasswordBoxStyle final : public IPasswordBoxStyle {
            std::unique_ptr<IPasswordBoxStyle> clone() const override { return std::make_unique<CustomPasswordBoxStyle>(); }
            PasswordBoxLayoutMetrics layout(const PasswordBoxData&, const BoxConstraints& c, const Theme&) const override {
                PasswordBoxLayoutMetrics m;
                m.size = c.constrain(Vec2{250.0f, 38.0f});
                m.header_height = 0.0f;
                m.input_height = 38.0f;
                return m;
            }
            void paint_header(PaintContext&, Vec2, const PasswordBoxData&, const PasswordBoxInteractiveState&, const Theme&) override {}
            void paint_reveal_button(PaintContext&, const Rect&, const PasswordBoxData&, const PasswordBoxInteractiveState&, const Theme&) override {}
        };
        auto w = WidgetPtr(PasswordBox("secret").style<CustomPasswordBoxStyle>());
        auto n = std::static_pointer_cast<RenderPasswordBox>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{400.0f, 100.0f}));
        check(std::abs(n->size().x - 250.0f) < 0.01f && std::abs(n->size().y - 38.0f) < 0.01f,
              "PasswordBox pluggable IPasswordBoxStyle layout");
    }

    // 6. TextArea
    {
        struct CustomTextAreaStyle final : public ITextAreaStyle {
            std::unique_ptr<ITextAreaStyle> clone() const override { return std::make_unique<CustomTextAreaStyle>(); }
            Vec2 measure(const TextAreaData&, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{300.0f, 140.0f});
            }
            void paint(PaintContext&, Vec2, const TextAreaData&, const TextAreaInteractiveState&,
                       const TextAreaPaintState&, const Theme&, StyleHost&) override {}
        };
        auto w = WidgetPtr(TextArea("Multi\nLine").style<CustomTextAreaStyle>());
        auto n = std::static_pointer_cast<RenderTextArea>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{500.0f, 300.0f}));
        check(std::abs(n->size().x - 300.0f) < 0.01f && std::abs(n->size().y - 140.0f) < 0.01f,
              "TextArea pluggable ITextAreaStyle layout");
    }

    // 7. NumberBox
    {
        struct CustomNumberBoxStyle final : public INumberBoxStyle {
            std::unique_ptr<INumberBoxStyle> clone() const override { return std::make_unique<CustomNumberBoxStyle>(); }
            NumberBoxLayoutMetrics layout(const NumberBoxData&, const BoxConstraints& c, const Theme&) const override {
                NumberBoxLayoutMetrics m;
                m.size = c.constrain(Vec2{200.0f, 36.0f});
                m.header_height = 0.0f;
                m.input_height = 36.0f;
                m.box_rect = Rect::from_xywh(0.0f, 0.0f, 200.0f, 36.0f);
                return m;
            }
            void paint_header(PaintContext&, Vec2, const NumberBoxData&, const NumberBoxInteractiveState&, const Theme&) override {}
            void paint_spin_buttons(PaintContext&, const NumberBoxLayoutMetrics&, const NumberBoxData&,
                                    const NumberBoxInteractiveState&, const Theme&) override {}
        };
        auto w = WidgetPtr(NumberBox(42.0).style<CustomNumberBoxStyle>());
        auto n = std::static_pointer_cast<RenderNumberBox>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{400.0f, 100.0f}));
        check(std::abs(n->size().x - 200.0f) < 0.01f && std::abs(n->size().y - 36.0f) < 0.01f,
              "NumberBox pluggable INumberBoxStyle layout");
    }

    // 8. AutoSuggestBox & Popup
    {
        struct CustomAutoSuggestBoxStyle final : public IAutoSuggestBoxStyle {
            std::unique_ptr<IAutoSuggestBoxStyle> clone() const override { return std::make_unique<CustomAutoSuggestBoxStyle>(); }
            AutoSuggestBoxLayoutMetrics layout(const AutoSuggestBoxData&, const BoxConstraints& c, const Theme&) const override {
                AutoSuggestBoxLayoutMetrics m;
                m.size = c.constrain(Vec2{290.0f, 36.0f});
                m.header_height = 0.0f;
                m.input_height = 36.0f;
                m.box_rect = Rect::from_xywh(0.0f, 0.0f, 290.0f, 36.0f);
                return m;
            }
            void paint_header(PaintContext&, Vec2, const AutoSuggestBoxData&, const AutoSuggestBoxInteractiveState&, const Theme&) override {}
            void paint_action_buttons(PaintContext&, const AutoSuggestBoxLayoutMetrics&, const AutoSuggestBoxData&,
                                      const AutoSuggestBoxInteractiveState&, const Theme&) override {}
            Vec2 measure_popup(const std::vector<std::string>&, float, const Theme&) const override {
                return Vec2{290.0f, 88.0f};
            }
            void paint_popup(PaintContext&, Vec2, const std::vector<std::string>&,
                             const AutoSuggestPopupState&, const Theme&, StyleHost&) override {}
        };
        auto w = WidgetPtr(AutoSuggestBox("A").items({"Alpha", "Beta"}).style<CustomAutoSuggestBoxStyle>());
        auto n = std::static_pointer_cast<RenderAutoSuggestBox>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{400.0f, 100.0f}));
        check(std::abs(n->size().x - 290.0f) < 0.01f && std::abs(n->size().y - 36.0f) < 0.01f,
              "AutoSuggestBox pluggable IAutoSuggestBoxStyle layout");

        StyleScopeGuard scope;
        scope.use<IAutoSuggestBoxStyle, CustomAutoSuggestBoxStyle>();
        RenderAutoSuggestPopup popup({"Alpha", "Beta"}, 260.0f, nullptr);
        Vec2 psz = popup.compute_ideal_size();
        check(std::abs(psz.x - 290.0f) < 0.01f && std::abs(psz.y - 88.0f) < 0.01f,
              "AutoSuggestPopup pluggable IAutoSuggestBoxStyle via StyleScopeGuard");
    }
}

void test_pluggable_media_and_remaining_styles() {
    std::cout << "[Test] Running Media & Remaining Pluggable Style Tests..." << std::endl;

    // 1. Pivot
    {
        struct CustomPivotStyle final : public IPivotStyle {
            std::unique_ptr<IPivotStyle> clone() const override { return std::make_unique<CustomPivotStyle>(); }
            PivotStripLayout layout_strip(const PivotData&, const BoxConstraints& c, const Theme&) const override {
                PivotStripLayout out;
                out.width = c.constrain_width(310.0f);
                out.strip_total_h = 46.0f;
                return out;
            }
            void paint_strip(PaintContext&, Vec2, const PivotData&, const PivotInteractiveState&,
                             const PivotStripLayout&, const Theme&, StyleHost&) override {}
        };
        auto w = WidgetPtr(Pivot({PivotItem{"Overview"}, PivotItem{"Specs"}}).style<CustomPivotStyle>());
        auto n = std::static_pointer_cast<RenderPivot>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{500.0f, 300.0f}));
        check(std::abs(n->size().x - 310.0f) < 0.01f && std::abs(n->size().y - 46.0f) < 0.01f,
              "Pivot pluggable IPivotStyle layout");
    }

    // 2. PersonPicture
    {
        struct CustomPersonPictureStyle final : public IPersonPictureStyle {
            std::unique_ptr<IPersonPictureStyle> clone() const override { return std::make_unique<CustomPersonPictureStyle>(); }
            Vec2 measure(const PersonPictureData&, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{64.0f, 64.0f});
            }
            void paint(PaintContext&, Vec2, const PersonPictureData&, const Theme&) override {}
        };
        auto w = WidgetPtr(PersonPicture("Ada Lovelace").style<CustomPersonPictureStyle>());
        auto n = std::static_pointer_cast<RenderPersonPicture>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{200.0f, 200.0f}));
        check(std::abs(n->size().x - 64.0f) < 0.01f && std::abs(n->size().y - 64.0f) < 0.01f,
              "PersonPicture pluggable IPersonPictureStyle layout");
    }

    // 3. Image
    {
        struct CustomImageStyle final : public IImageStyle {
            std::unique_ptr<IImageStyle> clone() const override { return std::make_unique<CustomImageStyle>(); }
            Vec2 measure(const ImageData&, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{180.0f, 120.0f});
            }
            void paint(PaintContext&, Vec2, const ImageData&, const Theme&) override {}
        };
        auto w = WidgetPtr(Image("placeholder.png").style<CustomImageStyle>());
        auto n = std::static_pointer_cast<RenderImage>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{400.0f, 400.0f}));
        check(std::abs(n->size().x - 180.0f) < 0.01f && std::abs(n->size().y - 120.0f) < 0.01f,
              "Image pluggable IImageStyle layout");
    }

    // 4. Svg
    {
        struct CustomSvgStyle final : public ISvgStyle {
            std::unique_ptr<ISvgStyle> clone() const override { return std::make_unique<CustomSvgStyle>(); }
            Vec2 measure(const SvgData&, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{72.0f, 72.0f});
            }
            void paint(PaintContext&, Vec2, const SvgData&, const Theme&) override {}
        };
        auto w = WidgetPtr(Svg("icon.svg").style<CustomSvgStyle>());
        auto n = std::static_pointer_cast<RenderSvg>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{200.0f, 200.0f}));
        check(std::abs(n->size().x - 72.0f) < 0.01f && std::abs(n->size().y - 72.0f) < 0.01f,
              "Svg pluggable ISvgStyle layout");
    }

    // 5. Chart
    {
        struct CustomChartStyle final : public IChartStyle {
            std::unique_ptr<IChartStyle> clone() const override { return std::make_unique<CustomChartStyle>(); }
            Vec2 measure(const ChartData&, const BoxConstraints& c, const Theme&) const override {
                return c.constrain(Vec2{360.0f, 210.0f});
            }
            void paint(PaintContext&, Vec2, const ChartData&, const ChartInteractiveState&,
                       const Theme&, StyleHost&) override {}
        };
        auto w = WidgetPtr(Chart(ChartType::Line).style<CustomChartStyle>());
        auto n = std::static_pointer_cast<RenderChart>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{600.0f, 400.0f}));
        check(std::abs(n->size().x - 360.0f) < 0.01f && std::abs(n->size().y - 210.0f) < 0.01f,
              "Chart pluggable IChartStyle layout");
    }

    // 6. Box
    {
        int painted_count = 0;
        struct CustomBoxStyle final : public IBoxStyle {
            int* counter{nullptr};
            explicit CustomBoxStyle(int* c) : counter(c) {}
            std::unique_ptr<IBoxStyle> clone() const override { return std::make_unique<CustomBoxStyle>(counter); }
            BoxPaintResult paint_background(PaintContext&, const Rect& base_rect, float r,
                                            const BoxData&, const BoxInteractiveState&,
                                            const Theme&, StyleHost&) override {
                if (counter) ++(*counter);
                return BoxPaintResult{base_rect, r, false, false};
            }
        };
        auto w = WidgetPtr(Box().size(120.0f, 80.0f).style(CustomBoxStyle(&painted_count)));
        auto n = std::static_pointer_cast<RenderDecoratedBox>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{300.0f, 300.0f}));
        PaintContext ctx;
        n->paint(ctx);
        check(painted_count == 1, "Box pluggable IBoxStyle paint_background invoked");
    }

    // 7. ScrollView
    {
        int overlay_count = 0;
        struct CustomScrollViewStyle final : public IScrollViewStyle {
            int* counter{nullptr};
            explicit CustomScrollViewStyle(int* c) : counter(c) {}
            std::unique_ptr<IScrollViewStyle> clone() const override { return std::make_unique<CustomScrollViewStyle>(counter); }
            void push_content_clip(PaintContext& ctx, const Rect& vp, const ScrollViewData&, const SmoothScrollPhysics&) const override {
                ctx.push_clip(vp, 0.0f);
            }
            void pop_content_clip(PaintContext& ctx) const override { ctx.pop_clip(); }
            void paint_overlay(PaintContext&, const Rect&, const ScrollViewData&, ScrollableController&,
                               const Theme&, StyleHost&) override {
                if (counter) ++(*counter);
            }
        };
        auto w = WidgetPtr(ScrollView(Box().size(100.0f, 400.0f)).size(100.0f, 150.0f).style(CustomScrollViewStyle(&overlay_count)));
        auto n = std::static_pointer_cast<RenderScrollView>(w->create_render_node());
        n->layout(BoxConstraints::loose(Vec2{300.0f, 300.0f}));
        PaintContext ctx;
        n->paint(ctx);
        check(overlay_count == 1, "ScrollView pluggable IScrollViewStyle paint_overlay invoked");
    }
}

void test_router_and_navigation_stack() {
    std::cout << "[Unit] Router 声明式路由、动态参数、历史栈与转场..." << std::endl;

    auto router = Router::create("/home");
    int built_pages = 0;
    std::string last_user_id;
    std::string last_tab_query;

    router->route("/home", [&](const RouteMatch&) -> WidgetPtr {
        ++built_pages;
        return Text("Home");
    }, "主页", "home", RouteTransition::Fade);

    router->route("/users/:id", [&](const RouteMatch& m) -> WidgetPtr {
        ++built_pages;
        last_user_id = m.param("id");
        last_tab_query = m.query_param("tab", "profile");
        return Text("User " + last_user_id);
    }, "用户详情", "users", RouteTransition::SlideHorizontal);

    router->route("/files/*", [&](const RouteMatch& m) -> WidgetPtr {
        ++built_pages;
        return Text("File " + m.param("*"));
    }, "文件浏览器", "files", RouteTransition::Fade);

    check(router->current_path() == "/home", "Router initial path is /home");
    check(router->current_nav_id_state.get() == "home", "Router initial nav_id synced");
    check(!router->can_go_back(), "Router initially cannot go back");

    // Push dynamic route with query params
    check(router->push("/users/42?tab=logs&sort=desc"), "Router push /users/42?tab=logs");
    check(router->current_match().matched, "Dynamic route matched");
    check(router->current_match().param("id") == "42", "Dynamic :id param extracted");
    check(router->current_match().query_param("tab") == "logs", "Query param tab extracted");
    check(router->current_match().query_param("sort") == "desc", "Query param sort extracted");
    check(router->can_go_back_state.get(), "can_go_back_state synced to true");
    check(!router->can_go_forward_state.get(), "can_go_forward_state is false");

    // Breadcrumbs & TabView items
    auto crumbs = router->build_breadcrumbs();
    check(crumbs.size() == 2 && crumbs[1].id() == "/users/42", "Router build_breadcrumbs builds path segments");
    auto tabs = router->build_tab_items({"/home", "/users/42"});
    check(tabs.size() == 2 && tabs[0].header() == "主页" && tabs[1].header() == "用户详情",
          "Router build_tab_items resolves route titles");

    // Wildcard route
    check(router->push("/files/docs/api/router.md"), "Router push wildcard route");
    check(router->current_match().param("*") == "docs/api/router.md", "Wildcard param captured");

    // Back / Forward / Truncate forward stack
    check(router->back(), "Router back() to /users/42");
    check(router->current_path() == "/users/42", "Router back path matches");
    check(router->can_go_forward(), "Router can_go_forward after back");
    check(router->forward(), "Router forward() to /files/...");
    check(router->current_path() == "/files/docs/api/router.md", "Router forward path matches");
    check(router->back(), "Router back() again");
    check(router->push("/home"), "Router push truncates forward stack");
    check(!router->can_go_forward(), "Forward stack truncated after push");

    // Replace does not grow history
    const size_t hist_before = router->history_size();
    check(router->replace("/users/99?tab=billing"), "Router replace()");
    check(router->history_size() == hist_before, "Router replace preserves history length");
    check(router->current_match().param("id") == "99", "Router replace updates param");

    // External hash change (Web URL bridge entry)
    router->handle_external_hash_change("/users/7?tab=security");
    check(router->current_match().param("id") == "7", "handle_external_hash_change navigates cleanly");

    // RouterView mount, layout, transition & paint
    WidgetPtr rv_w = RouterView(router).transition(RouteTransition::SlideHorizontal).transition_duration(0.15f);
    auto rv_node = std::static_pointer_cast<RenderRouterView>(rv_w->create_render_node());
    rv_node->layout(BoxConstraints::tight(Vec2{640.0f, 400.0f}));
    check(rv_node->current_page() != nullptr, "RouterView mounted initial page");
    check(last_user_id == "7" && last_tab_query == "security", "RouterView built matched page with params");

    router->push("/home");
    check(rv_node->is_transitioning(), "RouterView enters transition animation on route push");
    PaintContext ctx;
    rv_node->layout(BoxConstraints::tight(Vec2{640.0f, 400.0f}));
    rv_node->paint(ctx);
}

template <typename Stack, typename Source>
void check_collection_updates(Source& source) {
    int mapped = 0;
    auto builder = [](size_t index, const std::string& value) -> WidgetPtr {
        return Text(std::to_string(index) + ":" + value);
    };
    auto mapper = [&](const std::string& value) {
        ++mapped;
        return std::vector<std::string>{value};
    };
    WidgetPtr list = VirtualList().item_height(32.f).height(240.f).bind_items(source, builder);
    WidgetPtr grid = DataGrid().columns({DataGridColumn("Name").sortable(true)}).bind_rows(source, mapper);
    WidgetPtr parent = Stack{list, grid};
    source.push_back("B"); // Descriptions already exist, no render node yet.
    auto root = parent->create_render_node();
    auto l = std::static_pointer_cast<RenderVirtualList>(list->render_node());
    auto g = std::static_pointer_cast<RenderDataGrid>(grid->render_node());
    const auto snapshot = [&](const auto& rows, const char* label) {
        l->layout(BoxConstraints::tight(Vec2{320.f, 240.f}));
        std::vector<std::pair<float, std::string>> visible;
        for (auto* n = l->first_child(); n; n = n->next_sibling()) {
            auto* text = static_cast<RenderText*>(n->as_render_box());
            visible.emplace_back(text->offset().y, text->text());
        }
        std::sort(visible.begin(), visible.end());
        bool matches = visible.size() == rows.size() && l->item_count() == rows.size()
                    && g->rows().size() == rows.size();
        for (size_t i = 0; matches && i < rows.size(); ++i) {
            matches = visible[i].second == std::to_string(i) + ":" + rows[i]
                   && g->rows()[i] == std::vector<std::string>{rows[i]};
        }
        check(matches, label);
    };
    snapshot(source, "Collections read current source at creation");
    source.insert(0, "X");
    snapshot(source, "Prepend refreshes visible indices and content");
    source.erase(0);
    snapshot(source, "Erase refreshes visible indices and content");
    source.push_back("C");
    snapshot(source, "Append C");
    g->sort_by_column(0);
    const int before = mapped;
    list->update_render_node(l);
    grid->update_render_node(g);
    snapshot(source, "Child update keeps live data");
    source.push_back("D");
    snapshot(source, "Append D keeps C");
    parent->update_render_node(root);
    snapshot(source, "Parent update keeps live data");
    source.push_back("E");
    snapshot(source, "Append E after parent update");
    check(g->sorted_column() == 0 && mapped == before + 2, "Same description keeps sort and maps only added rows");

    WidgetPtr reversed = Stack{grid, list};
    reversed->update_render_node(root);
    check(root->first_child() == g.get() && root->last_child() == l.get(), "Stack moves retained children");
    source.set(1, "b");
    snapshot(source, "Reordered children remain subscribed");
    check(mapped == before + 3, "Move keeps one active subscription");

    auto flex = std::static_pointer_cast<RenderFlexBox>(root);
    flex->set_child_boxes({});
    const int detached = mapped;
    source.set(0, "a");
    check(mapped == detached, "Unmounted grid unsubscribes");
    flex->set_child_boxes({l, g});
    snapshot(source, "Remount catches missed same-size edits");
    const int remounted = mapped;
    source.push_back("F");
    snapshot(source, "Remount restores updates");
    check(mapped == remounted + 1, "Remount subscribes once");

    ListState<std::string> next{"Y"};
    WidgetPtr next_list = VirtualList().item_height(32.f).height(240.f).bind_items(next, builder);
    WidgetPtr next_grid = DataGrid().columns({DataGridColumn("Name")}).bind_rows(next, mapper);
    next_list->update_render_node(l);
    next_grid->update_render_node(g);
    source.push_back("old");
    next.push_back("Z");
    snapshot(next, "Source change ignores old events");
    WidgetPtr static_list = VirtualList(0);
    WidgetPtr static_grid = DataGrid();
    static_list->update_render_node(l);
    static_grid->update_render_node(g);
    next.push_back("old");
    check(l->item_count() == 0 && g->rows().empty(), "Static descriptions unsubscribe from old source");
}

void test_collection_binding_edges() {
    {
        ListState<int> values{1};
        WidgetPtr list = VirtualList().bind_items(values, [](size_t, int x) -> WidgetPtr {
            if (x == 1) return Text("one");
            return Button("two");
        });
        auto view = std::static_pointer_cast<RenderVirtualList>(list->create_render_node());
        view->layout(BoxConstraints::tight(Vec2{260.f, 100.f}));
        auto old = view->first_child()->as_render_box()->alive_token();
        {
            DeferredUnmountQueue::DispatchScope scope;
            values.set(0, 2);
            check(view->child_count() == 1 && !old.expired(), "Type replacement retains the old event target until dispatch ends");
        }
        check(old.expired(), "The old target is released after dispatch");
        auto current = view->first_child()->as_render_box()->alive_token();
        {
            DeferredUnmountQueue::DispatchScope scope;
            values.clear();
            check(!view->child_count() && !current.expired(), "Clearing a list keeps the detached event target alive during dispatch");
        }
        check(current.expired(), "A cleared list releases the target at the end of dispatch");
    }
    {
        ListState<int> values{-1, 1, 2, 3, 4, 5, 6};
        std::vector<size_t> calls;
        WidgetPtr sparse = VirtualList().item_height(32.f).overscan(0)
            .bind_items(values, [&](size_t i, int value) -> WidgetPtr {
                calls.push_back(i);
                if (value < 0) return nullptr;
                return Text(std::to_string(i));
            });
        auto view = std::static_pointer_cast<RenderVirtualList>(sparse->create_render_node());
        view->layout(BoxConstraints::tight(Vec2{260.f, 64.f}));
        calls.clear();
        values.set(1, 11);
        check(calls == std::vector<size_t>{1}, "Updating a row skips previously empty slots");
        calls.clear();
        values.push_back(7);
        check(calls.empty(), "Offscreen append does not rebuild visible empty slots");
        values.set(0, 0);
        check(view->rendered_item_count() == 3 && view->child_count() == 3, "An empty slot can become a real row");
        values.set(0, -1);
        values.erase(0);
        check(view->child_count() == 3 && view->rendered_item_count() == 3, "Erasing an empty slot exposes shifted rows");
    }
    ListState<int> items{1, 2};
    size_t last_click = 99;
    WidgetPtr list = VirtualList().bind_items(items, [&](size_t idx, int value) -> WidgetPtr {
        if (value < 0) return nullptr;
        if (value == 0) return Text("Zero");
        return Button("Select").on_click([&, idx] { last_click = idx; });
    });
    auto node = std::static_pointer_cast<RenderVirtualList>(list->create_render_node());
    node->layout(BoxConstraints::tight(Vec2{320.f, 160.f}));
    auto* button = node->first_child();
    items.insert(0, 0);
    check(button && node->first_child() && node->first_child()->next_sibling() == button, "Prepend retains the original button in order");
    if (button && node->first_child() && node->first_child()->next_sibling() == button) {
        static_cast<RenderButton*>(button)->trigger_activate();
        check(last_click == 1, "Shifted button invokes the current index");
    }
    items.erase(0);
    if (button && node->first_child() == button) static_cast<RenderButton*>(button)->trigger_activate();
    check(last_click == 0, "Erasing a preceding row refreshes the handler");
    items.set(0, 0);
    WidgetPtr text = Text("");
    check(node->first_child() && text->can_update(*node->first_child()->as_render_box()),
          "A changed item type replaces the former render node");
    items.set(0, -1);
    check(node->child_count() == 1 && node->rendered_item_count() == 1, "Null row removes the old control");
    items.set(0, 0);
    check(node->child_count() == 2 && text->can_update(*node->first_child()->as_render_box()),
          "An omitted row can become visible again in place");

    WidgetPtr expired_list, expired_grid;
    {
        ObservableList<int> local{3, 4};
        expired_list = VirtualList().bind_items(local, [](size_t, int) -> WidgetPtr { return Text("Gone"); });
        expired_grid = DataGrid().bind_rows(local, [](int) { return std::vector<std::string>{"Gone"}; });
    }
    auto l = std::static_pointer_cast<RenderVirtualList>(expired_list->create_render_node());
    auto g = std::static_pointer_cast<RenderDataGrid>(expired_grid->create_render_node());
    check(l->item_count() == 0 && g->row_count() == 0, "Expired borrowed lists are empty at creation");

    std::weak_ptr<ObservableList<int>> lifetime;
    {
        ListState<int> local{1};
        lifetime = local.shared();
        WidgetPtr grid = DataGrid().bind_rows(local, [](int x) { return std::vector<std::string>{std::to_string(x)}; });
        g = std::static_pointer_cast<RenderDataGrid>(grid->create_render_node());
    }
    if (auto owned = lifetime.lock()) owned->push_back(2);
    check(g->row_count() == 2, "A render node retains its managed source after the description expires");
    g.reset();
    check(lifetime.expired(), "Destroying the last node releases the managed source");
}

void test_grid_live_sorting() {
    using Row = std::vector<std::string>;
    ListState<Row> rows{{"10", "A"}, {"2", "B"}, {"2", "C"}, {}, {"", "E"}, {"1,000 MB", "F"}};
    const auto columns = std::vector<DataGridColumn>{
        DataGridColumn("Rank").numeric(true), DataGridColumn("Label")
    };
    WidgetPtr widget = DataGrid().columns(columns).bind_rows(rows, [](const Row& row) { return row; });
    auto g = std::static_pointer_cast<RenderDataGrid>(widget->create_render_node());
    const auto bounds = BoxConstraints::tight(Vec2{320.f, 140.f});
    g->layout(bounds);
    g->sort_by_column(0);
    const std::vector<size_t> ascending{1, 2, 0, 5, 3, 4};
    check(g->row_order() == ascending, "Numeric sort is stable for ties, empty and missing keys");
    // End jumps to a real scroll position without waiting for animated scroll_to().
    g->on_key_event(KeyDownEvent({}, LogicalKey::end));
    g->set_column_width(0, 153.f);
    const float offset = g->scroll_offset();
    const auto sorts = g->row_sort_count();
    rows.set(1, {"2", "changed"});
    rows.set(3, {"", "added"});
    widget->update_render_node(g);
    g->layout(bounds);
    check(sorts == 1 && g->row_sort_count() == sorts && g->row_order() == ascending,
          "Non-sort edits and missing-to-empty keys perform zero full sorts");
    check(g->rows()[1][1] == "changed", "The non-sort cell receives its new value");
    check(g->selected_row() == 4 && g->selected_count() == 1, "A bound update preserves selection");
    check(offset > 0.f && g->scroll_offset() == offset, "A bound update preserves a nonzero scroll offset");
    check(g->column_widths()[0] == 153.f, "A bound update preserves user column width");
    g->on_key_event(KeyDownEvent({}, LogicalKey::home));
    rows.set(1, {"20", "B"});
    check(g->row_sort_count() == sorts + 1 && g->row_order() == std::vector<size_t>{2, 0, 1, 5, 3, 4}
          && g->selected_row() == 1, "A changed key reorders once and keeps the selected source row");
    g->sort_by_column(0);
    check(g->row_order() == std::vector<size_t>{5, 1, 0, 2, 3, 4}, "Descending sort keeps invalid numbers last");
    WidgetPtr remap = DataGrid().columns(columns).bind_rows(rows, [](Row row) {
        row.push_back("new");
        return row;
    });
    remap->update_render_node(g);
    check(g->rows()[1].back() == "new" && g->selected_row() == 1 && g->sorted_column() == 0,
          "A new mapper on the same source refreshes cells without clearing selection");
    rows.insert(0, {"7", "X"});
    check(g->rows()[0].back() == "new" && g->selected_row() == 2 && g->selected_count() == 1,
          "New events reach only the current mapper and preserve the selected item");
    rows.erase(0);
    check(g->selected_row() == 1 && g->row_count() == 6, "Deleting the inserted row restores the selected index");
}

struct GridRecord {
    std::string id;
    int rank;
};

void click_grid_row(RenderDataGrid& grid, int visible, bool ctrl = false, bool shift = false) {
    PointerDownEvent down;
    down.button = PointerButton::Primary;
    down.modifiers.ctrl = ctrl;
    down.modifiers.shift = shift;
    down.local_position = Vec2{30.f, grid.header_height() + 1.f + (visible + .5f) * grid.row_height()};
    grid.on_pointer_down(down);
    PointerUpEvent up;
    up.button = PointerButton::Primary;
    up.local_position = down.local_position;
    grid.on_pointer_up(up);
}

template <typename Source>
void check_grid_selection_refresh(Source& rows) {
    const auto columns = std::vector<DataGridColumn>{DataGridColumn("Label"), DataGridColumn("Rank").numeric(true)};
    const auto cells = [](const GridRecord& r) {
        return std::vector<std::string>{"same", std::to_string(r.rank)};
    };
    std::vector<size_t> clicks;
    const auto key = [](const GridRecord& r) { return r.id; };
    rows.replace_all({{"a", 30}, {"b", 10}, {"c", 20}, {"d", 40}});
    WidgetPtr widget = DataGrid().columns(columns).bind_rows(rows, cells, key)
        .on_row_selected([&](size_t i) { clicks.push_back(i); });
    auto grid = std::static_pointer_cast<RenderDataGrid>(widget->create_render_node());
    grid->layout(BoxConstraints::tight(Vec2{320.f, 240.f}));
    grid->sort_by_column(1);
    click_grid_row(*grid, 2); // a anchors the range, c is primary.
    click_grid_row(*grid, 1, true);
    check(grid->selected_rows() == std::vector<size_t>{0, 2} && grid->selected_row() == 2,
          "Ctrl adds the second record by source index");
    rows.replace_all({{"c", 90}, {"d", 20}, {"b", 30}, {"a", 10}});
    check(grid->row_order() == std::vector<size_t>{3, 1, 2, 0} && grid->selected_rows() == std::vector<size_t>{0, 3}
          && grid->selected_count() == 2 && grid->selected_row() == 0,
          "A sorted reset follows both IDs and the primary across equal-sized replacement");
    check(clicks == std::vector<size_t>{0, 2}, "Refresh does not synthesize selection callbacks");
    click_grid_row(*grid, 1, false, true);
    check(grid->selected_rows() == std::vector<size_t>{1, 3} && grid->selected_row() == 1,
          "Shift follows the original anchor ID in the new visual order");
    rows.replace_all({{"b", 10}, {"a", 30}});
    check(grid->selected_rows() == std::vector<size_t>{1} && grid->selected_row() == 1,
          "Removing the primary promotes a surviving selection");
    grid->on_key_event(KeyDownEvent({}, LogicalKey::home));
    rows.replace_all({{"a", 10}, {"b", 30}});
    check(grid->selected_row() == 1 && grid->selected_count() == 1,
          "A single keyboard selection follows its ID, independent of display text");
    rows.replace_all({{"x", 10}, {"y", 30}});
    check(grid->selected_row() == -1 && !grid->selected_count(), "Equal cells and indices cannot identify a replacement");
    click_grid_row(*grid, 0);
    rows.replace_all({{"x", 10}, {"x", 20}});
    check(!grid->selected_count(), "Duplicate IDs in the new rows cannot be restored");
    click_grid_row(*grid, 0);
    rows.replace_all({{"x", 10}, {"", 20}});
    check(!grid->selected_count(), "Duplicate IDs in the old rows cannot be restored");
    click_grid_row(*grid, 1);
    rows.replace_all({{"", 10}, {"x", 20}});
    check(!grid->selected_count(), "An empty ID cannot be restored");
    click_grid_row(*grid, 1);
    grid->on_unmounted();
    rows.replace_all({{"x", 30}, {"z", 20}});
    grid->on_mounted();
    check(grid->selected_row() == 0 && grid->selected_count() == 1, "A remount catches up by ID");
    WidgetPtr remap = DataGrid().columns(columns).bind_rows(rows, [](const GridRecord& r) {
        return std::vector<std::string>{"changed", std::to_string(r.rank)};
    }, key);
    remap->update_render_node(grid);
    check(grid->selected_ids() == std::vector<std::string>{"x"} && grid->rows()[0][0] == "changed",
          "Same-source remapping preserves independent keys");
    click_grid_row(*grid, 1);
    Source other{{"x", 30}};
    WidgetPtr next = DataGrid().columns(columns).bind_rows(other, cells, key);
    next->update_render_node(grid);
    check(!grid->selected_count() && grid->selected_row() == -1, "Switching source drops even matching IDs");
    WidgetPtr opt_out = DataGrid().columns(columns).preserve_selection(false).bind_rows(other, cells, key);
    opt_out->update_render_node(grid);
    check(grid->select_row_by_id("x", false), "Select a unique flat row by ID");
    other.replace_all({{"x", 30}});
    check(!grid->selected_count(), "Preservation can be disabled explicitly");
    grid->select_row_by_id("x", false);
    other.clear();
    other.push_back({"x", 10});
    check(!grid->selected_count() && grid->select_row_by_id("x", false), "Clear forgets old selection and keeps key extraction");
    grid->reset_rows({{"x", "10"}});
    check(!grid->selected_count() && !grid->select_row_by_id("x", false), "Manual unkeyed reset drops old keys");
    WidgetPtr no_key = DataGrid().columns(columns).bind_rows(rows, cells);
    no_key->update_render_node(grid);
    click_grid_row(*grid, 0);
    rows.replace_all({{"x", 30}, {"z", 20}});
    check(!grid->selected_count() && grid->selected_row() == -1, "Unkeyed reset clears selection even at equal size");
}

void test_grid_controlled_selection() {
    using Ids = std::vector<std::string>;
    ListState<GridRecord> rows{{"a", 10}, {"b", 20}, {"c", 30}};
    State<Ids> selected{Ids{"", "b", "absent", "a", "b"}};
    int callbacks = 0, mapped = 0, extracted = 0;
    const auto key = [&](const GridRecord& r) { ++extracted; return r.id; };
    const auto cells = [&](const GridRecord& r) {
        ++mapped;
        return std::vector<std::string>{std::to_string(r.rank), "value"};
    };
    const auto make = [&](ListState<GridRecord> source, State<Ids> model, bool paged = false) -> WidgetPtr {
        return DataGrid().columns({DataGridColumn("Rank").numeric(true), DataGridColumn("Label")})
            .bind_selected_ids(model).keep_missing_selected_ids(paged)
            .bind_rows(source, cells, key).on_row_selected([&](size_t) { ++callbacks; });
    };
    WidgetPtr widget = make(rows, selected);
    auto grid = std::static_pointer_cast<RenderDataGrid>(widget->create_render_node());
    grid->layout(BoxConstraints::tight(Vec2{320.f, 240.f}));
    check(selected.get() == Ids{"a", "b"} && grid->selected_rows() == std::vector<size_t>{0, 1}
          && grid->selected_row() == 1 && !callbacks, "Binding filters invalid IDs and uses the last as primary");
    grid->sort_by_column(0);
    const auto version = selected.version();
    rows.replace_all({{"b", 50}, {"c", 10}, {"a", 30}});
    check(grid->selected_row() == 0 && grid->selected_ids() == Ids{"a", "b"} && !callbacks
          && selected.version() == version, "Reordering identical IDs does not echo into the model");
    selected.set({"c"});
    check(grid->selected_row() == 1 && !callbacks, "Programmatic selection is silent");
    click_grid_row(*grid, 2, true);
    check(selected.get() == Ids{"c", "b"} && grid->selected_row() == 0 && callbacks == 1,
          "Ctrl selection publishes the current IDs once");
    click_grid_row(*grid, 2, true);
    check(selected.get() == Ids{"c"} && grid->selected_row() == 1 && callbacks == 2,
          "Ctrl deselection never leaves an unselected primary");
    grid->on_key_event(KeyDownEvent({}, LogicalKey::end));
    check(selected.get() == Ids{"b"} && callbacks == 3, "Keyboard selection updates the bound IDs");
    const auto sorts = grid->row_sort_count();
    const int before = mapped;
    rows.set(0, {"b", 50});
    check(mapped == before + 1 && extracted == mapped && grid->row_sort_count() == sorts
          && grid->selected_row() == 0, "A same-key edit maps one item without re-sorting");
    rows.set(0, {"replacement", 50});
    check(selected.get().empty() && !grid->selected_count() && grid->row_sort_count() == sorts,
          "Changing identity at the same index drops selection without sorting unchanged cells");
    grid->select_row_by_id("a", false);
    rows.insert(0, {"x", 0});
    check(grid->selected_row() == 3 && selected.get() == Ids{"a"}, "Inserting before a keyed row tracks its new index");
    rows.insert(0, {"a", 0});
    check(!grid->select_row_by_id("a", false) && !grid->selected_count() && selected.get().empty(),
          "A new duplicate invalidates ambiguous selection and lookup");
    rows.erase(0);
    rows.replace_all({{"a", 30}, {"b", 20}});
    check(!grid->selected_count(), "A formerly ambiguous selection never reappears");
    rows[0].id = "b";
    rows.notify_item_changed(0);
    check(!grid->select_row_by_id("b", false), "An in-place key change can introduce ambiguity");
    rows.set(0, {"a", 30});
    check(grid->select_row_by_id("b", false) && grid->selected_row() == 1,
          "Resolving a duplicate restores the unique index without a full refresh");
    selected.set({"b", "a"});
    rows.replace_all({{"b", 20}});
    check(selected.get() == Ids{"b"} && grid->selected_row() == 0 && callbacks == 3,
          "Missing IDs are pruned on full refresh by default");

    WidgetPtr paged = make(rows, selected, true);
    paged->update_render_node(grid);
    rows.replace_all({});
    check(!grid->selected_count() && selected.get() == Ids{"b"}, "Explicit paging retains IDs across an empty page");
    rows.replace_all({{"a", 1}});
    click_grid_row(*grid, 0);
    check(selected.get() == Ids{"b", "a"} && grid->selected_ids() == Ids{"a"},
          "Visible selections combine with off-page IDs in the model");
    rows.replace_all({{"b", 1}});
    check(grid->selected_row() == 0 && selected.get() == Ids{"b", "a"}, "Returning to a page restores its selection");
    rows.erase(0);
    rows.push_back({"b", 1});
    check(!grid->selected_count() && selected.get() == Ids{"a"}, "Explicit deletion also prunes in paging mode");
    rows.push_back({"a", 2});
    check(grid->selected_row() == 1, "Inserting a missing selected ID restores its row");
    rows.replace_all({{"a", 1}, {"a", 2}});
    check(selected.get().empty() && !grid->selected_count(), "Duplicates never become off-page selections");
    selected.set({"off-page"});
    rows.clear();
    check(selected.get().empty(), "Explicit clear removes even hidden selections");

    rows.push_back({"a", 1});
    selected.set({"a"});
    grid->on_unmounted();
    rows.clear();
    rows.push_back({"a", 2});
    grid->on_mounted();
    check(!grid->selected_count() && selected.get().empty(), "Remount detects an explicit clear even after reusing an ID");

    rows.replace_all({{"a", 1}, {"b", 2}});
    selected.set({"a"});
    grid->on_unmounted();
    selected.set({"b"});
    rows.replace_all({{"b", 2}, {"a", 1}});
    check(grid->selected_ids() == Ids{"a"}, "Detached grid observes neither model nor source");
    grid->on_mounted();
    check(grid->selected_ids() == Ids{"b"} && grid->selected_row() == 0,
          "Remount reads the latest selection and row snapshot together");
    grid->set_sort_state(-1, DataGridSortDirection::None);
    click_grid_row(*grid, 0);
    click_grid_row(*grid, 1, true);
    grid->on_unmounted();
    rows.replace_all({{"a", 1}, {"c", 3}, {"b", 2}});
    grid->on_mounted();
    click_grid_row(*grid, 1, false, true);
    check(grid->selected_ids() == Ids{"b", "c"}, "Controlled remount retains the Shift anchor separately from the primary");
    ListState<GridRecord> other{{"b", 9}};
    WidgetPtr switched = make(other, selected, true);
    switched->update_render_node(grid);
    check(!grid->selected_count() && selected.get().empty(), "The same model does not leak selection across sources");
    State<Ids> next{Ids{"b"}};
    WidgetPtr rebound = make(other, next);
    rebound->update_render_node(grid);
    selected.set({"old"});
    check(grid->selected_ids() == Ids{"b"} && selected.get() == Ids{"old"}, "Only the new model is subscribed");
    other.push_back({"x", 7});
    grid->set_multi_select(false);
    next.set({"x", "b"});
    check(next.get() == Ids{"b"} && grid->selected_count() == 1 && grid->selected_row() == 0,
          "Single selection keeps only the model's primary ID");
    auto correction = next.subscribe([&](const Ids& ids) { if (ids == Ids{"x"}) next.set({"b"}); });
    grid->select_row_by_id("x", false);
    check(next.get() == Ids{"b"} && grid->selected_ids() == next.get(), "Synchronous selection correction wins");
    next.unsubscribe(correction);
    WidgetPtr disabled = DataGrid().bind_rows(other, cells, key).bind_selected_ids(next).preserve_selection(false);
    disabled->update_render_node(grid);
    other.replace_all({{"b", 1}});
    check(!grid->selected_count() && next.get().empty(), "Opting out clears both the model and the view on reset");
    next.set({"b"});
    grid->on_unmounted();
    other.replace_all({{"b", 1}});
    grid->on_mounted();
    check(!grid->selected_count() && next.get().empty(), "A missed reset also respects the opt-out");
}

void test_grid_selection_refresh() {
    ListState<GridRecord> managed;
    ObservableList<GridRecord> borrowed;
    check_grid_selection_refresh(managed);
    check_grid_selection_refresh(borrowed);
}

void test_collection_updates() {
    ListState<std::string> managed{"A"};
    ObservableList<std::string> borrowed{"A"};
    check_collection_updates<VStack>(managed);
    check_collection_updates<HStack>(borrowed);
}

void test_observable_list_virtual_list_and_data_grid() {
    std::cout << "[Unit] VirtualList & DataGrid 与 ObservableList<T> 局部 Diff 联动..." << std::endl;

    // 1. VirtualList + ListState<std::string>
    {
        ListState<std::string> items;
        for (int i = 0; i < 100; ++i) {
            items.push_back("Row " + std::to_string(i));
        }

        int build_calls = 0;
        WidgetPtr vl_w = VirtualList()
            .item_height(30.0f)
            .size(320.0f, 150.0f)
            .overscan(1)
            .bind_items(items, [&](size_t idx, const std::string& val) -> WidgetPtr {
                ++build_calls;
                return Text(std::to_string(idx) + ": " + val);
            });

        auto vl_node = std::static_pointer_cast<RenderVirtualList>(vl_w->create_render_node());
        vl_node->layout(BoxConstraints::tight(Vec2{320.0f, 150.0f}));
        check(vl_node->item_count() == 100, "VirtualList bound initial item_count == 100");
        check(vl_node->rendered_item_count() > 0 && vl_node->rendered_item_count() < 20,
              "VirtualList only materializes visible window + overscan");

        // Off-screen update should do ZERO rebuilds
        const int before_offscreen = build_calls;
        items.set(95, "Offscreen Updated");
        check(build_calls == before_offscreen, "VirtualList off-screen Updated triggers 0 row rebuilds");

        // On-screen update should rebuild ONLY 1 row
        const int before_onscreen = build_calls;
        items.set(1, "Visible Updated");
        check(build_calls == before_onscreen + 1, "VirtualList visible Updated triggers exactly 1 row rebuild");

        // Insert at head shifts existing pool cleanly
        items.insert(0, "Prepended");
        check(vl_node->item_count() == 101, "VirtualList Added increments item_count to 101");

        // Erase at head decrements count cleanly
        items.erase(0);
        check(vl_node->item_count() == 100, "VirtualList Removed decrements item_count back to 100");

        // Reset via replace_all
        items.replace_all({"Only A", "Only B"});
        check(vl_node->item_count() == 2 && vl_node->rendered_item_count() == 2,
              "VirtualList Reset updates count and pool to 2");

        // Unmount detaches subscription safely (no crash on further list mutations)
        vl_node->on_unmounted();
        vl_node.reset();
        items.push_back("After Unmount");
        check(items.size() == 3, "ObservableList mutation after VirtualList unmount is UAF-safe");
    }

    // 2. DataGrid + ListState<MetricRow> (preserving active sort)
    {
        struct MetricRow {
            std::string name;
            int score{0};
        };

        ListState<MetricRow> rows{
            {"Beta", 20},
            {"Alpha", 10}
        };

        WidgetPtr dg_w = DataGrid()
            .columns({
                DataGridColumn("Name").width(120.0f).sortable(true),
                DataGridColumn("Score").width(80.0f).sortable(true).numeric(true)
            })
            .size(260.0f, 200.0f)
            .bind_rows(rows, [](const MetricRow& r) {
                return std::vector<std::string>{r.name, std::to_string(r.score)};
            });

        auto dg_node = std::static_pointer_cast<RenderDataGrid>(dg_w->create_render_node());
        dg_node->layout(BoxConstraints::tight(Vec2{260.0f, 200.0f}));
        check(dg_node->row_count() == 2, "DataGrid bound initial row_count == 2");

        // Activate numeric ascending sort on Score column (col 1)
        dg_node->sort_by_column(1);
        check(dg_node->sorted_column() == 1 && dg_node->sort_direction() == DataGridSortDirection::Ascending,
              "DataGrid sort activated on column 1");

        // Push, update, erase, reset
        rows.push_back({"Gamma", 5});
        check(dg_node->row_count() == 3 && dg_node->sorted_column() == 1,
              "DataGrid insert_row increments count and preserves sort column");

        rows.set(0, {"Beta", 99});
        check(dg_node->row_count() == 3, "DataGrid update_row keeps row count");

        rows.erase(1);
        check(dg_node->row_count() == 2, "DataGrid erase_row decrements row count");

        rows.clear();
        check(dg_node->row_count() == 0, "DataGrid reset_rows clears all rows");

        dg_node->on_unmounted();
        dg_node.reset();
        rows.push_back({"Safe", 1});
        check(rows.size() == 1, "ObservableList mutation after DataGrid unmount is UAF-safe");
    }
}

void test_tree_data_grid_summary_header_and_heatmap() {
    std::cout << "[Unit] TreeDataGrid 双行汇总表头、热力图单元格与多列树形展开..." << std::endl;

    std::string expanded_id;
    bool expanded_flag = false;

    WidgetPtr w = TreeDataGrid()
        .columns({
            DataGridColumn("名称").width(220.0f).sortable(true),
            DataGridColumn("CPU").width(85.0f).sortable(true).numeric(true).summary("5%"),
            DataGridColumn("内存").width(110.0f).sortable(true).numeric(true).summary("66%")
        })
        .tree_rows({
            DataGridRow({"应用 (2)"})
                .is_group_header(true)
                .is_expanded(true)
                .children({
                    DataGridRow({"VS Code", "0.3%", "870.5 MB"})
                        .id("proc_vscode")
                        .cell_meta({{}, {.heat = 0.12f}, {.heat = 0.62f}}),
                    DataGridRow({"Antigravity (2)", "0%", "1,341.7 MB"})
                        .id("proc_agy")
                        .is_expanded(false)
                        .cell_meta({{}, {.heat = 0.05f}, {.heat = 0.85f}})
                        .children({
                            DataGridRow({"Antigravity", "0%", "85.7 MB"}).cell_meta({{}, {}, {.heat = 0.25f}}),
                            DataGridRow({"language_server.exe", "0%", "189.1 MB"}).cell_meta({{}, {}, {.heat = 0.45f}})
                        })
                })
        })
        .tabular_nums(true)
        .size(460.0f, 260.0f)
        .on_row_expanded([&](const std::string& id, bool open) {
            expanded_id = id;
            expanded_flag = open;
        });

    auto node = std::static_pointer_cast<RenderDataGrid>(w->create_render_node());
    node->layout(BoxConstraints::tight(Vec2{460.0f, 260.0f}));
    check(node->has_summary_header(), "TreeDataGrid detects two-row summary header");
    check(node->has_tree_rows(), "TreeDataGrid has tree rows");
    check(node->row_count() == 3, "Collapsed tree row_count == 3 (group + 2 parents)");

    // Expand parent row (index 2: Antigravity)
    check(node->toggle_row_expanded(2), "toggle_row_expanded(2) expands parent process");
    check(node->row_count() == 5, "Expanded tree row_count == 5 (group + 2 parents + 2 children)");
    check(expanded_id == "proc_agy" && expanded_flag, "on_row_expanded fired with id and true");

    // Sort by 内存 (column 2): first click asc, second click desc ("1,341.7 MB" > "870.5 MB")
    node->sort_by_column(2);
    node->sort_by_column(2);
    check(node->row_count() == 5, "Tree-preserving sort keeps all 5 visible rows intact");
    // Group header stays at row 0; Antigravity (1,341.7 MB) sorts above VS Code (870.5 MB)
    check(node->toggle_row_expanded(1), "After desc memory sort, Antigravity (1,341.7 MB) is at row 1 and collapses");
    check(node->row_count() == 3 && !expanded_flag, "Collapsed tree row_count returns to 3");

    // Live KPI summary update
    node->update_column_summary(2, "72%");
    PaintContext ctx;
    node->paint(ctx);
}

void test_tree_data_grid_group_collapse_and_header_customization() {
    std::cout << "[Unit] TreeDataGrid 分组行折叠/动画 + DataGrid/TreeView 行高与表头动态定制..." << std::endl;

    // 1. TreeDataGrid group header collapse & expand + animation + header customization
    {
        std::string toggled_id;
        bool toggled_open = true;
        WidgetPtr w = TreeDataGrid()
            .columns({
                DataGridColumn("名称").width(200.0f).icon(fluent_icons::kSearch).icon_tint(Color{0.4f, 0.7f, 1.0f, 1.0f}),
                DataGridColumn("CPU").width(80.0f).numeric(true),
                DataGridColumn("内存").width(100.0f).numeric(true)
            })
            .tree_rows({
                DataGridRow({"应用 (2)"})
                    .id("grp_apps")
                    .is_group_header(true)
                    .is_expanded(true)
                    .children({
                        DataGridRow({"App A", "1.0%", "120 MB"}).id("app_a"),
                        DataGridRow({"App B", "2.0%", "240 MB"}).id("app_b")
                    })
            })
            .row_height(40.0f)
            .header_height(46.0f)
            .header_background(Color{0.12f, 0.14f, 0.18f, 1.0f})
            .header_text_color(Color{0.92f, 0.94f, 1.0f, 1.0f})
            .header_font_size(14.0f)
            .header_font_weight(FontWeight::SemiBold)
            .header_font_family("Segoe UI")
            .size(420.0f, 240.0f)
            .on_row_expanded([&](const std::string& id, bool open) {
                toggled_id = id;
                toggled_open = open;
            });

        auto node = std::static_pointer_cast<RenderDataGrid>(w->create_render_node());
        node->layout(BoxConstraints::tight(Vec2{420.0f, 240.0f}));
        check(std::abs(node->row_height() - 40.0f) < 0.01f, "DataGrid custom row_height applied");
        check(std::abs(node->header_height() - 46.0f) < 0.01f, "DataGrid custom header_height applied");
        check(node->row_count() == 3, "Initial group + 2 children == 3");

        // Collapse group header
        check(node->toggle_row_expanded(0), "toggle_row_expanded(0) collapses group header");
        check(toggled_id == "grp_apps" && !toggled_open, "Group header collapse fires on_row_expanded(grp_apps, false)");
        check(node->row_count() == 1, "Collapsed group header leaves logical row_count == 1");

        // Paint during animation & re-expand
        PaintContext ctx;
        node->paint(ctx);
        check(node->toggle_row_expanded(0), "toggle_row_expanded(0) expands group header back");
        check(toggled_id == "grp_apps" && toggled_open, "Group header expand fires on_row_expanded(grp_apps, true)");
        check(node->row_count() == 3, "Re-expanded group header restores row_count == 3");
        node->paint(ctx);

        // Runtime header mutations
        check(node->set_column_title(0, "进程名称") && node->columns()[0].title() == "进程名称",
              "DataGrid set_column_title updates column title");
        check(node->set_column_icon(1, fluent_icons::kCalendar, Color{1.0f, 0.5f, 0.2f, 1.0f}) &&
                  !node->columns()[1].icon_svg().empty(),
              "DataGrid set_column_icon updates column icon");
        check(node->set_column_width(1, 110.0f) && std::abs(node->columns()[1].width() - 110.0f) < 0.01f,
              "DataGrid set_column_width updates width");
        check(node->set_column_visible(2, false), "DataGrid set_column_visible hides column 2");
        check(node->set_column_visible(1, false), "DataGrid set_column_visible hides column 1");
        check(!node->set_column_visible(0, false), "DataGrid refuses to hide the last visible column");
        check(node->set_column_visible(1, true) && node->set_column_visible(2, true),
              "DataGrid restores column visibility");
        node->insert_column(3, DataGridColumn("GPU", 90.0f).icon(fluent_icons::kEye));
        check(node->columns().size() == 4, "DataGrid insert_column adds 4th column");
        check(node->erase_column(3) && node->columns().size() == 3, "DataGrid erase_column removes 4th column");
        node->set_header_height(52.0f);
        node->set_row_height(36.0f);
        check(std::abs(node->header_height() - 52.0f) < 0.01f && std::abs(node->row_height() - 36.0f) < 0.01f,
              "DataGrid runtime set_header_height/set_row_height take effect");
        node->set_header_background(Color{0.2f, 0.22f, 0.28f, 1.0f});
        node->set_header_text_color(Color{1.0f, 1.0f, 1.0f, 1.0f});
        node->set_header_font_size(13.0f);
        node->set_header_font_weight(FontWeight::Bold);
        node->set_header_font_family("Consolas");
        node->paint(ctx);

        // Body right-click context menu builder & hit_body_col
        int ctx_vis_row = -1;
        int ctx_orig_row = -1;
        int ctx_col = -1;
        node->set_context_menu_builder([&](const DataGridContextMenuEvent& ev) -> std::vector<MenuFlyoutItem> {
            ctx_vis_row = ev.vis_row;
            ctx_orig_row = ev.orig_row;
            ctx_col = ev.col;
            return {MenuFlyoutItem("Copy Row")};
        });
        check(node->hit_body_col(Vec2{230.0f, 80.0f}) == 1, "DataGrid hit_body_col resolves second column");
        PointerEvent rclick(PointerEventKind::Down);
        rclick.button = PointerButton::Secondary;
        rclick.local_position = Vec2{230.0f, node->header_height() + 42.0f};
        rclick.position = PointF{230.0f, node->header_height() + 42.0f};
        if (node->on_pointer_down) node->on_pointer_down(rclick);
        // Without an active Window, MenuFlyout::show_at returns early before builder or after builder depending on win:
        // verify hit_body_col and set_context_menu_items compile cleanly
        node->set_context_menu_items({MenuFlyoutItem("Static Action")});
        (void)ctx_vis_row;
        (void)ctx_orig_row;
        (void)ctx_col;
    }

    // 2. TreeView / TreeListView custom row_height, header customization & runtime mutations
    {
        WidgetPtr tv = TreeView({
                TreeViewNode("root", "Root")
                    .is_expanded(true)
                    .sub_columns({"Folder", "12 KB"})
                    .children({
                        TreeViewNode("child", "Child").sub_columns({"File", "4 KB"})
                    })
            })
            .columns({
                TreeListColumn("Name", 180.0f).icon(fluent_icons::kSearch),
                TreeListColumn("Type", 100.0f),
                TreeListColumn("Size", 80.0f)
            })
            .row_height(38.0f)
            .header_height(44.0f)
            .header_background(Color{0.10f, 0.12f, 0.16f, 1.0f})
            .header_text_color(Color{0.9f, 0.95f, 1.0f, 1.0f})
            .header_font_size(13.5f)
            .header_font_weight(FontWeight::Bold)
            .header_font_family("Segoe UI")
            .size(380.0f, 220.0f);

        auto tv_node = std::static_pointer_cast<RenderTreeView>(tv->create_render_node());
        tv_node->layout(BoxConstraints::tight(Vec2{380.0f, 220.0f}));
        check(std::abs(tv_node->row_height() - 38.0f) < 0.01f, "TreeView custom row_height applied");
        check(std::abs(tv_node->header_height() - 44.0f) < 0.01f, "TreeView custom header_height applied");

        check(tv_node->set_column_title(0, "文件名") && tv_node->columns()[0].title() == "文件名",
              "TreeView set_column_title updates title");
        check(tv_node->set_column_icon(1, fluent_icons::kCalendar) && !tv_node->columns()[1].icon_svg().empty(),
              "TreeView set_column_icon updates icon");
        check(tv_node->set_column_width(1, 120.0f) && std::abs(tv_node->columns()[1].width() - 120.0f) < 0.01f,
              "TreeView set_column_width updates width");
        tv_node->insert_column(3, TreeListColumn("Modified", 90.0f));
        check(tv_node->columns().size() == 4, "TreeView insert_column adds column");
        check(tv_node->erase_column(3) && tv_node->columns().size() == 3, "TreeView erase_column removes column");
        tv_node->set_header_height(48.0f);
        tv_node->set_row_height(32.0f);
        check(std::abs(tv_node->header_height() - 48.0f) < 0.01f && std::abs(tv_node->row_height() - 32.0f) < 0.01f,
              "TreeView runtime set_header_height/set_row_height take effect");

        PaintContext ctx;
        tv_node->paint(ctx);
    }
}

void test_widget_audit_regressions() {
    std::cout << "[Unit] 全量控件审计回归测试 (Svg / ProgressRing / .bind / NumberBox / TextBlock / PersonPicture / Checkbox / NavigationView)..." << std::endl;

    // 1. Svg("icons/logo.svg") routes to src; Svg("M0 0 L10 10") routes to path
    {
        WidgetPtr w_file = Svg("icons/logo.svg");
        auto n_file = std::static_pointer_cast<RenderSvg>(w_file->create_render_node());
        check(n_file->data().src == "icons/logo.svg" && n_file->data().path.empty(),
              "Svg('icons/logo.svg') routes to src instead of path");

        WidgetPtr w_path = Svg("M0 0 L10 10 Z");
        auto n_path = std::static_pointer_cast<RenderSvg>(w_path->create_render_node());
        check(n_path->data().path == "M0 0 L10 10 Z" && n_path->data().src.empty(),
              "Svg('M0 0 L10 10 Z') routes to path");
    }

    // 2. ProgressRing().value(0.6f) exits indeterminate + .bind(&RenderProgressBar::set_value, state) compiles
    {
        State<float> prog{0.4f};
        WidgetPtr w_ring = ProgressRing().value(0.6f);
        auto n_ring = std::static_pointer_cast<RenderProgressRing>(w_ring->create_render_node());
        check(!n_ring->indeterminate() && std::abs(n_ring->value() - 0.6f) < 0.01f,
              "ProgressRing().value(0.6f) automatically disables indeterminate");

        WidgetPtr w_bar = ProgressBar().bind(&RenderProgressBar::set_value, prog);
        auto n_bar = std::static_pointer_cast<RenderProgressBar>(w_bar->create_render_node());
        check(std::abs(n_bar->value() - 0.4f) < 0.01f, "ProgressBar .bind(&RenderProgressBar::set_value, state) works");
        prog.set(0.85f);
        check(std::abs(n_bar->value() - 0.85f) < 0.01f, "ProgressBar .bind updates on State change");
    }

    // 3. TextBlock line_height multiplier (1.5f) does not collapse lines to 1.5px
    {
        WidgetPtr w_tb = TextBlock("Line 1\nLine 2").font_size(14.0f).line_height(1.5f);
        auto n_tb = std::static_pointer_cast<RenderTextBlock>(w_tb->create_render_node());
        n_tb->layout(BoxConstraints::loose(Vec2{200.0f, 200.0f}));
        check(n_tb->size().y >= 36.0f, "TextBlock line_height(1.5f) treats <=4.0 as multiplier, not 1.5px");
    }

    // 4. NumberBox fractional small_change auto-infers precision
    {
        WidgetPtr w_nb = NumberBox(1.0).small_change(0.25);
        auto n_nb = std::static_pointer_cast<RenderNumberBox>(w_nb->create_render_node());
        n_nb->set_numeric_value(1.25);
        check(std::abs(n_nb->value() - 1.25) < 1e-6, "NumberBox small_change(0.25) auto-infers precision=2");
    }

    // 5. PersonPicture non-ASCII initials extraction
    {
        check(RenderPersonPicture::extract_initials("\xC3\x89mile Dupont") == "\xC3\x89""D",
              "PersonPicture extracts initials for accented Latin first name");
        check(RenderPersonPicture::extract_initials("John \xC5\x81\xC3\xB3""d\xC5\xBA") == "J\xC5\x81",
              "PersonPicture extracts initials for non-ASCII surname");
    }

    // 6. Checkbox explicit .state() wins over .checked(true)
    {
        WidgetPtr w_cb = Checkbox("Tri").three_state(true).checked(true).state(CheckState::Indeterminate);
        auto n_cb = std::static_pointer_cast<RenderCheckbox>(w_cb->create_render_node());
        check(n_cb->state() == CheckState::Indeterminate, "Checkbox explicit .state(Indeterminate) wins over .checked(true)");
    }

    // 7. TreeViewNode & TabViewItem default id fallback to label/header
    {
        TreeViewNode tn("Documents");
        TabViewItem ti("Home");
        check(tn.id() == "Documents", "TreeViewNode(label) defaults id to label");
        check(ti.id() == "Home", "TabViewItem(header) defaults id to header");
    }

    // 8. NavigationView LeftCompact does not auto-open pane on mount
    {
        WidgetPtr w_nav = NavigationView()
            .pane_display_mode(NavigationPaneDisplayMode::LeftCompact)
            .menu_items({NavigationViewItem("home", "Home")});
        auto n_nav = std::static_pointer_cast<RenderNavigationView>(w_nav->create_render_node());
        check(!n_nav->is_pane_open(), "NavigationView LeftCompact starts closed instead of popping open");
    }
    {
        WidgetPtr nav = NavigationView({NavigationViewItem("home", "Home")})
            .pane_display_mode(NavigationPaneDisplayMode::Left)
            .is_search_box_visible(false)
            .is_settings_visible(false)
            .footer_items({NavigationViewItem("help", "Help")});
        auto node = std::static_pointer_cast<RenderNavigationView>(nav->create_render_node());
        node->layout(BoxConstraints::tight({800.0f, 360.0f}));
        bool footer = true;
        check(node->hit_test_sidebar_row({20, 60}, &footer) == 0 && !footer, "Sidebar main row");
        check(node->hit_test_sidebar_row({20, 332}, &footer) == 0 && footer, "Sidebar footer row");
        check(node->hit_test_sidebar_row({20, 180}, &footer) == -1 && !footer &&
              node->is_sidebar_blank_point({20, 180}), "Sidebar blank area clears footer flag");
        check(!node->is_sidebar_blank_point({20, 60}) && !node->is_sidebar_blank_point({780, 60}) &&
              node->hit_test_sidebar_row({780, 60}) == -1, "Rows and content are not blank sidebar");
        node->set_pane_display_mode(NavigationPaneDisplayMode::Top);
        check(node->hit_test_sidebar_row({20, 60}) == -1 && !node->is_sidebar_blank_point({20, 180}),
              "Top mode has no sidebar");
    }
}

void test_hyperlink_button_winui3() {
    std::cout << "[Unit] WinUI 3 HyperlinkButton 令牌、布局、指针/键盘激活与 URI 安全导航..." << std::endl;

    const Theme dark = Theme::dark();
    const Theme light = Theme::light();

    // 1. WinUI 3 Fluent 2 token parity (Dark & Light)
    {
        HyperlinkButtonStyleConfig cfg;
        HyperlinkButtonInteractiveState idle{};
        HyperlinkButtonInteractiveState hov{};
        hov.is_hovered = true;
        HyperlinkButtonInteractiveState prs{};
        prs.is_hovered = true;
        prs.is_pressed = true;
        HyperlinkButtonInteractiveState dis{};
        dis.is_disabled = true;

        auto d_idle = HyperlinkButtonStyleResolver::resolve(cfg, idle, dark);
        auto d_hov  = HyperlinkButtonStyleResolver::resolve(cfg, hov, dark);
        auto d_prs  = HyperlinkButtonStyleResolver::resolve(cfg, prs, dark);
        auto d_dis  = HyperlinkButtonStyleResolver::resolve(cfg, dis, dark);
        check(d_idle.background.a == 0.0f && d_idle.border_width == 0.0f, "WinUI 3 HyperlinkButton idle bg & border transparent");
        check(d_hov.background.a > 0.04f && d_prs.background.a > 0.02f, "WinUI 3 HyperlinkButton hover/pressed subtle pill fill");
        check(!d_idle.draw_underline && d_hov.draw_underline && d_prs.draw_underline, "WinUI 3 OnHover underline active on hover/press");
        check(d_idle.text != d_prs.text && d_dis.text.a < 0.5f, "WinUI 3 AccentTextFillColor transitions across idle/pressed/disabled");

        auto l_idle = HyperlinkButtonStyleResolver::resolve(cfg, idle, light);
        auto l_hov  = HyperlinkButtonStyleResolver::resolve(cfg, hov, light);
        check(l_idle.background.a == 0.0f && l_hov.background.a > 0.02f, "WinUI 3 Light HyperlinkButton subtle fill");
        check(l_idle.text != d_idle.text, "WinUI 3 Light vs Dark AccentTextFillColor");

        cfg.underline = HyperlinkUnderline::Always;
        check(HyperlinkButtonStyleResolver::resolve(cfg, idle, dark).draw_underline, "Underline Always draws at rest");
        cfg.underline = HyperlinkUnderline::Never;
        check(!HyperlinkButtonStyleResolver::resolve(cfg, hov, dark).draw_underline, "Underline Never suppressed on hover");
    }

    // 2. Semantic role, cursor shape, layout & activation (Click + NavigateUri + Visited + Keyboard)
    {
        int clicks = 0;
        std::string navigated;

        WidgetPtr w = HyperlinkButton("Microsoft Docs", "https://learn.microsoft.com/")
            .track_visited(true)
            .on_click([&]() { ++clicks; })
            .on_navigate([&](const std::string& uri) { navigated = uri; });

        auto node = std::static_pointer_cast<RenderHyperlinkButton>(w->create_render_node());
        check(node != nullptr, "HyperlinkButton render node created");
        check(node->cursor_shape == CursorShape::PointingHand, "HyperlinkButton uses PointingHand cursor");
        check(node->is_focusable && !node->is_focus_disabled(), "HyperlinkButton focusable when enabled");

        SemanticInfo sem;
        node->describe_semantics(sem);
        check(sem.role == A11yRole::Link, "HyperlinkButton reports A11yRole::Link");
        check(sem.name == "Microsoft Docs" && sem.value == "https://learn.microsoft.com/", "HyperlinkButton semantics name/value");

        node->layout(BoxConstraints::loose(Vec2{400.0f, 100.0f}), false);
        check(node->size().x > 40.0f && node->size().y >= 32.0f, "HyperlinkButton layout size valid");

        // Zero-size & text_wrap constraints
        node->set_text_wrap(true);
        node->layout(BoxConstraints::loose(Vec2{70.0f, 200.0f}), false);
        check(node->size().x <= 70.0f && node->size().y >= 32.0f, "HyperlinkButton text_wrap constrains width cleanly");

        // Keyboard Enter triggers on_click, on_navigate, and visited state
        KeyEvent enter_ev{};
        enter_ev.type = PlatformEventType::KeyDown;
        enter_ev.logical_key = LogicalKey::enter;
        auto res = node->handle_input_message(InputMessage::make_keyboard(&enter_ev));
        check(res == InputMessageResult::Handled, "HyperlinkButton handles Enter key");
        check(clicks == 1 && navigated == "https://learn.microsoft.com/", "Enter triggers on_click and on_navigate");
        check(node->visited(), "track_visited marks link visited after activation");

        // Disabled blocks activation and switches cursor
        node->set_disabled(true);
        check(node->cursor_shape == CursorShape::Forbidden && node->is_focus_disabled(), "Disabled switches cursor and focus");
        res = node->handle_input_message(InputMessage::make_keyboard(&enter_ev));
        check(res == InputMessageResult::Ignored && clicks == 1, "Disabled ignores activation");
    }

    // 3. URI scheme validation
    {
        check(RenderHyperlinkButton::is_safe_system_uri("https://example.com"), "Allows https");
        check(RenderHyperlinkButton::is_safe_system_uri("http://example.com"), "Allows http");
        check(RenderHyperlinkButton::is_safe_system_uri("mailto:user@example.com"), "Allows mailto");
        check(RenderHyperlinkButton::is_safe_system_uri("ms-settings:privacy"), "Allows ms-settings");
        check(!RenderHyperlinkButton::is_safe_system_uri("javascript:alert(1)"), "Rejects javascript scheme");
        check(!RenderHyperlinkButton::is_safe_system_uri("cmd://calc"), "Rejects unsafe scheme");
    }
}

void test_chart_dashed_and_datagrid_state() {
    std::cout << "[Test] Running Chart Dashed & DataGrid Sort/Width API Tests..." << std::endl;

    ChartSeries solid_s("Reads", {10.0f, 30.0f, 20.0f});
    ChartSeries dashed_s = ChartSeries("Writes", {5.0f, 15.0f, 25.0f})
                               .dashed(true)
                               .dash_length(7.0f)
                               .dash_gap(4.0f);
    check(!solid_s.dashed() && dashed_s.dashed(), "ChartSeries dashed flag");
    check(std::abs(dashed_s.dash_length() - 7.0f) < 0.01f &&
              std::abs(dashed_s.dash_gap() - 4.0f) < 0.01f,
          "ChartSeries dash_length and dash_gap getters");

    auto chart = WidgetPtr(Chart(ChartType::Waveform)
                               .title("Disk Transfer")
                               .show_legend(true)
                               .series({solid_s, dashed_s}));
    auto rch = std::static_pointer_cast<RenderChart>(chart->create_render_node());
    rch->layout(BoxConstraints::loose(Vec2{360.0f, 200.0f}), false);
    check(rch->size().x > 0.0f && rch->size().y > 0.0f, "Chart dashed layout valid");

    auto dg = WidgetPtr(DataGrid()
                            .columns({
                                DataGridColumn("Name").width(180.0f).sortable(true),
                                DataGridColumn("PID").width(80.0f).sortable(true).numeric(true),
                            })
                            .tree_rows({
                                DataGridRow({"a.exe", "100"}),
                                DataGridRow({"b.exe", "20"}),
                            }));
    auto rdg = std::static_pointer_cast<RenderDataGrid>(dg->create_render_node());
    rdg->layout(BoxConstraints::loose(Vec2{400.0f, 200.0f}), false);
    check(rdg->column_widths().size() == 2 && std::abs(rdg->column_widths()[0] - 180.0f) < 1.0f,
          "RenderDataGrid::column_widths exposes configured widths");
    rdg->set_sort_state(1, DataGridSortDirection::Descending);
    check(rdg->sorted_column() == 1 && rdg->sort_direction() == DataGridSortDirection::Descending,
          "RenderDataGrid::set_sort_state updates sort column and direction");
}

} // namespace

int main() {
    configure_test_environment();
    std::cout << "==================================================" << std::endl;
    std::cout << "      KTUI 控件级无头单元测试套件 (Widgets Unit)      " << std::endl;
    std::cout << "==================================================" << std::endl;

    test_style_resolvers_dark_and_light();
    test_zero_size_and_empty_collection_invariants();
    test_data_grid_sorting_and_selection_bounds();
    test_state_handle_lifecycle_safety();
    test_reactive_derived_computed();
    test_reconciler_keyed_in_place_fast_path();
    test_frame_telemetry_ring_buffer();
    test_uax14_word_wrap_and_kinsoku();
    test_deferred_unmount_and_repaint_boundary();
    test_transform_and_opacity_scopes();
    test_text_block_selection_and_zstack_alignment();
    test_media_widgets_property_bindings();
    test_nav_scroll_click_progress_ring_sdf_and_state_binding();
    test_pluggable_button_style_and_events();
    test_pluggable_collection_and_dialog_styles();
    test_pluggable_layout_widget_styles();
    test_pluggable_navigation_widget_styles();
    test_pluggable_menu_and_toolbar_styles();
    test_pluggable_status_and_feedback_styles();
    test_pluggable_text_and_input_styles();
    test_pluggable_media_and_remaining_styles();
    test_router_and_navigation_stack();
    test_observable_list_virtual_list_and_data_grid();
    test_collection_updates();
    test_collection_binding_edges();
    test_grid_live_sorting();
    test_grid_selection_refresh();
    test_grid_controlled_selection();
    test_review_form_cases();
    test_container_dispatch();
    test_review_radio_cases();
    test_tree_data_grid_summary_header_and_heatmap();
    test_tree_data_grid_group_collapse_and_header_customization();
    test_widget_audit_regressions();
    test_hyperlink_button_winui3();
    test_chart_dashed_and_datagrid_state();

    if (g_failed > 0) {
        std::cerr << "FAILED: " << g_failed << " assertion(s) failed." << std::endl;
        return 1;
    }
    std::cout << "ALL WIDGET UNIT TESTS PASSED!" << std::endl;
    return 0;
}
