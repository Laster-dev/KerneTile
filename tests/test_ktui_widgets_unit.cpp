#include "test_common.hpp"
#include <ktui/ktui.hpp>
#include <ktui/tree/reconciliation.hpp>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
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

void test_style_resolvers_dark_and_light() {
    std::cout << "[Unit] 样式解析器 Dark/Light 双主题一致性..." << std::endl;
    const Theme dark = Theme::dark();
    const Theme light = Theme::light();

    // ButtonStyleResolver
    {
        ButtonData bd;
        bd.variant = ButtonVariant::Accent;
        ButtonInteractiveState idle{};
        ButtonInteractiveState hovered{};
        hovered.is_hovered = true;
        auto s_dark = ButtonStyleResolver::resolve(bd, idle, dark);
        auto s_dark_hov = ButtonStyleResolver::resolve(bd, hovered, dark);
        auto s_light = ButtonStyleResolver::resolve(bd, idle, light);
        check(s_dark.height > 0.0f && s_light.height > 0.0f, "Button resolved height > 0");
        check(s_dark.background.a > 0.0f && s_light.background.a > 0.0f, "Accent button visible bg");
        check(s_dark.background != s_dark_hov.background, "Button hover changes background");
    }

    // ComboBoxStyleResolver
    {
        ComboBoxData cd;
        ComboBoxInteractiveState st{};
        auto s_dark = ComboBoxStyleResolver::resolve(cd, st, dark);
        auto s_light = ComboBoxStyleResolver::resolve(cd, st, light);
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

    verify_layout(Button{ .text = "ZeroBtn" }, "Button zero/loose layout");
    verify_layout(Text{ .text = "Line 1\nLine 2\n中文多行边界测试" }, "Text multiline layout");
    verify_layout(ComboBox{ .items = {}, .selected_index = -1 }, "ComboBox empty items layout");
    verify_layout(DataGrid{ .columns = {}, .rows = {} }, "DataGrid empty layout");
    verify_layout(TreeView{ .nodes = {} }, "TreeView empty layout");
    verify_layout(VirtualList{ .item_count = 0 }, "VirtualList empty layout");
    verify_layout(TabView{ .tabs = {} }, "TabView empty layout");
    verify_layout(NavigationView{ .menu_items = {} }, "NavigationView empty layout");
}

void test_data_grid_sorting_and_selection_bounds() {
    std::cout << "[Unit] DataGrid 排序与选区边界..." << std::endl;
    WidgetPtr w = DataGrid {
        .columns = {
            DataGridColumn{ .title = "Name", .width = 120.0f, .sortable = true },
            DataGridColumn{ .title = "Score", .width = 80.0f, .sortable = true }
        },
        .rows = {
            {"Charlie", "30"},
            {"Alice", "90"},
            {"Bob", "60"}
        },
        .width = 240.0f,
        .height = 180.0f
    };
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
        w = Text { .text = "" }.bind(&RenderText::set_text, local_state);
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
    WidgetPtr text_w = Text{ .text = "" }.bind(&RenderText::set_text, full);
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
    std::vector<Spec> specs{{"a", 1}, {"b", 2}, {"c", 3}};
    int created = 0, updated = 0;

    Reconciler::sync_owned_children_keyed(
        &parent, storage, keys, specs,
        [](const Spec& s) { return s.key; },
        [&](const Spec&) { ++created; return make_render_node<RenderDecoratedBox>(); },
        [&](RenderBox*, const Spec&) { ++updated; }
    );
    check(created == 3 && updated == 0 && storage.size() == 3, "Initial keyed sync creates 3 nodes");
    RenderBox* orig_b = storage[1].get();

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

    if (g_failed > 0) {
        std::cerr << "FAILED: " << g_failed << " assertion(s) failed." << std::endl;
        return 1;
    }
    std::cout << "ALL WIDGET UNIT TESTS PASSED!" << std::endl;
    return 0;
}
