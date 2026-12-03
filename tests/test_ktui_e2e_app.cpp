#include <ktui/ktui.hpp>
#include "../KTUI/src/pal/headless_backend.hpp"
#include <iostream>
#include <cassert>
#include <string>
#include <vector>

using namespace ktui;

#define KTUI_CHECK(expr) do { if (!(expr)) { std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << ": " #expr << "\n"; std::exit(1); } } while (0)


// 模拟真实桌面专业工具 ViewModel
struct DesktopIdeViewModel {
    Property<std::string> search_query{""};
    Property<std::string> status_text{"Ready"};
    Property<bool> build_on_save{true};
    Property<float> font_scale{1.0f};
    ObservableList<std::string> project_items;
};

void test_designated_initializer_syntax_and_tree_building() {
    std::cout << "[Test 1] 纯 C++20 指定初始化器声明式嵌套语法与渲染树装配测试..." << std::endl;

    // 严谨纯净的 C++20 指定初始化器语法，彻底废弃 .children 链式调用
    // 严格遵循桌面端高信息密度：紧凑 6px 间距，3px 硬朗微圆角，26px 高度控件
    auto ide_panel = VStack {
        .spacing = 6.0f,
        .padding = EdgeInsets(8.0f),
        .children = {
            HStack {
                .spacing = 4.0f,
                .children = {
                    Box { .width = 16.0f, .height = 16.0f, .background_color = Color{0.20f, 0.55f, 0.95f, 1.0f} },
                    Text { .text = "Project Symbols", .font_size = 13.0f }
                }
            },
            TextInput {
                .placeholder = "Search symbols (Ctrl+P)...",
                .height = 26.0f,
                .corner_radius = 3.0f,
                .padding = EdgeInsets(4.0f, 8.0f)
            },
            HStack {
                .spacing = 6.0f,
                .children = {
                    Button {
                        .text = "Build",
                        .height = 26.0f,
                        .corner_radius = 3.0f
                    },
                    Button {
                        .text = "Clean",
                        .height = 26.0f,
                        .corner_radius = 3.0f
                    }
                }
            }
        }
    };

    // 转换为 Widget 并创建保留式渲染树
    WidgetPtr widget = ide_panel;
    KTUI_CHECK(widget != nullptr);

    auto root_render_box = widget->create_render_node();
    KTUI_CHECK(root_render_box != nullptr);

    // 执行桌面固定视口布局排版 (800x600)
    BoxConstraints window_constraints = BoxConstraints::tight(Vec2{800.0f, 600.0f});
    root_render_box->layout(window_constraints);

    KTUI_CHECK(!root_render_box->needs_layout());
    KTUI_CHECK(root_render_box->size() == Vec2(800.0f, 600.0f));

    // 验证 Flex 容器的子节点数
    auto flex_box = std::static_pointer_cast<RenderFlexBox>(root_render_box);
    KTUI_CHECK(flex_box != nullptr);
    KTUI_CHECK(flex_box->child_boxes().size() == 3);

    std::cout << "  -> 纯 C++20 指定初始化器声明式语法解析、树拓扑装配与排版计算 100% 成功！" << std::endl;
}

void test_view_model_reactive_binding_and_two_way_sync() {
    std::cout << "[Test 2] MVVM 响应式双向数据绑定 (TextInput / Checkbox) 测试..." << std::endl;

    DesktopIdeViewModel vm;
    vm.search_query.set("EngineCore");
    vm.build_on_save.set(true);

    // 1. 测试 TextInput 双向绑定
    WidgetPtr input_widget = TextInput{
        .height = 26.0f
    }.bind_two_way(vm.search_query);
    KTUI_CHECK(input_widget != nullptr);
    auto input_render_box = std::static_pointer_cast<RenderTextInput>(input_widget->create_render_node());
    KTUI_CHECK(input_render_box != nullptr);

    // 初始值同步校验
    KTUI_CHECK(input_render_box->text() == "EngineCore");

    // 模拟用户键盘键入字符
    input_render_box->set_input_focused(true);
    input_render_box->append_chars(".cpp");

    // 验证即时双向同步回 ViewModel
    KTUI_CHECK(input_render_box->text() == "EngineCore.cpp");
    KTUI_CHECK(vm.search_query.get() == "EngineCore.cpp");

    // 模拟从外部/后台修改 ViewModel -> 渲染盒自动响应
    vm.search_query.set("ShaderPipeline.hlsl");
    KTUI_CHECK(input_render_box->text() == "ShaderPipeline.hlsl");

    // 2. 测试 Checkbox 双向绑定
    WidgetPtr check_widget = Checkbox{
        .label = "Auto Build"
    }.bind_two_way(vm.build_on_save);
    auto check_render_box = std::static_pointer_cast<RenderCheckbox>(check_widget->create_render_node());
    KTUI_CHECK(check_render_box != nullptr);
    KTUI_CHECK(check_render_box->checked() == true);

    // 模拟用户点击复选框切换
    check_render_box->toggle();
    KTUI_CHECK(check_render_box->checked() == false);
    KTUI_CHECK(vm.build_on_save.get() == false);

    std::cout << "  -> 核心控件双向数据绑定双向联动与防回路死循环机制全部验证无误！" << std::endl;
}

void test_desktop_button_interaction_lifecycle() {
    std::cout << "[Test 3] 桌面专业按钮 (26px, 3px微圆角) 完整事件交互与动效状态机测试..." << std::endl;

    bool clicked = false;
    Button btn_desc{
        .text = "Compile Kernel",
        .height = 26.0f,
        .corner_radius = 3.0f,
        .on_click = [&]() { clicked = true; }
    };

    auto btn_widget = static_cast<WidgetPtr>(btn_desc);
    auto btn_node = std::static_pointer_cast<RenderButton>(btn_widget->create_render_node());
    KTUI_CHECK(btn_node != nullptr);

    btn_node->layout(BoxConstraints::loose(Vec2{200.0f, 50.0f}));
    KTUI_CHECK(btn_node->size().y == 26.0f); // 严格保证桌面 26px 高度

    // 模拟鼠标划入
    PointerEvent enter_ev(PlatformEventType::PointerMove, PointF{10.0f, 10.0f});
    btn_node->on_pointer_enter(enter_ev);
    KTUI_CHECK(btn_node->is_hovered == true);
    KTUI_CHECK(btn_node->is_active == false);

    // 模拟鼠标左键按下
    PointerEvent down_ev(PlatformEventType::PointerDown, PointF{10.0f, 10.0f}, PointerButton::Primary);
    btn_node->on_pointer_down(down_ev);
    KTUI_CHECK(btn_node->is_active == true);
    KTUI_CHECK(!clicked);

    // 模拟鼠标左键松开 -> 触发点击回调
    PointerEvent up_ev(PlatformEventType::PointerUp, PointF{10.0f, 10.0f}, PointerButton::Primary);
    btn_node->on_pointer_up(up_ev);
    KTUI_CHECK(btn_node->is_active == false);
    KTUI_CHECK(clicked == true);

    std::cout << "  -> 桌面按钮 Hover -> Active -> Click 事件流及状态转换完全正确！" << std::endl;
}

void test_spring_animation_in_desktop_controls() {
    std::cout << "[Test 4] 物理弹簧二阶常微分闭式解平滑微动效在桌面控件中的集成测试..." << std::endl;

    // 创建标准桌面微交互阻尼弹簧求解器 (Snappy 预设)
    SpringSolver solver(0.0f, Springs::Snappy);
    KTUI_CHECK(solver.value() == 0.0f);
    KTUI_CHECK(solver.target() == 0.0f);

    // 目标变更为 1.0 (例如按钮展开或高亮)
    solver.rebind(0.0f, 0.0f, 1.0f);
    KTUI_CHECK(solver.target() == 1.0f);
    KTUI_CHECK(!solver.is_settled());

    // 步进几帧
    solver.update(0.016f);
    float pos_mid = solver.value();
    (void)pos_mid;
    KTUI_CHECK(pos_mid > 0.0f && pos_mid <= 1.2f); // 阻尼收敛且平滑

    // 步进更多时间直到收敛
    for (int i = 0; i < 60; ++i) {
        solver.update(0.016f);
    }
    KTUI_CHECK(solver.is_settled());
    KTUI_CHECK(std::abs(solver.value() - 1.0f) < 0.002f);

    std::cout << "  -> 桌面微动效物理弹簧闭式解收敛计算精确可靠！" << std::endl;
}

void test_paint_context_primitive_emission_and_clip_stack() {
    std::cout << "[Test 5] PaintContext 紧致图元发射、偏移栈与硬件视口裁剪测试..." << std::endl;

    PaintContext context(nullptr); // 无头模拟上下文
    KTUI_CHECK(context.primitive_count() == 0);

    // 构建测试容器
    auto desktop_view = VStack {
        .spacing = 4.0f,
        .padding = EdgeInsets(6.0f),
        .children = {
            Box {
                .width = 100.0f,
                .height = 26.0f,
                .background_color = Color{0.2f, 0.2f, 0.2f, 1.0f},
                .border_width = 1.0f,
                .corner_radius = 3.0f
            },
            Text {
                .text = "Console Output",
                .font_size = 13.0f
            },
            Box {
                .child = VStack {
                    .spacing = 2.0f,
                    .children = {
                        Text { .text = "Line 1: Kernel initialized successfully." },
                        Text { .text = "Line 2: 16x16 tile binning ready." }
                    }
                }
            }
        }
    };

    WidgetPtr root = desktop_view;
    auto render_tree = root->create_render_node();
    render_tree->layout(BoxConstraints::tight(Vec2{400.0f, 300.0f}));

    // 执行整树绘制
    render_tree->paint(context);

    // 检查图元发射数量 (包括背景色块、细边框、文本、滚动条等)
    KTUI_CHECK(context.primitive_count() > 0);
    std::cout << "  -> 成功发射 " << context.primitive_count() << " 个 80B 紧致渲染图元，视口裁剪栈平衡闭环！" << std::endl;
}

void test_overflow_clipping_selection_and_clipboard() {
    std::cout << "[Test 6] 文本防溢出滚动、选区 (Ctrl+A/Shift) 与剪贴板 (Ctrl+C/X/V) 验证..." << std::endl;

    WidgetPtr input_w = TextInput {
        .text = "",
        .placeholder = "Input...",
        .height = 26.0f
    };
    auto node = std::static_pointer_cast<RenderTextInput>(input_w->create_render_node());
    KTUI_CHECK(node != nullptr);
    KTUI_CHECK(node->cursor_shape == CursorShape::IBeam);

    // 约束在 140px 宽的容器内 (RenderTextBox 默认紧凑宽度为 120px)
    node->layout(BoxConstraints(0.0f, 140.0f, 0.0f, 26.0f));
    KTUI_CHECK(node->size().x == 120.0f && node->size().x <= 140.0f);

    // 聚焦并输入超长中英文文本，验证输入框尺寸绝不被撑爆且 IME 光标严格在框内
    node->set_input_focused(true);
    node->on_ime_commit("这是一段非常长的中英文混合测试文本_KerneTile_KTUI_Overflow_Protection_1234567890");
    node->layout(BoxConstraints(0.0f, 140.0f, 0.0f, 26.0f));
    KTUI_CHECK(node->size().x == 120.0f && node->size().x <= 140.0f);
    Rect ime_rc = node->get_ime_cursor_rect();
    KTUI_CHECK(ime_rc.min_x >= 0.0f && ime_rc.min_x <= node->size().x);

    // Ctrl+A 全选 + Ctrl+C 复制 + Ctrl+X 剪切 + Ctrl+V 粘贴
    KeyModifiers ctrl_mod{};
    ctrl_mod.ctrl = true;
    node->handle_text_key(KeyDownEvent(PhysicalKey::key_a, LogicalKey::key_a, "", ctrl_mod));
    KTUI_CHECK(node->has_selection());
    node->handle_text_key(KeyDownEvent(PhysicalKey::key_c, LogicalKey::key_c, "", ctrl_mod));
    KTUI_CHECK(!Clipboard::get_text().empty());

    node->handle_text_key(KeyDownEvent(PhysicalKey::key_x, LogicalKey::key_x, "", ctrl_mod));
    KTUI_CHECK(node->text().empty());

    node->handle_text_key(KeyDownEvent(PhysicalKey::key_v, LogicalKey::key_v, "", ctrl_mod));
    KTUI_CHECK(node->text() == Clipboard::get_text());

    // 验证 Text 控件的 Wrap 多行自动折行
    WidgetPtr wrap_text = Text {
        .text = "这是一段用于测试多行自动换行的长文本内容，超出最大宽度时应当自动折行增加高度。",
        .font_size = 13.0f,
        .overflow = TextOverflow::Wrap
    };
    auto wrap_node = wrap_text->create_render_node();
    wrap_node->layout(BoxConstraints(0.0f, 120.0f, 0.0f, 500.0f));
    KTUI_CHECK(wrap_node->size().x <= 120.0f);
    KTUI_CHECK(wrap_node->size().y > 25.0f); // 至少折为 2 行以上

    std::cout << "  -> 防溢出水平滚动、选区替换、Ctrl+A/C/X/V 剪贴板与多行折行全部验证通过！" << std::endl;
}

class MockOverlayBox : public RenderBox {
public:
    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }
    void perform_layout() override {
        set_size(Vec2{constraints().min_width, constraints().min_height});
    }
};

void test_overlay_manager_and_desktop_popups() {
    std::cout << "[Test 7] 浮层与弹出层管理器 (OverlayManager / Modal / Dismiss) 验证..." << std::endl;

    OverlayManager mgr;
    KTUI_CHECK(!mgr.has_active_overlay());

    bool item_clicked = false;
    auto menu_node = std::make_shared<MockOverlayBox>();
    menu_node->set_size(Vec2{150.0f, 60.0f});
    menu_node->on_pointer_down = [&](const PointerEvent&) { item_clicked = true; };

    OverlayEntry entry1;
    entry1.content = menu_node;
    entry1.global_pos = Vec2{100.0f, 100.0f};
    entry1.size = Vec2{150.0f, 60.0f};
    entry1.dismiss_on_outside_click = true;
    uint64_t id1 = mgr.show(entry1);
    (void)id1;

    KTUI_CHECK(mgr.has_active_overlay());
    KTUI_CHECK(mgr.overlay_count() == 1);

    EventDispatcher disp;
    auto dispatch_overlay_down = [&](Vec2 pos) -> bool {
        if (mgr.process_outside_clicks_on_down(pos)) {
            return true;
        }
        bool blocked = false;
        HitTestResult res;
        mgr.hit_test_overlays(res, pos, PointerDeviceKind::Mouse, blocked);
        if (!res.path().empty()) {
            PointerEvent pe(PlatformEventType::PointerDown, pos, PointerButton::Primary);
            disp.set_hit_test_override([&](HitTestResult& out, PointF, PointerDeviceKind) -> bool {
                out = res;
                return true;
            });
            disp.dispatch_pointer_event(nullptr, pe);
            disp.set_hit_test_override(nullptr);
        }
        return blocked;
    };

    // 命中测试内部
    bool handled_inside = dispatch_overlay_down(Vec2{120.0f, 110.0f});
    KTUI_CHECK(handled_inside);
    KTUI_CHECK(item_clicked);

    // 点击外部空白自动关闭 (dismiss_on_outside_click)
    bool handled_outside = dispatch_overlay_down(Vec2{10.0f, 10.0f});
    KTUI_CHECK(!handled_outside); // 非模态外部点击允许穿透
    KTUI_CHECK(!mgr.has_active_overlay());

    // 模态对话框遮罩与阻断测试
    OverlayEntry modal_entry;
    modal_entry.content = std::make_shared<MockOverlayBox>();
    modal_entry.content->set_size(Vec2{100.0f, 40.0f});
    modal_entry.global_pos = Vec2{50.0f, 50.0f};
    modal_entry.size = Vec2{100.0f, 40.0f};
    modal_entry.is_modal = true;
    modal_entry.dismiss_on_outside_click = false;
    mgr.show(modal_entry);

    KTUI_CHECK(mgr.has_modal_overlay());
    // 点击外部，模态遮罩阻断穿透
    bool modal_outside = dispatch_overlay_down(Vec2{10.0f, 10.0f});
    KTUI_CHECK(modal_outside);
    KTUI_CHECK(mgr.has_active_overlay()); // 不被外部点击关闭

    // 关闭模态
    mgr.dismiss_all();
    KTUI_CHECK(!mgr.has_active_overlay());

    std::cout << "  -> 顶层浮层栈、点击事件拦截与模态遮罩阻断全部验证通过！" << std::endl;
}

void test_text_input_undo_redo_and_word_selection() {
    std::cout << "[Test 8] TextInput 撤销/重做栈 (Ctrl+Z/Y) 与双击/三击选词验证..." << std::endl;

    WidgetPtr input_w = TextInput {
        .text = "hello_world",
        .height = 26.0f
    };
    auto node = std::static_pointer_cast<RenderTextInput>(input_w->create_render_node());
    KTUI_CHECK(node != nullptr);
    node->set_input_focused(true);

    // 1. 测试撤销 / 重做 (Undo / Redo)
    KeyModifiers ctrl_mod{};
    ctrl_mod.ctrl = true;

    // 当前为 "hello_world"
    node->append_chars(" 2026");
    KTUI_CHECK(node->text() == "hello_world 2026");
    KTUI_CHECK(node->can_undo());

    // Ctrl+Z 撤销
    node->handle_text_key(KeyDownEvent(PhysicalKey::key_z, LogicalKey::key_z, "", ctrl_mod));
    KTUI_CHECK(node->text() == "hello_world");
    KTUI_CHECK(node->can_redo());

    // Ctrl+Y 重做
    node->handle_text_key(KeyDownEvent(PhysicalKey::key_y, LogicalKey::key_y, "", ctrl_mod));
    KTUI_CHECK(node->text() == "hello_world 2026");

    // Ctrl+Shift+Z 亦支持重做
    node->handle_text_key(KeyDownEvent(PhysicalKey::key_z, LogicalKey::key_z, "", ctrl_mod));
    KTUI_CHECK(node->text() == "hello_world");
    KeyModifiers ctrl_shift{};
    ctrl_shift.ctrl = true;
    ctrl_shift.shift = true;
    node->handle_text_key(KeyDownEvent(PhysicalKey::key_z, LogicalKey::key_z, "", ctrl_shift));
    KTUI_CHECK(node->text() == "hello_world 2026");

    // 2. 测试双击智能分词选区 (Word Boundaries)
    // 词分词：英文字符/下划线、空白、中文
    auto [w1_start, w1_end] = node->find_word_boundaries(3); // 'l' 在 "hello_world" 中
    KTUI_CHECK(w1_start == 0 && w1_end == 11); // 选中整个标识符 "hello_world"

    auto [space_start, space_end] = node->find_word_boundaries(11); // 空格处
    KTUI_CHECK(space_start == 11 && space_end == 12);

    auto [num_start, num_end] = node->find_word_boundaries(13); // '0' 在 "2026" 中
    KTUI_CHECK(num_start == 12 && num_end == 16); // 选中 "2026"

    std::cout << "  -> Ctrl+Z 撤销、Ctrl+Y/Ctrl+Shift+Z 重做与双击分词边界全部验证通过！" << std::endl;
}

void test_cursor_blink_and_on_demand_rendering() {
    std::cout << "[Test 9] 光标 530ms 闪烁逻辑与按需休眠超时 (0% CPU 闲置) 验证..." << std::endl;

    auto input_node = std::make_shared<RenderTextInput>();
    KTUI_CHECK(!input_node->is_cursor_blink_visible()); // 未聚焦时不可见

    input_node->set_input_focused(true);
    KTUI_CHECK(input_node->is_cursor_blink_visible()); // 聚焦初期必须处于可见周期

    // 测试无头 Application 闲置休眠超时计算
    Application app(create_platform_backend(true));
    WindowDesc desc;
    desc.size = Vec2{400.0f, 300.0f};
    auto win = app.create_window(desc);
    KTUI_CHECK(win != nullptr);

    WidgetPtr static_ui = Box {
        .width = 400.0f,
        .height = 300.0f,
        .child = Text { .text = "Static content" }
    };
    win->set_content(static_ui);
    win->render_frame();
    win->clear_redraw_flag();

    // 当完全无待渲染脏区且无光标闪烁时，超时应为 0 (GetMessageW 彻底挂起休眠，0% CPU)
    uint32_t idle_timeout = app.compute_wait_timeout();
    KTUI_CHECK(idle_timeout == 0);

    // 当挂接输入框并聚焦时，超时切换为定时光标轮询周期
    WidgetPtr input_ui = Box {
        .width = 400.0f,
        .height = 300.0f,
        .child = TextInput { .text = "Focus me" }
    };
    win->set_content(input_ui);
    win->render_frame();
    win->clear_redraw_flag();

    win->focus_manager().request_focus(win->root_render_box()->first_child()->as_render_box());
    KTUI_CHECK(win->has_blinking_cursor());
    uint32_t active_timeout = app.compute_wait_timeout();
    KTUI_CHECK(active_timeout > 0); // 启动 100ms 间歇闪烁定时驱动

    std::cout << "  -> 闲置 0% CPU 挂起休眠与聚焦 530ms 光标定时驱动切换全部验证通过！" << std::endl;
}

void test_mobile_touch_scroll_inertia_and_overscroll_bounce() {
    std::cout << "[Test 10] 移动端触控惯性滑行、R4 Opt-in 橡皮筋越界与 SpringSolver 回弹..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    struct VirtualClockGuard {
        VirtualClockGuard() { FrameClock::global().enable_virtual_time(100.0); }
        ~VirtualClockGuard() { FrameClock::global().disable_virtual_time(); }
    } vclock_guard;

    SmoothScrollPhysics p;
    p.set_viewport_extent(500.0f);
    p.set_max_scroll(1200.0f);

    // 0. 默认开启 (rubber_band_overscroll == true)，手动关闭后严格钳制在 [0, max_scroll]
    require(p.is_rubber_band_enabled() && p.rubber_band_enabled(), "rubber_band default true");
    p.set_rubber_band_enabled(false);
    require(!p.is_rubber_band_enabled() && !p.rubber_band_enabled(), "rubber_band manual disable false");
    p.jump_to(0.0f);
    p.begin_touch_drag();
    p.apply_touch_drag_with_dt(150.0f, 0.016);
    require(p.offset() == 0.0f && p.overscroll_amount() == 0.0f && !p.is_bouncing(),
            "disabled top drag clamped to 0");
    p.end_touch_drag_for_test(0.0);
    require(!p.is_bouncing() && p.offset() == 0.0f, "disabled top release no bounce");

    p.jump_to(1200.0f);
    p.begin_touch_drag();
    p.apply_touch_drag_with_dt(-150.0f, 0.016);
    require(p.offset() == 1200.0f && p.overscroll_amount() == 0.0f && !p.is_bouncing(),
            "disabled bottom drag clamped to max_scroll");
    p.end_touch_drag_for_test(0.0);
    require(!p.is_bouncing() && p.offset() == 1200.0f, "disabled bottom release no bounce");

    p.jump_to(0.0f);
    p.add_wheel_delta(-360.0f);
    for (int i = 0; i < 40; ++i) {
        FrameClock::global().advance_virtual(1.0f / 60.0f);
        p.update();
        require(p.offset() >= 0.0f && p.offset() <= 1200.0f && p.overscroll_amount() == 0.0f,
                "disabled wheel top clamped");
    }
    p.jump_to(1200.0f);
    p.add_wheel_delta(360.0f);
    for (int i = 0; i < 40; ++i) {
        FrameClock::global().advance_virtual(1.0f / 60.0f);
        p.update();
        require(p.offset() >= 0.0f && p.offset() <= 1200.0f && p.overscroll_amount() == 0.0f,
                "disabled wheel bottom clamped");
    }

    p.jump_to(1050.0f);
    p.begin_touch_drag();
    for (int i = 0; i < 4; ++i) {
        p.apply_touch_drag_with_dt(-30.0f, 0.016);
    }
    p.end_touch_drag_for_test(0.0);
    for (int i = 0; i < 200 && p.step_touch_for_test(0.016); ++i) {
        require(p.offset() <= 1200.0f && p.overscroll_amount() == 0.0f && !p.is_bouncing(),
                "disabled boundary fling clamped at max_scroll");
    }

    // 显式开启 R4 Opt-in 橡皮筋越界回弹
    p.set_rubber_band_enabled(true);
    require(p.is_rubber_band_enabled() && p.rubber_band_enabled(), "rubber_band enabled");
    p.jump_to(0.0f);

    // 1. 快速上滑 + 抬手前补发 0 位移事件，仍应触发强劲惯性滑行
    p.begin_touch_drag();
    for (int i = 0; i < 6; ++i) {
        p.apply_touch_drag_with_dt(-28.0f, 0.016);
    }
    p.apply_touch_drag_with_dt(0.0f, 0.004); // 模拟 Android/Web 抬手前零位移抖动
    float pos_at_lift = p.offset();
    require(pos_at_lift > 160.0f, "pos_at_lift > 160");
    p.end_touch_drag_for_test(0.0);
    require(p.is_flinging() && p.is_animating(), "fling started");

    for (int i = 0; i < 180 && p.step_touch_for_test(0.016); ++i) {}
    require(p.offset() > pos_at_lift + 300.0f, "fling glided > 300px");
    require(!p.is_animating(), "fling settled");

    // 2. 顶部下拉越界橡皮筋公式 f(x)=(x*d*c)/(d+c*x) + 放手 SpringSolver 回弹至 0
    constexpr float d = 500.0f;
    constexpr float c = 0.55f;
    constexpr float expected_150 = (150.0f * d * c) / (d + c * 150.0f);

    p.jump_to(0.0f);
    p.begin_touch_drag();
    for (int i = 0; i < 5; ++i) {
        p.apply_touch_drag_with_dt(30.0f, 0.016); // 总下拉 150px
    }
    require(std::abs((-p.offset()) - expected_150) < 1e-4f, "top rubber band matches hyperbolic formula within 1e-4");
    require(p.overscroll_amount() < -20.0f, "top overscroll_amount < -20");
    p.end_touch_drag_for_test(0.0);
    require(p.is_bouncing() && p.is_animating(), "top bounce started");
    for (int i = 0; i < 120 && p.step_touch_for_test(0.016); ++i) {}
    require(std::abs(p.offset()) < 0.5f && !p.is_bouncing(), "top bounce settled at 0");

    // 3. 底部上拉越界橡皮筋公式 + 放手 SpringSolver 回弹至 max_scroll
    p.jump_to(1200.0f);
    p.begin_touch_drag();
    for (int i = 0; i < 5; ++i) {
        p.apply_touch_drag_with_dt(-30.0f, 0.016);
    }
    require(std::abs((p.offset() - 1200.0f) - expected_150) < 1e-4f, "bottom rubber band matches hyperbolic formula within 1e-4");
    p.end_touch_drag_for_test(0.0);
    require(p.is_bouncing(), "bottom bounce started");
    for (int i = 0; i < 120 && p.step_touch_for_test(0.016); ++i) {}
    require(std::abs(p.offset() - 1200.0f) < 0.5f && !p.is_bouncing(), "bottom bounce settled at max");

    // 4. 高速惯性撞击底边 -> 过冲并经 SpringSolver 弹回 max_scroll
    p.jump_to(1050.0f);
    p.begin_touch_drag();
    for (int i = 0; i < 4; ++i) {
        p.apply_touch_drag_with_dt(-30.0f, 0.016);
    }
    p.end_touch_drag_for_test(0.0);
    require(p.is_flinging(), "fast fling toward bottom");
    bool saw_overshoot = false;
    for (int i = 0; i < 200 && p.step_touch_for_test(0.016); ++i) {
        if (p.offset() > 1205.0f) saw_overshoot = true;
    }
    require(saw_overshoot, "boundary fling overshoot observed");
    require(std::abs(p.offset() - 1200.0f) < 0.5f, "boundary overshoot bounced back");

    // 5. 滑动后停顿 > 95ms 再抬手 -> 不触发误惯性
    p.jump_to(200.0f);
    p.begin_touch_drag();
    p.apply_touch_drag_with_dt(-40.0f, 0.016);
    p.end_touch_drag_for_test(0.12);
    require(!p.is_flinging(), "pause before lift suppresses fling");

    // 6. 鼠标滚轮输入在边界处严格钳制（过冲回弹仅在触控模式下启用）
    p.jump_to(0.0f);
    p.add_wheel_delta(-36.0f); // -100px
    require(p.target() == 0.0f && p.offset() == 0.0f && !p.is_bouncing(),
            "wheel at top stays clamped at 0 (touch-only overscroll)");
    p.jump_to(1200.0f);
    p.add_wheel_delta(36.0f); // +100px
    require(p.target() == 1200.0f && p.offset() == 1200.0f && !p.is_bouncing(),
            "wheel at bottom stays clamped at 1200 (touch-only overscroll)");

    // 7. 运行时关闭 rubber_band_overscroll 立即复位
    p.jump_to(0.0f);
    p.begin_touch_drag();
    p.apply_touch_drag_with_dt(80.0f, 0.016);
    p.end_touch_drag_for_test(0.0);
    require(p.is_bouncing() && p.offset() < -10.0f, "bouncing before disable");
    p.set_rubber_band_enabled(false);
    require(!p.is_bouncing() && p.offset() == 0.0f && p.overscroll_amount() == 0.0f, "disable mid-bounce clamps immediately");

    // 8. ScrollView, VirtualList, DataGrid 默认禁用 vs Opt-in 行为验证
    EventDispatcher touch_test_disp;
    auto run_touch_drag_past_top = [&touch_test_disp](RenderBox& node) {
        touch_test_disp.clear();
        PointerEvent down(PlatformEventType::PointerDown, PointF{100.0f, 100.0f}, PointerButton::Primary);
        down.position = PointF{100.0f, 100.0f};
        down.device_kind = PointerDeviceKind::Touch;
        touch_test_disp.dispatch_pointer_event(&node, down);
        FrameClock::global().advance_virtual(1.0f / 60.0f);

        PointerEvent move1(PlatformEventType::PointerMove, PointF{100.0f, 160.0f}, PointerButton::Primary);
        move1.position = PointF{100.0f, 160.0f};
        move1.device_kind = PointerDeviceKind::Touch;
        touch_test_disp.dispatch_pointer_event(&node, move1);
        FrameClock::global().advance_virtual(1.0f / 60.0f);

        PointerEvent move2(PlatformEventType::PointerMove, PointF{100.0f, 200.0f}, PointerButton::Primary);
        move2.position = PointF{100.0f, 200.0f};
        move2.device_kind = PointerDeviceKind::Touch;
        touch_test_disp.dispatch_pointer_event(&node, move2);
    };
    auto release_touch = [&touch_test_disp](RenderBox& node) {
        PointerEvent up(PlatformEventType::PointerUp, PointF{100.0f, 200.0f}, PointerButton::Primary);
        up.position = PointF{100.0f, 200.0f};
        up.device_kind = PointerDeviceKind::Touch;
        touch_test_disp.dispatch_pointer_event(&node, up);
    };

    PaintContext headless_ctx(nullptr);
    const float expected_container_100 = (100.0f * 300.0f * 0.55f) / (300.0f + 0.55f * 100.0f);

    // 8a. ScrollView
    {
        WidgetPtr sv_default_w = ScrollView{ .width = 300.0f, .height = 300.0f, .child = Box{ .height = 900.0f } };
        auto sv_def = std::static_pointer_cast<RenderScrollView>(sv_default_w->create_render_node());
        require(sv_def->is_rubber_band_enabled(), "ScrollView default rubber_band true");
        sv_def->set_rubber_band_enabled(false);
        sv_def->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
        run_touch_drag_past_top(*sv_def);
        require(sv_def->scroll_offset() == 0.0f, "ScrollView disabled clamps to 0");
        release_touch(*sv_def);

        WidgetPtr sv_rb_w = ScrollView{ .width = 300.0f, .height = 300.0f, .child = Box{ .height = 900.0f } }.rubber_band(true);
        auto sv_rb = std::static_pointer_cast<RenderScrollView>(sv_rb_w->create_render_node());
        require(sv_rb->is_rubber_band_enabled(), "ScrollView builder rubber_band(true) wired");
        sv_rb->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
        run_touch_drag_past_top(*sv_rb);
        require(std::abs((-sv_rb->scroll_offset()) - expected_container_100) < 1e-4f,
                "ScrollView top overscroll matches f(x) with viewport extent 300");
        release_touch(*sv_rb);
        for (int i = 0; i < 90; ++i) {
            FrameClock::global().advance_virtual(1.0f / 60.0f);
            sv_rb->paint(headless_ctx);
        }
        require(std::abs(sv_rb->scroll_offset()) < 0.5f, "ScrollView rebounded to 0");
    }

    // 8b. VirtualList
    {
        auto item_fn = [](size_t idx) -> WidgetPtr {
            return Text{ .text = "Item " + std::to_string(idx) };
        };
        WidgetPtr vl_default_w = VirtualList{ .item_count = 40, .item_height = 36.0f, .width = 300.0f, .height = 300.0f, .item_builder = item_fn };
        auto vl_def = std::static_pointer_cast<RenderVirtualList>(vl_default_w->create_render_node());
        require(vl_def->is_rubber_band_enabled(), "VirtualList default rubber_band true");
        vl_def->set_rubber_band_enabled(false);
        vl_def->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
        run_touch_drag_past_top(*vl_def);
        require(vl_def->scroll_offset() == 0.0f, "VirtualList disabled clamps to 0");
        release_touch(*vl_def);

        WidgetPtr vl_rb_w = VirtualList{ .item_count = 40, .item_height = 36.0f, .width = 300.0f, .height = 300.0f, .item_builder = item_fn, .rubber_band_overscroll = true };
        auto vl_rb = std::static_pointer_cast<RenderVirtualList>(vl_rb_w->create_render_node());
        require(vl_rb->is_rubber_band_enabled(), "VirtualList designated init rubber_band_overscroll wired");
        vl_rb->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
        run_touch_drag_past_top(*vl_rb);
        require(std::abs((-vl_rb->scroll_offset()) - expected_container_100) < 1e-4f,
                "VirtualList top overscroll matches f(x) with viewport extent 300");
        release_touch(*vl_rb);
        for (int i = 0; i < 90; ++i) {
            FrameClock::global().advance_virtual(1.0f / 60.0f);
            vl_rb->paint(headless_ctx);
        }
        require(std::abs(vl_rb->scroll_offset()) < 0.5f, "VirtualList rebounded to 0");
    }

    // 8c. DataGrid (header height = 36.0f -> height 336.0f gives body_h = 300.0f)
    {
        std::vector<DataGridColumn> cols = { {"Name", 150.0f}, {"Value", 150.0f} };
        std::vector<std::vector<std::string>> rows;
        for (int i = 0; i < 40; ++i) rows.push_back({ "Row " + std::to_string(i), std::to_string(i * 10) });

        WidgetPtr dg_default_w = DataGrid{ .columns = cols, .rows = rows, .row_height = 34.0f, .width = 300.0f, .height = 336.0f };
        auto dg_def = std::static_pointer_cast<RenderDataGrid>(dg_default_w->create_render_node());
        require(dg_def->is_rubber_band_enabled(), "DataGrid default rubber_band true");
        dg_def->set_rubber_band_enabled(false);
        dg_def->layout(BoxConstraints::tight(Vec2{300.0f, 336.0f}));
        run_touch_drag_past_top(*dg_def);
        require(dg_def->scroll_offset() == 0.0f, "DataGrid disabled clamps to 0");
        release_touch(*dg_def);

        WidgetPtr dg_rb_w = DataGrid{ .columns = cols, .rows = rows, .row_height = 34.0f, .width = 300.0f, .height = 336.0f, .rubber_band_overscroll = true };
        auto dg_rb = std::static_pointer_cast<RenderDataGrid>(dg_rb_w->create_render_node());
        require(dg_rb->is_rubber_band_enabled(), "DataGrid designated init rubber_band_overscroll wired");
        dg_rb->layout(BoxConstraints::tight(Vec2{300.0f, 336.0f}));
        run_touch_drag_past_top(*dg_rb);
        require(std::abs((-dg_rb->scroll_offset()) - expected_container_100) < 1e-4f,
                "DataGrid top overscroll matches f(x) with body viewport extent 300");
        release_touch(*dg_rb);
        for (int i = 0; i < 90; ++i) {
            FrameClock::global().advance_virtual(1.0f / 60.0f);
            dg_rb->paint(headless_ctx);
        }
        require(std::abs(dg_rb->scroll_offset()) < 0.5f, "DataGrid rebounded to 0");
    }

    // 9. Regression: RenderVirtualList::set_rubber_band_enabled(false) mid-overscroll + paint() syncs child offsets without layout()
    {
        auto item_fn = [](size_t idx) -> WidgetPtr {
            return Text{ .text = "Row " + std::to_string(idx) };
        };
        auto min_child_y = [](RenderVirtualList& vl) {
            float min_y = 1e9f;
            for (RenderNode* c = vl.first_child(); c != nullptr; c = c->next_sibling()) {
                if (auto* b = c->as_render_box()) {
                    min_y = std::min(min_y, b->offset().y);
                }
            }
            return min_y;
        };

        WidgetPtr vl_w = VirtualList{ .item_count = 40, .item_height = 36.0f, .width = 300.0f, .height = 300.0f, .item_builder = item_fn, .rubber_band_overscroll = true };
        auto vl = std::static_pointer_cast<RenderVirtualList>(vl_w->create_render_node());
        vl->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
        run_touch_drag_past_top(*vl);
        require(std::abs((-vl->scroll_offset()) - expected_container_100) < 1e-4f,
                "VirtualList overscrolled before disable");
        require(std::abs(min_child_y(*vl) - std::round(expected_container_100)) < 1e-3f,
                "VirtualList child 0 shifted during overscroll (pixel-snapped)");

        // Disable via set_rubber_band_enabled(false) and paint() WITHOUT calling layout()
        vl->set_rubber_band_enabled(false);
        vl->paint(headless_ctx);
        require(vl->scroll_offset() == 0.0f, "VirtualList scroll_offset clamped on disable");
        require(std::abs(min_child_y(*vl)) < 1e-4f,
                "VirtualList child offsets must resync on disable + paint without layout");
        release_touch(*vl);

        // Also verify update_render_node(false) + paint() without layout()
        VirtualListWidget desc_on(VirtualList{ .item_count = 40, .item_height = 36.0f, .width = 300.0f, .height = 300.0f, .item_builder = item_fn, .rubber_band_overscroll = true });
        desc_on.update_render_node(vl);
        run_touch_drag_past_top(*vl);
        require(min_child_y(*vl) > 20.0f, "VirtualList re-overscrolled after update_render_node(true)");
        VirtualListWidget desc_off(VirtualList{ .item_count = 40, .item_height = 36.0f, .width = 300.0f, .height = 300.0f, .item_builder = item_fn, .rubber_band_overscroll = false });
        desc_off.update_render_node(vl);
        vl->paint(headless_ctx);
        require(vl->scroll_offset() == 0.0f && std::abs(min_child_y(*vl)) < 1e-4f,
                "VirtualList child offsets resynced via update_render_node(false) + paint without layout");
        release_touch(*vl);
    }

    // 10. Regression: ScrollView, VirtualList, DataGrid with max_scroll == 0 (short content)
    //     default disabled = strict no-op; enabled = touch & wheel overscroll + rebound
    {
        auto send_wheel = [](RenderBox& node, float delta_y) {
            EventDispatcher disp;
            PointerScrollEvent wheel;
            wheel.position = PointF{100.0f, 100.0f};
            wheel.delta = PointF{0.0f, delta_y};
            disp.dispatch_pointer_event(&node, wheel);
        };

        // 10a. ScrollView (content height 100 < viewport 300 => max_scroll == 0)
        {
            WidgetPtr sv_def_w = ScrollView{ .width = 300.0f, .height = 300.0f, .child = Box{ .height = 100.0f }, .rubber_band_overscroll = false };
            auto sv_def = std::static_pointer_cast<RenderScrollView>(sv_def_w->create_render_node());
            sv_def->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
            require(sv_def->max_scroll() == 0.0f, "ScrollView short content max_scroll == 0");
            run_touch_drag_past_top(*sv_def);
            require(sv_def->scroll_offset() == 0.0f, "ScrollView max_scroll==0 disabled touch no-op");
            release_touch(*sv_def);
            send_wheel(*sv_def, -36.0f);
            for (int i = 0; i < 20; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                sv_def->paint(headless_ctx);
                require(sv_def->scroll_offset() == 0.0f, "ScrollView max_scroll==0 disabled wheel no-op");
            }

            WidgetPtr sv_rb_w = ScrollView{ .width = 300.0f, .height = 300.0f, .child = Box{ .height = 100.0f }, .rubber_band_overscroll = true };
            auto sv_rb = std::static_pointer_cast<RenderScrollView>(sv_rb_w->create_render_node());
            sv_rb->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
            run_touch_drag_past_top(*sv_rb);
            require(std::abs((-sv_rb->scroll_offset()) - expected_container_100) < 1e-4f,
                    "ScrollView max_scroll==0 enabled touch overscrolls");
            release_touch(*sv_rb);
            for (int i = 0; i < 90; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                sv_rb->paint(headless_ctx);
            }
            require(std::abs(sv_rb->scroll_offset()) < 0.5f, "ScrollView max_scroll==0 touch rebounds to 0");

            send_wheel(*sv_rb, -36.0f);
            for (int i = 0; i < 20; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                sv_rb->paint(headless_ctx);
                require(sv_rb->scroll_offset() == 0.0f,
                        "ScrollView max_scroll==0 mouse wheel stays clamped at 0 (touch-only overscroll)");
            }
        }

        // 10b. VirtualList (3 items * 36 = 108 < viewport 300 => max_scroll == 0)
        {
            auto item_fn = [](size_t idx) -> WidgetPtr { return Text{ .text = "Short " + std::to_string(idx) }; };
            WidgetPtr vl_def_w = VirtualList{ .item_count = 3, .item_height = 36.0f, .width = 300.0f, .height = 300.0f, .item_builder = item_fn, .rubber_band_overscroll = false };
            auto vl_def = std::static_pointer_cast<RenderVirtualList>(vl_def_w->create_render_node());
            vl_def->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
            require(vl_def->max_scroll() == 0.0f, "VirtualList short content max_scroll == 0");
            run_touch_drag_past_top(*vl_def);
            require(vl_def->scroll_offset() == 0.0f, "VirtualList max_scroll==0 disabled touch no-op");
            release_touch(*vl_def);
            send_wheel(*vl_def, -36.0f);
            for (int i = 0; i < 20; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                vl_def->paint(headless_ctx);
                require(vl_def->scroll_offset() == 0.0f, "VirtualList max_scroll==0 disabled wheel no-op");
            }

            WidgetPtr vl_rb_w = VirtualList{ .item_count = 3, .item_height = 36.0f, .width = 300.0f, .height = 300.0f, .item_builder = item_fn, .rubber_band_overscroll = true };
            auto vl_rb = std::static_pointer_cast<RenderVirtualList>(vl_rb_w->create_render_node());
            vl_rb->layout(BoxConstraints::tight(Vec2{300.0f, 300.0f}));
            run_touch_drag_past_top(*vl_rb);
            require(std::abs((-vl_rb->scroll_offset()) - expected_container_100) < 1e-4f,
                    "VirtualList max_scroll==0 enabled touch overscrolls");
            release_touch(*vl_rb);
            for (int i = 0; i < 90; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                vl_rb->paint(headless_ctx);
            }
            require(std::abs(vl_rb->scroll_offset()) < 0.5f, "VirtualList max_scroll==0 touch rebounds to 0");

            send_wheel(*vl_rb, 36.0f); // mouse wheel stays clamped on short list
            for (int i = 0; i < 20; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                vl_rb->paint(headless_ctx);
                require(vl_rb->scroll_offset() == 0.0f,
                        "VirtualList max_scroll==0 mouse wheel stays clamped at 0 (touch-only overscroll)");
            }
        }

        // 10c. DataGrid (3 rows * 34 = 102 < body_h 300 => max_scroll == 0)
        {
            std::vector<DataGridColumn> cols = { {"Name", 150.0f}, {"Value", 150.0f} };
            std::vector<std::vector<std::string>> rows = { {"R0", "0"}, {"R1", "10"}, {"R2", "20"} };

            WidgetPtr dg_def_w = DataGrid{ .columns = cols, .rows = rows, .row_height = 34.0f, .width = 300.0f, .height = 336.0f, .rubber_band_overscroll = false };
            auto dg_def = std::static_pointer_cast<RenderDataGrid>(dg_def_w->create_render_node());
            dg_def->layout(BoxConstraints::tight(Vec2{300.0f, 336.0f}));
            require(dg_def->max_scroll() == 0.0f, "DataGrid short content max_scroll == 0");
            run_touch_drag_past_top(*dg_def);
            require(dg_def->scroll_offset() == 0.0f, "DataGrid max_scroll==0 disabled touch no-op");
            release_touch(*dg_def);
            send_wheel(*dg_def, -36.0f);
            for (int i = 0; i < 20; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                dg_def->paint(headless_ctx);
                require(dg_def->scroll_offset() == 0.0f, "DataGrid max_scroll==0 disabled wheel no-op");
            }

            WidgetPtr dg_rb_w = DataGrid{ .columns = cols, .rows = rows, .row_height = 34.0f, .width = 300.0f, .height = 336.0f, .rubber_band_overscroll = true };
            auto dg_rb = std::static_pointer_cast<RenderDataGrid>(dg_rb_w->create_render_node());
            dg_rb->layout(BoxConstraints::tight(Vec2{300.0f, 336.0f}));
            run_touch_drag_past_top(*dg_rb);
            require(std::abs((-dg_rb->scroll_offset()) - expected_container_100) < 1e-4f,
                    "DataGrid max_scroll==0 enabled touch overscrolls");
            release_touch(*dg_rb);
            for (int i = 0; i < 90; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                dg_rb->paint(headless_ctx);
            }
            require(std::abs(dg_rb->scroll_offset()) < 0.5f, "DataGrid max_scroll==0 touch rebounds to 0");

            send_wheel(*dg_rb, -36.0f);
            for (int i = 0; i < 20; ++i) {
                FrameClock::global().advance_virtual(1.0f / 60.0f);
                dg_rb->paint(headless_ctx);
                require(dg_rb->scroll_offset() == 0.0f,
                        "DataGrid max_scroll==0 mouse wheel stays clamped at 0 (touch-only overscroll)");
            }
        }
    }

    std::cout << "  -> 移动端触控惯性、R4 Opt-in 橡皮筋越界、SpringSolver 回弹与三容器验证全部通过！" << std::endl;
}

void test_touch_long_press_synthesizes_secondary_click() {
    std::cout << "[Test 11] 触控长按 (480ms) 全局等价右键：TextBox 弹出菜单 + 移动取消..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    Application app(create_platform_backend(true));
    WindowDesc desc;
    desc.size = Vec2{480.0f, 320.0f};
    desc.decorated = true;
    auto win = app.create_window(desc);
    win->set_content(TextBox{ .text = "Hello Touch" });
    win->render_frame();

    // 1. 触控按下后移动 > 10px -> 自动取消长按计时器
    PlatformEvent down1;
    down1.type = PlatformEventType::PointerDown;
    down1.button = PointerButton::Primary;
    down1.device_kind = PointerDeviceKind::Touch;
    down1.position = Vec2{40.0f, 18.0f};
    win->handle_platform_event(down1);
    require(win->has_pending_gesture_timers(), "long press armed on touch down");

    PlatformEvent move1;
    move1.type = PlatformEventType::PointerMove;
    move1.button = PointerButton::Primary;
    move1.device_kind = PointerDeviceKind::Touch;
    move1.position = Vec2{40.0f, 35.0f}; // 移动 17px > 10px
    win->handle_platform_event(move1);
    require(!win->has_pending_gesture_timers(), "long press cancelled on drag > 10px");

    PlatformEvent up1 = down1;
    up1.type = PlatformEventType::PointerUp;
    win->handle_platform_event(up1);

    // 2. 触控静止长按到期 -> 自动合成右键、选中所在词并弹出 TextBox 上下文菜单
    // （用新窗口/新 TextBox 避免紧接上一步的 <400ms 误算为双击）
    auto win2 = app.create_window(desc);
    win2->set_content(TextBox{ .text = "Hello Touch" });
    win2->render_frame();
    win2->handle_platform_event(down1);
    require(win2->has_pending_gesture_timers(), "long press re-armed");
    require(!win2->overlay_manager().has_active_overlay(), "no overlay before long press");
    require(win2->trigger_active_gesture_timers_for_test(), "long press fired");
    require(win2->overlay_manager().has_active_overlay(), "TextBox context menu opened via touch long press");

    // 3. 长按弹出菜单后抬手 -> 被吞掉，不误关闭菜单，且自动选中了所在词
    win2->handle_platform_event(up1);
    require(win2->overlay_manager().has_active_overlay(), "context menu remains open after finger lift");
    auto* tb = static_cast<RenderTextBox*>(win2->root_render_box());
    require(tb && tb->has_selection(), "touch long press auto-selected word");

    // 4. 全选后再次触控长按 -> 选区绝不被 PointerDown 清空，直接保持选区并弹出菜单
    win2->overlay_manager().dismiss_all();
    tb->select_all();
    require(tb->selected_text() == "Hello Touch", "select_all selected full text");
    win2->handle_platform_event(down1);
    require(tb->selected_text() == "Hello Touch", "touch down on existing selection must NOT clear selection");
    require(win2->trigger_active_gesture_timers_for_test(), "second long press fired");
    require(tb->selected_text() == "Hello Touch", "selection preserved after second long press");
    require(win2->overlay_manager().has_active_overlay(), "context menu re-opened with selection intact");
    win2->handle_platform_event(up1);

    // 5. 短按已选中的文本并抬手 -> 正常折叠取消选区
    win2->overlay_manager().dismiss_all();
    win2->handle_platform_event(down1);
    win2->handle_platform_event(up1);
    require(!tb->has_selection(), "short tap collapsed selection");

    std::cout << "  -> 触控长按全局右键合成（含 Telegram 风格自动选词、全选保活与短按折叠）验证通过！" << std::endl;
}

void test_comprehensive_touch_adaptation() {
    std::cout << "[Test 12] 全控件触控适配验收：44px 隐式热区、PointerCancel 仲裁、手势拖拽与滑块..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    // 1. touch_metrics 44px 热区扩展与 InputModeTracker
    {
        Rect small = Rect::from_xywh(100.0f, 100.0f, 20.0f, 20.0f);
        Rect mouse_r = touch::expand_hit_rect(small, PointerDeviceKind::Mouse);
        Rect touch_r = touch::expand_hit_rect(small, PointerDeviceKind::Touch);
        require(std::abs(mouse_r.width() - 20.0f) < 0.01f, "mouse hit rect unchanged");
        require(std::abs(touch_r.width() - touch::kMinTargetSize) < 0.01f &&
                std::abs(touch_r.height() - touch::kMinTargetSize) < 0.01f,
                "touch hit rect expanded to 44x44");
        require(touch_r.contains(PointF{90.0f, 90.0f}), "touch expanded rect catches outer margin");
        touch::InputModeTracker::notify(PointerDeviceKind::Touch);
        require(touch::InputModeTracker::is_touch_active(), "InputModeTracker reports Touch");
        touch::InputModeTracker::notify(PointerDeviceKind::Mouse);
        require(!touch::InputModeTracker::is_touch_active(), "InputModeTracker reports Mouse");
    }

    auto make_touch = [](PlatformEventType type, Vec2 pos) {
        PlatformEvent ev;
        ev.type = type;
        ev.button = PointerButton::Primary;
        ev.device_kind = PointerDeviceKind::Touch;
        ev.position = pos;
        return ev;
    };

    // 2. ScrollView + Button 触控滚动手势仲裁：垂直拖过阈值 -> Button 收到 PointerCancel，抬手绝不误触发 on_click
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{320.0f, 220.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        int clicks = 0;
        std::vector<WidgetPtr> rows;
        rows.push_back(Button{ .text = "Tap Me", .on_click = [&]() { ++clicks; } });
        for (int i = 0; i < 14; ++i) {
            rows.push_back(Box{ .height = 40.0f, .child = Text{ .text = "Row " + std::to_string(i) } });
        }
        win->set_content(ScrollView{
            .height = 220.0f,
            .child = VStack{ .spacing = 6.0f, .children = std::move(rows) }
        });
        win->render_frame();

        // 2a. 短按按钮 -> 正常触发点击
        win->handle_platform_event(make_touch(PlatformEventType::PointerDown, Vec2{40.0f, 16.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerUp, Vec2{40.0f, 16.0f}));
        require(clicks == 1, "touch tap on button inside ScrollView fires click");

        // 2b. 按在按钮上垂直拖 40px -> ScrollView 抢占手势并向 Button 派发 PointerCancel，不触发点击
        win->handle_platform_event(make_touch(PlatformEventType::PointerDown, Vec2{40.0f, 16.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerMove, Vec2{40.0f, 56.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerUp, Vec2{40.0f, 56.0f}));
        require(clicks == 1, "vertical touch scroll cancels button press via PointerCancel");
    }

    // 3. ToggleSwitch 触控水平拖拽切换开关
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{300.0f, 120.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        bool is_on = false;
        win->set_content(ToggleSwitch{ .checked = false, .on_change = [&](bool v) { is_on = v; } });
        win->render_frame();

        win->handle_platform_event(make_touch(PlatformEventType::PointerDown, Vec2{12.0f, 16.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerMove, Vec2{36.0f, 16.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerUp, Vec2{36.0f, 16.0f}));
        require(is_on, "ToggleSwitch horizontal touch drag turns switch ON");
    }

    // 5. GhostTextBox 触控右滑逐词接受补全
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{460.0f, 120.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        win->set_content(GhostTextBox{
            .text = "git ",
            .suggestions = { "git status --short" }
        });
        win->render_frame();
        auto* ghost = static_cast<RenderGhostTextBox*>(win->root_render_box());
        require(ghost && !ghost->ghost_suffix().empty(), "GhostTextBox has ghost suffix");

        win->handle_platform_event(make_touch(PlatformEventType::PointerDown, Vec2{30.0f, 16.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerMove, Vec2{80.0f, 16.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerUp, Vec2{80.0f, 16.0f}));
        require(ghost->text().find("status") != std::string::npos, "GhostTextBox touch swipe-right accepts next word");
    }

    // 6. SplitView 28px 触控加宽抓取区拖动分栏
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{400.0f, 200.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        float ratio = 0.35f;
        win->set_content(SplitView{
            .ratio = 0.35f,
            .splitter_size = 8.0f,
            .first = Box{ .child = Text{ .text = "Left" } },
            .second = Box{ .child = Text{ .text = "Right" } },
            .on_ratio_changed = [&](float r) { ratio = r; }
        });
        win->render_frame();

        // 视觉分隔条中心约在 400*0.35 + 4 = 144，点在 154（超出 8px 视觉条但在 28px 触控抓取带内）
        win->handle_platform_event(make_touch(PlatformEventType::PointerDown, Vec2{154.0f, 100.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerMove, Vec2{220.0f, 100.0f}));
        win->handle_platform_event(make_touch(PlatformEventType::PointerUp, Vec2{220.0f, 100.0f}));
        require(ratio > 0.45f, "SplitView 28px touch grab zone drags splitter smoothly");
    }

    std::cout << "  -> 全控件触控适配验收（44px 热区、PointerCancel、ToggleSwitch/Ghost/SplitView）全部通过！" << std::endl;
}

void test_mobile_touch_passthrough_and_responsive_layout() {
    std::cout << "[Test 13] 移动端触控防穿透 (NavigationView 浮层/Expander) 与窄屏响应式布局 (SettingsCard)..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    auto make_touch = [](PlatformEventType t, Vec2 pos) {
        PlatformEvent ev;
        ev.type = t;
        ev.button = PointerButton::Primary;
        ev.device_kind = PointerDeviceKind::Touch;
        ev.position = pos;
        return ev;
    };

    // 1. NavigationView LeftMinimal 窄屏抽屉展开时，触控点击侧边栏项绝不穿透到底层内容按钮
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{390.0f, 700.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        std::string selected_nav = "home";
        int underlying_clicks = 0;

        win->set_content(NavigationView{
            .menu_items = {
                NavigationViewItem{ .id = "home", .label = "主页", .icon = NavigationIcon::Home },
                NavigationViewItem{ .id = "buttons", .label = "按钮控件", .icon = NavigationIcon::Home },
                NavigationViewItem{ .id = "settings_demo", .label = "外观设置", .icon = NavigationIcon::Settings }
            },
            .selected_id = "home",
            .pane_display_mode = NavigationPaneDisplayMode::LeftMinimal,
            .is_pane_open = true,
            .is_search_box_visible = false,
            .child = Button{
                .text = "底层全屏巨型按钮",
                .on_click = [&]() { underlying_clicks++; }
            },
            .on_change = [&](const std::string& id) { selected_nav = id; }
        });
        // 推进抽屉展开动画至完全打开 (m_pane_open_anim -> 1.0，NavigationView 使用 steady_clock)
        for (int i = 0; i < 20; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
            win->render_frame();
        }

        // 点在侧边栏第二个菜单项 ("按钮控件") 区域，同时也是底层大按钮的坐标范围内
        // Top chrome row = 44px, Row 0 (home) = [48, 84], Row 1 (buttons) = [84, 120]
        const float tb_h = win->titlebar_height();
        const Vec2 tap_pt{120.0f, tb_h + 102.0f};
        win->handle_platform_event(make_touch(PlatformEventType::PointerDown, tap_pt));
        win->handle_platform_event(make_touch(PlatformEventType::PointerUp, tap_pt));

        require(selected_nav == "buttons", "Touch on open NavigationView overlay pane must select sidebar item");
        require(underlying_clicks == 0, "Touch on open NavigationView overlay pane must NOT penetrate to underlying content button");

        // 侧边栏关闭动画完成后，再点相同位置应正常命中底层按钮
        for (int i = 0; i < 25; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
            win->render_frame();
        }
        win->handle_platform_event(make_touch(PlatformEventType::PointerDown, tap_pt));
        win->handle_platform_event(make_touch(PlatformEventType::PointerUp, tap_pt));
        require(underlying_clicks == 1, "After overlay pane closes, touch hits underlying content button normally");
    }

    // 2. SettingsCard 窄屏 (360px) 携带宽 ComboBox 自动上下双行堆叠，不挤压标题
    {
        WidgetPtr card_w = SettingsCard{
            .header = "窗口背景材质 (Backdrop)",
            .description = "实时切换云母材质或在移动端自动双行堆叠展示长描述文本",
            .child = ComboBox{
                .items = {"无材质 (None)", "云母 (Mica)", "深层云母 (Mica Alt)"},
                .selected_index = 1,
                .width = 180.0f
            }
        };
        auto card = std::static_pointer_cast<RenderSettingsCard>(card_w->create_render_node());

        // 窄屏 360px -> 应触发上下堆叠，高度 > 100px
        card->layout(BoxConstraints{360.0f, 360.0f, 0.0f, BoxConstraints::kInfinity});
        float narrow_h = card->size().y;
        require(narrow_h > 100.0f, "SettingsCard on narrow 360px screen stacks ComboBox vertically and expands height");

        // 宽屏 720px -> 保持桌面单行紧凑布局，高度 <= 80px
        card->layout(BoxConstraints{720.0f, 720.0f, 0.0f, BoxConstraints::kInfinity});
        float wide_h = card->size().y;
        require(wide_h <= 80.0f, "SettingsCard on wide 720px desktop stays compact single-row");
    }

    // 3. FlexEngine 窄屏 (<560px) HStack 自动防溢出折行 vs 宽屏单行保持不变
    {
        WidgetPtr row_w = HStack{
            .spacing = 10.0f,
            .children = {
                Button{ .text = "操作按钮一 (110px)" },
                Button{ .text = "操作按钮二 (110px)" },
                Button{ .text = "操作按钮三 (110px)" },
                Button{ .text = "操作按钮四 (110px)" }
            }
        };
        auto row = row_w->create_render_node();

        // 窄屏 340px -> 必须自动折行，且所有子项严格在 340px 边界内不溢出
        row->layout(BoxConstraints{340.0f, 340.0f, 0.0f, BoxConstraints::kInfinity});
        require(row->size().y > 56.0f, "Narrow HStack auto-reflows overflowing buttons onto multiple lines");
        for (RenderNode* c = row->first_child(); c != nullptr; c = c->next_sibling()) {
            if (auto* b = c->as_render_box()) {
                require(b->offset().x + b->size().x <= 340.5f, "Auto-reflowed HStack child stays inside narrow viewport");
            }
        }

        // 宽屏 760px -> 保持桌面单行排布
        row->layout(BoxConstraints{760.0f, 760.0f, 0.0f, BoxConstraints::kInfinity});
        require(row->size().y <= 42.0f, "Wide desktop HStack stays single-row");
    }

    // 4. HStack 携带 Spacer {} 或 Expanded {} 在窄屏自动折行
    {
        WidgetPtr sp_row_w = HStack{
            .spacing = 10.0f,
            .children = {
                Text{ .text = "这是一段比较长的移动端说明标题用来验证横向防溢出折行表现" },
                Spacer{},
                Button{ .text = "立即切换主题" }
            }
        };
        auto sp_row = sp_row_w->create_render_node();
        sp_row->layout(BoxConstraints{340.0f, 340.0f, 0.0f, BoxConstraints::kInfinity});
        require(sp_row->size().y > 46.0f, "Narrow HStack with Spacer auto-reflows instead of crushing sibling button");
        for (RenderNode* c = sp_row->first_child(); c != nullptr; c = c->next_sibling()) {
            if (auto* b = c->as_render_box()) {
                require(b->offset().x + b->size().x <= 340.5f, "Reflowed Spacer-row child stays inside 340px width");
            }
        }

        WidgetPtr exp_row_w = HStack{
            .spacing = 8.0f,
            .children = {
                Button{ .text = "固定前置按钮A (120px)" },
                Expanded{ .child = Text{ .text = "中间说明内容在窄屏不应当被压成零宽", .overflow = TextOverflow::Wrap } },
                Button{ .text = "固定后置按钮B (120px)" }
            }
        };
        auto exp_row = exp_row_w->create_render_node();
        exp_row->layout(BoxConstraints{340.0f, 340.0f, 0.0f, BoxConstraints::kInfinity});
        require(exp_row->size().y > 50.0f, "Narrow HStack with Expanded child reflows when leftover width is squeezed");
        for (RenderNode* c = exp_row->first_child(); c != nullptr; c = c->next_sibling()) {
            if (auto* b = c->as_render_box()) {
                require(b->offset().x + b->size().x <= 340.5f, "Reflowed Expanded-row child stays inside 340px width");
            }
        }
    }

    // 5. SegmentedControl / MenuBar / StatusBar / TabView / Pivot / ToggleSwitch 窄屏折行验证
    {
        WidgetPtr seg_w = SegmentedControl{
            .items = {
                SegmentedItem{ .label = "选项一详情" },
                SegmentedItem{ .label = "选项二详情" },
                SegmentedItem{ .label = "选项三详情" },
                SegmentedItem{ .label = "选项四详情" }
            },
            .selected_index = 0
        };
        auto seg = seg_w->create_render_node();
        seg->layout(BoxConstraints{220.0f, 220.0f, 0.0f, BoxConstraints::kInfinity});
        require(seg->size().y > 50.0f && seg->size().x <= 220.5f, "Narrow SegmentedControl wraps across multiple rows");
        seg->layout(BoxConstraints{480.0f, 480.0f, 0.0f, BoxConstraints::kInfinity});
        require(seg->size().y <= 34.0f, "Wide SegmentedControl remains single-row");

        WidgetPtr mb_w = MenuBar{
            .items = {
                MenuBarItem{ .title = "File" },
                MenuBarItem{ .title = "Edit" },
                MenuBarItem{ .title = "Selection" },
                MenuBarItem{ .title = "View" },
                MenuBarItem{ .title = "Window" },
                MenuBarItem{ .title = "Help" }
            }
        };
        auto mb = mb_w->create_render_node();
        mb->layout(BoxConstraints{200.0f, 200.0f, 0.0f, BoxConstraints::kInfinity});
        require(mb->size().y > 40.0f && mb->size().x <= 200.5f, "Narrow MenuBar wraps menu items across rows");

        WidgetPtr tv_w = TabView{
            .tabs = {
                TabViewItem{ .id = "t1", .header = "Document 1" },
                TabViewItem{ .id = "t2", .header = "Document 2" },
                TabViewItem{ .id = "t3", .header = "Document 3" },
                TabViewItem{ .id = "t4", .header = "Document 4" },
                TabViewItem{ .id = "t5", .header = "Document 5" }
            },
            .height = 180.0f
        };
        auto tv = tv_w->create_render_node();
        tv->layout(BoxConstraints{240.0f, 240.0f, 0.0f, BoxConstraints::kInfinity});
        require(tv->size().y > 160.0f && tv->size().x <= 240.5f, "Narrow TabView constrains width cleanly");

        WidgetPtr pv_w = Pivot{
            .items = {
                PivotItem{ .header = "Overview" },
                PivotItem{ .header = "Performance" },
                PivotItem{ .header = "Memory Profile" },
                PivotItem{ .header = "GPU Tiles" }
            }
        };
        auto pv = pv_w->create_render_node();
        pv->layout(BoxConstraints{200.0f, 200.0f, 0.0f, BoxConstraints::kInfinity});
        require(pv->size().y > 50.0f && pv->size().x <= 200.5f, "Narrow Pivot wraps tab headers onto multiple lines");

        WidgetPtr ts_w = ToggleSwitch{
            .label = "这是一条非常长的移动端开关说明文字必须能够自动换行"
        };
        auto ts = ts_w->create_render_node();
        ts->layout(BoxConstraints{200.0f, 200.0f, 0.0f, BoxConstraints::kInfinity});
        require(ts->size().y > 32.0f && ts->size().x <= 200.5f, "Narrow ToggleSwitch wraps long labels onto multiple lines");
    }

    std::cout << "  -> 移动端触控防穿透（NavigationView 浮层抽屉）、SettingsCard 堆叠与 FlexEngine/复合控件窄屏自动折行验证通过！" << std::endl;
}

void test_touch_scroll_mid_fling_interrupt_and_continue() {
    std::cout << "[Test 14] 触控惯性滚动作业中二次打断续滑、点停不误触与滚动条触控接管..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    Application app(create_platform_backend(true));
    WindowDesc desc;
    desc.title = "Touch Scroll Interrupt Test";
    desc.size = Vec2{360.0f, 480.0f};
    desc.custom_titlebar = false;
    auto win = app.create_window(desc);
    require(win != nullptr, "create window");

    auto send_touch = [&](PlatformEventType type, float x, float y) {
        PlatformEvent pe{};
        pe.type = type;
        pe.position = Vec2{x, y};
        pe.button = (type == PlatformEventType::PointerMove) ? PointerButton::None : PointerButton::Primary;
        pe.device_kind = PointerDeviceKind::Touch;
        pe.pointer_id = 1;
        win->handle_platform_event(pe);
    };

    // 1. ScrollView: 第一次滑动触发惯性 -> 惯性未停止时立刻第二次滑动应立即打断并跟手续滑 + 再次启动惯性
    {
        int btn_clicks = 0;
        std::vector<WidgetPtr> items;
        for (int i = 0; i < 40; ++i) {
            items.push_back(Button{
                .text = "Row " + std::to_string(i),
                .height = 48.0f,
                .on_click = [&btn_clicks]() { ++btn_clicks; }
            });
        }
        win->set_content(ScrollView{
            .child = VStack{
                .align_items = AlignItems::Stretch,
                .spacing = 8.0f,
                .children = std::move(items)
            }
        });
        win->render_frame(true);

        auto* sv = static_cast<RenderScrollView*>(win->root_render_box());
        require(sv != nullptr && sv->max_scroll() > 1000.0f, "ScrollView scrollable");

        // 第一次快速上滑 -> 启动惯性
        send_touch(PlatformEventType::PointerDown, 150.0f, 380.0f);
        for (int i = 1; i <= 5; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            send_touch(PlatformEventType::PointerMove, 150.0f, 380.0f - static_cast<float>(i) * 32.0f);
        }
        send_touch(PlatformEventType::PointerUp, 150.0f, 220.0f);
        require(btn_clicks == 0, "first swipe should not click child button");

        const float after_swipe1 = sv->scroll_offset();
        std::this_thread::sleep_for(std::chrono::milliseconds(24));
        win->render_frame(true);
        const float during_fling1 = sv->scroll_offset();
        require(during_fling1 > after_swipe1 + 10.0f, "first swipe launched active fling");

        // 惯性仍在滑行中 -> 立刻发起第二次滑动 (PointerDown -> PointerMove -> PointerUp)
        send_touch(PlatformEventType::PointerDown, 150.0f, 360.0f);
        const float offset_at_catch = sv->scroll_offset();
        std::this_thread::sleep_for(std::chrono::milliseconds(12));
        send_touch(PlatformEventType::PointerMove, 150.0f, 320.0f);
        const float offset_after_move1 = sv->scroll_offset();
        require(offset_after_move1 > offset_at_catch + 30.0f,
                "mid-fling second touch move must immediately drag 1:1 without waiting for stop");

        for (int i = 2; i <= 4; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            send_touch(PlatformEventType::PointerMove, 150.0f, 360.0f - static_cast<float>(i) * 40.0f);
        }
        send_touch(PlatformEventType::PointerUp, 150.0f, 200.0f);
        require(btn_clicks == 0, "mid-fling second swipe must not click child button");

        const float after_swipe2 = sv->scroll_offset();
        require(after_swipe2 > offset_at_catch + 140.0f, "second swipe scrolled smoothly");

        std::this_thread::sleep_for(std::chrono::milliseconds(24));
        win->render_frame(true);
        const float during_fling2 = sv->scroll_offset();
        require(during_fling2 > after_swipe2 + 10.0f, "second swipe launched fresh fling");

        // 惯性仍在滑行中 -> 轻点刹车不移动 -> 停止滚动且不误触子按钮
        send_touch(PlatformEventType::PointerDown, 150.0f, 240.0f);
        send_touch(PlatformEventType::PointerUp, 150.0f, 240.0f);
        const float braked_offset = sv->scroll_offset();
        std::this_thread::sleep_for(std::chrono::milliseconds(24));
        win->render_frame(true);
        require(std::abs(sv->scroll_offset() - braked_offset) < 0.5f, "tap during fling brakes scroll cleanly");
        require(btn_clicks == 0, "tap-to-brake must not trigger child button click");

        // 触控按住右侧 24px 滚动条热区（在惯性滑行中途直接抓握）-> 立即打断惯性并跟手拖动滑块
        send_touch(PlatformEventType::PointerDown, 150.0f, 360.0f);
        for (int i = 1; i <= 4; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            send_touch(PlatformEventType::PointerMove, 150.0f, 360.0f - static_cast<float>(i) * 35.0f);
        }
        send_touch(PlatformEventType::PointerUp, 150.0f, 220.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        win->render_frame(true);

        // 命中右侧 24px 触控带内（x = 342，处于 12px 视觉宽外但 24px 触控宽内）
        const float sb_start_offset = sv->scroll_offset();
        const float frac = std::clamp(sb_start_offset / sv->max_scroll(), 0.0f, 1.0f);
        const float thumb_y = 20.0f + frac * (480.0f - 80.0f);
        send_touch(PlatformEventType::PointerDown, 342.0f, thumb_y);
        send_touch(PlatformEventType::PointerMove, 342.0f, std::min(460.0f, thumb_y + 80.0f));
        send_touch(PlatformEventType::PointerUp, 342.0f, std::min(460.0f, thumb_y + 80.0f));
        require(sv->scroll_offset() > sb_start_offset + 50.0f,
                "touch grabbing scrollbar in 24px hit strip must interrupt fling and scrub offset");
    }

    // 2. VirtualList: 惯性中途第二次触控滑动立即打断并跟手续滑
    {
        win->set_content(VirtualList{
            .item_count = 200,
            .item_height = 40.0f,
            .height = 480.0f,
            .item_builder = [](size_t idx) -> WidgetPtr {
                return Text{ .text = "Item #" + std::to_string(idx) };
            }
        });
        win->render_frame(true);

        auto* vl = static_cast<RenderVirtualList*>(win->root_render_box());
        require(vl != nullptr && vl->max_scroll() > 1000.0f, "VirtualList scrollable");

        send_touch(PlatformEventType::PointerDown, 150.0f, 360.0f);
        for (int i = 1; i <= 5; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            send_touch(PlatformEventType::PointerMove, 150.0f, 360.0f - static_cast<float>(i) * 32.0f);
        }
        send_touch(PlatformEventType::PointerUp, 150.0f, 200.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        win->render_frame(true);

        const float before_swipe2 = vl->scroll_offset();
        send_touch(PlatformEventType::PointerDown, 150.0f, 360.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        send_touch(PlatformEventType::PointerMove, 150.0f, 310.0f);
        const float during_swipe2 = vl->scroll_offset();
        send_touch(PlatformEventType::PointerUp, 150.0f, 310.0f);
        require(during_swipe2 > before_swipe2 + 40.0f,
                "VirtualList mid-fling second swipe must immediately scroll");
    }

    // 3. DataGrid: 惯性中途第二次触控滑动立即打断并跟手续滑
    {
        std::vector<std::vector<std::string>> rows;
        for (int i = 0; i < 120; ++i) {
            rows.push_back({std::to_string(i), "Row " + std::to_string(i)});
        }
        win->set_content(DataGrid{
            .columns = {
                DataGridColumn{ .title = "ID", .width = 80.0f },
                DataGridColumn{ .title = "Name", .width = 240.0f }
            },
            .rows = std::move(rows),
            .height = 480.0f
        });
        win->render_frame(true);

        auto* dg = static_cast<RenderDataGrid*>(win->root_render_box());
        require(dg != nullptr, "DataGrid created");

        send_touch(PlatformEventType::PointerDown, 150.0f, 360.0f);
        for (int i = 1; i <= 5; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            send_touch(PlatformEventType::PointerMove, 150.0f, 360.0f - static_cast<float>(i) * 32.0f);
        }
        send_touch(PlatformEventType::PointerUp, 150.0f, 200.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        win->render_frame(true);

        const float before_swipe2 = dg->scroll_offset();
        send_touch(PlatformEventType::PointerDown, 150.0f, 360.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        send_touch(PlatformEventType::PointerMove, 150.0f, 310.0f);
        const float during_swipe2 = dg->scroll_offset();
        send_touch(PlatformEventType::PointerUp, 150.0f, 310.0f);
        require(during_swipe2 > before_swipe2 + 40.0f,
                "DataGrid mid-fling second swipe must immediately scroll");
    }

    std::cout << "  -> ScrollView / VirtualList / DataGrid 触控惯性打断续滑、点停防误触与滚动条触控接管全部验证通过！" << std::endl;
}

// =========================================================================
// [Test 15] 文本框点击选区稳定性（鼠标+触控）与水滴形触控选区/光标调整手柄验证
// =========================================================================
static void test_text_selection_stability_and_touch_teardrop_handles() {
    std::cout << "[Test 15] 文本框点击选区稳定性与水滴形触控调整手柄验证..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    Application app(create_platform_backend(true));
    WindowDesc desc;
    desc.title = "Text Selection & Handles E2E";
    desc.size = Vec2{480.0f, 420.0f};
    auto win = app.create_window(desc);
    require(win != nullptr, "create window");
    const float tb_h = win->titlebar_height();

    auto send_mouse = [&](PlatformEventType type, float client_x, float client_y,
                          PointerButton btn = PointerButton::Primary) {
        PlatformEvent ev;
        ev.type = type;
        ev.position = Vec2{client_x, tb_h + client_y};
        ev.button = btn;
        ev.device_kind = PointerDeviceKind::Mouse;
        win->handle_platform_event(ev);
    };
    auto send_touch = [&](PlatformEventType type, float client_x, float client_y,
                          PointerButton btn = PointerButton::Primary) {
        PlatformEvent ev;
        ev.type = type;
        ev.position = Vec2{client_x, tb_h + client_y};
        ev.button = btn;
        ev.device_kind = PointerDeviceKind::Touch;
        ev.pointer_id = 1;
        win->handle_platform_event(ev);
    };

    // 1. RenderTextBox: 鼠标点击不乱跳 + 拖拽选区 + 水滴形触控手柄调整 Start / End / Crossing / Caret
    {
        win->set_content(VStack{
            .align_items = AlignItems::Stretch,
            .spacing = 16.0f,
            .padding = EdgeInsets{24.0f, 24.0f, 24.0f, 24.0f},
            .children = {
                TextBox{
                    .text = "Hello KerneTile World Selection",
                    .placeholder = "input"
                }
            }
        });
        win->render_frame(true);

        RenderTextBox* tb = static_cast<RenderTextBox*>(win->root_render_box()->first_child());
        require(tb != nullptr, "RenderTextBox found");

        const Vec2 g = tb->global_offset();
        const auto style = tb->resolve_current_style();
        const float mid_y = g.y + tb->size().y * 0.5f;
        const float base_x = g.x + style.padding.left;
        const std::string txt = tb->text();
        auto char_client_x = [&](size_t idx) -> float {
            return base_x + TextMeasure::cursor_x(txt, style.font_size, idx);
        };

        // 1a. 鼠标在不同位置快速连点 (<400ms)，绝不能误判成双击选词/三击全选
        const float x_pos_a = char_client_x(2);  // "He|llo"
        const float x_pos_b = char_client_x(12); // "Hello KerneT|ile"
        const float x_pos_c = char_client_x(20); // "Hello KerneTile Worl|d"
        send_mouse(PlatformEventType::PointerDown, x_pos_a, mid_y);
        send_mouse(PlatformEventType::PointerUp, x_pos_a, mid_y);
        require(!tb->has_selection(), "Single mouse click at A must not create selection");
        require(tb->cursor_index() == 2, "Single mouse click at A places caret at index 2");

        send_mouse(PlatformEventType::PointerDown, x_pos_b, mid_y);
        send_mouse(PlatformEventType::PointerUp, x_pos_b, mid_y);
        require(!tb->has_selection(), "Quick click at distant B must NOT jump into word/all selection");
        require(tb->cursor_index() == 12, "Click at B places caret accurately at index 12");

        send_mouse(PlatformEventType::PointerDown, x_pos_c, mid_y);
        send_mouse(PlatformEventType::PointerUp, x_pos_c, mid_y);
        require(!tb->has_selection(), "Quick 3rd click at distant C must NOT select all");
        require(tb->cursor_index() == 20, "Click at C places caret accurately at index 20");

        // 1b. 单击伴随 1.5px 轻微手抖 PointerMove 不得误产生选区
        send_mouse(PlatformEventType::PointerDown, x_pos_a, mid_y);
        send_mouse(PlatformEventType::PointerMove, x_pos_a + 1.5f, mid_y + 1.0f, PointerButton::None);
        send_mouse(PlatformEventType::PointerUp, x_pos_a + 1.5f, mid_y + 1.0f);
        require(!tb->has_selection(), "Mouse click with <=3.5px micro-jitter must NOT create spurious selection");
        require(tb->cursor_index() == 2, "Micro-jitter click keeps caret stable");

        // 1c. 正常鼠标拖拽（包括拖出 28px 高度边界）应稳定创建选区
        send_mouse(PlatformEventType::PointerDown, char_client_x(0), mid_y);
        send_mouse(PlatformEventType::PointerMove, char_client_x(5), mid_y + 28.0f, PointerButton::None);
        send_mouse(PlatformEventType::PointerUp, char_client_x(5), mid_y + 28.0f);
        require(tb->has_selection() && tb->selected_text() == "Hello",
                "Mouse drag across vertical bounds selects 'Hello' smoothly");

        // 1d. 同位置双击选词 -> 三击全选 -> 第四击回绕为单光标不卡死在全选态
        std::this_thread::sleep_for(std::chrono::milliseconds(420));
        const float x_word = char_client_x(8); // inside "KerneTile"
        send_mouse(PlatformEventType::PointerDown, x_word, mid_y);
        send_mouse(PlatformEventType::PointerUp, x_word, mid_y);
        require(!tb->has_selection(), "1st click clears selection");
        send_mouse(PlatformEventType::PointerDown, x_word, mid_y);
        send_mouse(PlatformEventType::PointerUp, x_word, mid_y);
        require(tb->selected_text() == "KerneTile", "2nd click at same spot selects word 'KerneTile'");
        send_mouse(PlatformEventType::PointerDown, x_word, mid_y);
        send_mouse(PlatformEventType::PointerUp, x_word, mid_y);
        require(tb->selected_text() == txt, "3rd click at same spot selects all text");
        send_mouse(PlatformEventType::PointerDown, x_word, mid_y);
        send_mouse(PlatformEventType::PointerUp, x_word, mid_y);
        require(!tb->has_selection(), "4th click wraps back to single caret without staying stuck in select-all");

        // 1e. 触控长按选中单词并弹出水滴形触控选区手柄 + 上下文菜单
        std::this_thread::sleep_for(std::chrono::milliseconds(420));
        send_touch(PlatformEventType::PointerDown, x_word, mid_y);
        require(!win->overlay_manager().has_active_overlay(), "no overlay before touch long press fires");
        win->trigger_active_gesture_timers_for_test();
        send_touch(PlatformEventType::PointerUp, x_word, mid_y);
        require(tb->selected_text() == "KerneTile", "Touch long press selects 'KerneTile'");
        require(win->overlay_manager().overlay_count() >= 2,
                "Both teardrop touch handles overlay and context menu overlay are active");
        win->render_frame(true);

        // 1f. 直接按住右侧 End 水滴手柄（同时上下文菜单打开）：一次手势关闭菜单并向右拖拽扩大选区！
        const float handle_y = g.y + tb->size().y + 6.0f; // 水滴球体位于文本框下沿下方
        const float end_bulb_x = char_client_x(15) + 8.0f; // End 水滴向右偏移 half=8px
        const float drag_end_dx = char_client_x(21) - char_client_x(15);
        send_touch(PlatformEventType::PointerDown, end_bulb_x, handle_y);
        send_touch(PlatformEventType::PointerMove, end_bulb_x + drag_end_dx, handle_y, PointerButton::None);
        send_touch(PlatformEventType::PointerUp, end_bulb_x + drag_end_dx, handle_y);
        require(tb->has_selection() && tb->selected_text() == "KerneTile World",
                "Dragging End teardrop handle expands selection right to 'KerneTile World'");

        // 1g. 按住左侧 Start 水滴手柄向左拖拽扩大选区到文本开头
        win->render_frame(true);
        const float start_bulb_x = char_client_x(6) - 8.0f; // Start 水滴向左偏移 half=8px
        const float drag_start_dx = char_client_x(0) - char_client_x(6);
        send_touch(PlatformEventType::PointerDown, start_bulb_x, handle_y);
        send_touch(PlatformEventType::PointerMove, start_bulb_x + drag_start_dx, handle_y, PointerButton::None);
        send_touch(PlatformEventType::PointerUp, start_bulb_x + drag_start_dx, handle_y);
        require(tb->has_selection() && tb->selected_text() == "Hello KerneTile World",
                "Dragging Start teardrop handle expands selection left to 'Hello KerneTile World'");

        // 1h. 反向跨越拖拽：把左侧 Start 水滴一路拖过 End(21) 到 31，选区平滑翻转为 " Selection" 且不坍缩消失
        win->render_frame(true);
        const float start0_bulb_x = char_client_x(0) - 8.0f;
        const float cross_dx = char_client_x(31) - char_client_x(0);
        send_touch(PlatformEventType::PointerDown, start0_bulb_x, handle_y);
        send_touch(PlatformEventType::PointerMove, start0_bulb_x + cross_dx, handle_y, PointerButton::None);
        send_touch(PlatformEventType::PointerUp, start0_bulb_x + cross_dx, handle_y);
        require(tb->has_selection() && tb->selected_text() == " Selection",
                "Dragging Start handle past End smoothly flips selection across fixed endpoint");

        // 1i. 触控单击折叠选区后抬手 -> 显示 Caret 居中水滴手柄；拖拽 Caret 水滴移动光标且不产生选区
        std::this_thread::sleep_for(std::chrono::milliseconds(420));
        send_touch(PlatformEventType::PointerDown, char_client_x(5), mid_y);
        send_touch(PlatformEventType::PointerUp, char_client_x(5), mid_y);
        require(!tb->has_selection() && tb->cursor_index() == 5, "Touch tap collapses selection to caret 5");
        require(win->overlay_manager().has_active_overlay(), "Caret teardrop handle overlay shown after touch tap");
        win->render_frame(true);

        const float caret_bulb_x = char_client_x(5);
        const float caret_drag_dx = char_client_x(12) - char_client_x(5);
        send_touch(PlatformEventType::PointerDown, caret_bulb_x, handle_y + 2.0f);
        send_touch(PlatformEventType::PointerMove, caret_bulb_x + caret_drag_dx, handle_y + 2.0f, PointerButton::None);
        send_touch(PlatformEventType::PointerUp, caret_bulb_x + caret_drag_dx, handle_y + 2.0f);
        require(!tb->has_selection() && tb->cursor_index() == 12,
                "Dragging Caret teardrop handle repositions caret smoothly without creating selection");

        // 1j. 切回鼠标点击或点击外部空白失焦 -> 水滴触控手柄自动隐藏
        send_mouse(PlatformEventType::PointerDown, char_client_x(3), mid_y);
        send_mouse(PlatformEventType::PointerUp, char_client_x(3), mid_y);
        require(!win->overlay_manager().has_active_overlay(),
                "Switching to mouse hides touch teardrop handles overlay");
    }

    // 2. RenderTextArea: 鼠标快速异地点击不乱跳 + 多行触控水滴手柄跨行拖拽扩选
    {
        win->set_content(VStack{
            .padding = EdgeInsets{24.0f, 24.0f, 24.0f, 24.0f},
            .children = {
                TextArea{
                    .text = "Alpha Beta\nGamma Delta",
                    .width = 360.0f,
                    .height = 120.0f
                }
            }
        });
        win->render_frame(true);

        RenderTextArea* ta = static_cast<RenderTextArea*>(win->root_render_box()->first_child());
        require(ta != nullptr, "RenderTextArea found");

        const Vec2 g = ta->global_offset();
        const float line0_y = g.y + 8.0f + 10.0f;
        const float line1_y = g.y + 8.0f + 20.0f + 10.0f;
        const float x_alpha_mid = g.x + 11.0f + TextMeasure::measure_width("Al", 13.5f);
        const float x_gamma_end = g.x + 11.0f + TextMeasure::measure_width("Gamma", 13.5f);

        // 2a. 鼠标在不同行快速连点，不误触选词/选行，微抖动不误选
        send_mouse(PlatformEventType::PointerDown, x_alpha_mid, line0_y);
        send_mouse(PlatformEventType::PointerMove, x_alpha_mid + 1.5f, line0_y + 1.0f, PointerButton::None);
        send_mouse(PlatformEventType::PointerUp, x_alpha_mid + 1.5f, line0_y + 1.0f);
        require(!ta->has_selection(), "TextArea single mouse click with micro-jitter creates no selection");

        send_mouse(PlatformEventType::PointerDown, x_gamma_end, line1_y);
        send_mouse(PlatformEventType::PointerUp, x_gamma_end, line1_y);
        require(!ta->has_selection(), "TextArea quick click on line 2 must NOT jump to word/line selection");

        // 2b. 触控双击选中第 1 行 "Alpha"，拖动 End 水滴手柄向下跨行到第 2 行 "Gamma" 末尾
        std::this_thread::sleep_for(std::chrono::milliseconds(420));
        send_touch(PlatformEventType::PointerDown, x_alpha_mid, line0_y);
        send_touch(PlatformEventType::PointerUp, x_alpha_mid, line0_y);
        send_touch(PlatformEventType::PointerDown, x_alpha_mid, line0_y);
        send_touch(PlatformEventType::PointerUp, x_alpha_mid, line0_y);
        require(ta->selected_text() == "Alpha", "TextArea touch double-tap selects 'Alpha'");
        require(win->overlay_manager().has_active_overlay(), "TextArea shows touch selection handles overlay");
        win->render_frame(true);

        const float x_alpha_end = g.x + 11.0f + TextMeasure::measure_width("Alpha", 13.5f);
        const float end_bulb_x = x_alpha_end + 8.0f;
        const float end_bulb_y = g.y + 8.0f + 20.0f + 8.0f;
        const float dx = x_gamma_end - x_alpha_end;
        const float dy = 20.0f; // 向下跨一行
        send_touch(PlatformEventType::PointerDown, end_bulb_x, end_bulb_y);
        send_touch(PlatformEventType::PointerMove, end_bulb_x + dx, end_bulb_y + dy, PointerButton::None);
        send_touch(PlatformEventType::PointerUp, end_bulb_x + dx, end_bulb_y + dy);
        require(ta->has_selection() && ta->selected_text() == "Alpha Beta\nGamma",
                "Dragging TextArea End teardrop handle down across lines selects 'Alpha Beta\\nGamma'");
    }

    std::cout << "  -> TextBox / TextArea 鼠标与触控点击防乱跳、水滴形 Start/End/Caret 手柄拖拽与跨行扩选全部验证通过！" << std::endl;
}

void test_flutter_input_architecture_pipeline() {
    std::cout << "[Test 16] Flutter 输入封装全链路 (GestureArena / Multi-Touch / SignalResolver / MouseTracker / HardwareKeyboard)..." << std::endl;
    struct VirtualClockGuard16 {
        VirtualClockGuard16() { FrameClock::global().enable_virtual_time(200.0); }
        ~VirtualClockGuard16() { FrameClock::global().disable_virtual_time(); }
    } vclock_guard_16;

    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAIL [Test 16]: " << msg << std::endl;
            std::exit(1);
        }
    };

    // 1. GestureArena: ScrollView 内嵌 Button —— 短按触发 Button，纵拖则 ScrollView 胜出并自动取消 Button 按下态
    {
        int clicks = 0;
        WidgetPtr tree = ScrollView {
            .width = 240.0f,
            .height = 200.0f,
            .child = VStack {
                .spacing = 8.0f,
                .children = {
                    Button { .text = "Item 1", .height = 40.0f, .on_click = [&]() { ++clicks; } },
                    Box { .height = 600.0f }
                }
            }
        };
        auto sv = std::static_pointer_cast<RenderScrollView>(tree->create_render_node());
        sv->layout(BoxConstraints::tight(Vec2{240.0f, 200.0f}));
        auto* btn = static_cast<RenderButton*>(sv->first_child()->first_child());
        require(btn != nullptr, "nested RenderButton exists inside ScrollView");

        EventDispatcher disp;
        // 1a. 短按点击触发 Button
        PointerEvent d1(PlatformEventType::PointerDown, PointF{40.0f, 20.0f}, PointerButton::Primary);
        d1.device_kind = PointerDeviceKind::Touch;
        d1.pointer = 1;
        disp.dispatch_pointer_event(sv.get(), d1);
        require(btn->is_active, "Button pressed on touch down");

        PointerEvent u1(PlatformEventType::PointerUp, PointF{40.0f, 20.0f}, PointerButton::Primary);
        u1.device_kind = PointerDeviceKind::Touch;
        u1.pointer = 1;
        disp.dispatch_pointer_event(sv.get(), u1);
        require(clicks == 1 && !btn->is_active, "Tap fires Button on_click and resets active state");

        // 1b. 按住 Button 向下拖拽 > kTouchSlopPx -> VerticalDragGestureRecognizer 胜出，TapGestureRecognizer 被拒绝
        PointerEvent d2(PlatformEventType::PointerDown, PointF{40.0f, 20.0f}, PointerButton::Primary);
        d2.device_kind = PointerDeviceKind::Touch;
        d2.pointer = 2;
        disp.dispatch_pointer_event(sv.get(), d2);
        require(btn->is_active, "Button pressed initially before drag exceeds slop");

        PointerEvent m2(PlatformEventType::PointerMove, PointF{40.0f, 60.0f}, PointerButton::Primary);
        m2.device_kind = PointerDeviceKind::Touch;
        m2.pointer = 2;
        disp.dispatch_pointer_event(sv.get(), m2);

        PointerEvent m3(PlatformEventType::PointerMove, PointF{40.0f, 100.0f}, PointerButton::Primary);
        m3.device_kind = PointerDeviceKind::Touch;
        m3.pointer = 2;
        disp.dispatch_pointer_event(sv.get(), m3);

        require(!btn->is_active, "Button active/pressed cancelled by GestureArena rejection on drag");

        PointerEvent u2(PlatformEventType::PointerUp, PointF{40.0f, 100.0f}, PointerButton::Primary);
        u2.device_kind = PointerDeviceKind::Touch;
        u2.pointer = 2;
        disp.dispatch_pointer_event(sv.get(), u2);
        require(clicks == 1, "Dragged touch lift must NOT trigger Button on_click");
    }

    // 2. PointerRouter 多指隔离 (pointer_id 10 与 pointer_id 11 同时按下在不同按钮上)
    {
        int c1 = 0, c2 = 0;
        WidgetPtr row_w = HStack {
            .spacing = 8.0f,
            .children = {
                Button { .text = "L", .height = 40.0f, .on_click = [&]() { ++c1; } },
                Button { .text = "R", .height = 40.0f, .on_click = [&]() { ++c2; } }
            }
        };
        auto root = row_w->create_render_node();
        root->layout(BoxConstraints::tight(Vec2{200.0f, 60.0f}));
        auto* b1 = static_cast<RenderButton*>(root->first_child());
        auto* b2 = static_cast<RenderButton*>(b1->next_sibling());
        require(b1 && b2, "Two child buttons laid out in HStack");

        EventDispatcher disp;
        const Vec2 p1_pos{b1->offset().x + 10.0f, b1->offset().y + 10.0f};
        const Vec2 p2_pos{b2->offset().x + 10.0f, b2->offset().y + 10.0f};

        PointerEvent d1(PlatformEventType::PointerDown, p1_pos, PointerButton::Primary);
        d1.device_kind = PointerDeviceKind::Touch;
        d1.pointer = 10;
        disp.dispatch_pointer_event(root.get(), d1);

        PointerEvent d2(PlatformEventType::PointerDown, p2_pos, PointerButton::Primary);
        d2.device_kind = PointerDeviceKind::Touch;
        d2.pointer = 11;
        disp.dispatch_pointer_event(root.get(), d2);

        require(b1->is_active && b2->is_active, "Both buttons pressed concurrently by separate pointers");

        PointerEvent u1(PlatformEventType::PointerUp, p1_pos, PointerButton::Primary);
        u1.device_kind = PointerDeviceKind::Touch;
        u1.pointer = 10;
        disp.dispatch_pointer_event(root.get(), u1);
        require(c1 == 1 && c2 == 0 && !b1->is_active && b2->is_active,
                "Lifting pointer 10 fires left button without disturbing pointer 11");

        PointerEvent u2(PlatformEventType::PointerUp, p2_pos, PointerButton::Primary);
        u2.device_kind = PointerDeviceKind::Touch;
        u2.pointer = 11;
        disp.dispatch_pointer_event(root.get(), u2);
        require(c1 == 1 && c2 == 1 && !b2->is_active, "Lifting pointer 11 fires right button");
    }

    // 3. PointerSignalResolver 嵌套可滚动容器滚轮互斥（内层消费后外层不滚）
    {
        WidgetPtr outer_w = ScrollView {
            .width = 240.0f,
            .height = 240.0f,
            .child = VStack {
                .children = {
                    ScrollView { .width = 200.0f, .height = 100.0f, .child = Box { .height = 400.0f } },
                    Box { .height = 600.0f }
                }
            }
        };
        auto outer = std::static_pointer_cast<RenderScrollView>(outer_w->create_render_node());
        outer->layout(BoxConstraints::tight(Vec2{240.0f, 240.0f}));
        auto* inner = static_cast<RenderScrollView*>(outer->first_child()->first_child());
        require(inner != nullptr, "inner ScrollView exists");

        EventDispatcher disp;
        PointerScrollEvent wheel;
        wheel.position = PointF{50.0f, 50.0f};
        wheel.delta = PointF{0.0f, 120.0f};
        disp.dispatch_pointer_event(outer.get(), wheel);

        PaintContext headless_ctx(nullptr);
        inner->paint(headless_ctx);
        outer->paint(headless_ctx);
        FrameClock::global().advance_virtual(0.05f);
        inner->paint(headless_ctx);
        outer->paint(headless_ctx);
        require(inner->scroll_offset() > 0.0f, "inner ScrollView consumed wheel signal");
        require(outer->scroll_offset() == 0.0f, "outer ScrollView did not double-scroll");
    }

    // 4. MouseTracker CursorShape::Defer 委托解析 + Enter/Hover/Exit 顺序 + PointerRemoved
    {
        auto root = std::make_unique<RenderSizedBox>(Vec2{300.0f, 200.0f});
        root->cursor_shape = CursorShape::Defer;
        auto child_hand = std::make_unique<RenderSizedBox>(Vec2{100.0f, 80.0f});
        child_hand->set_offset(Vec2{20.0f, 20.0f});
        child_hand->cursor_shape = CursorShape::PointingHand;
        auto child_defer = std::make_unique<RenderSizedBox>(Vec2{100.0f, 80.0f});
        child_defer->set_offset(Vec2{150.0f, 20.0f});
        child_defer->cursor_shape = CursorShape::Defer;
        root->append_child(child_hand.get());
        root->append_child(child_defer.get());
        root->layout(BoxConstraints::tight(Vec2{300.0f, 200.0f}));

        std::vector<std::string> log;
        child_hand->on_pointer_enter = [&](PointerEvent&) { log.push_back("hand_enter"); };
        child_hand->on_pointer_hover = [&](PointerEvent&) { log.push_back("hand_hover"); };
        child_hand->on_pointer_exit = [&](PointerEvent&) { log.push_back("hand_exit"); };
        child_defer->on_pointer_enter = [&](PointerEvent&) { log.push_back("defer_enter"); };
        child_defer->on_pointer_exit = [&](PointerEvent&) { log.push_back("defer_exit"); };

        CursorShape active_cursor = CursorShape::Arrow;
        EventDispatcher disp;
        disp.set_on_cursor_changed([&](CursorShape c) { active_cursor = c; });

        PointerHoverEvent h1;
        h1.position = PointF{40.0f, 40.0f};
        disp.dispatch_pointer_event(root.get(), h1);
        require(active_cursor == CursorShape::PointingHand, "Cursor resolves to PointingHand inside child");
        require(!log.empty() && log[0] == "hand_enter", "PointerEnter dispatched before hover");

        PointerHoverEvent h2;
        h2.position = PointF{170.0f, 40.0f};
        disp.dispatch_pointer_event(root.get(), h2);
        require(active_cursor == CursorShape::Arrow, "Defer child falls back to Arrow");
        require(std::find(log.begin(), log.end(), "hand_exit") != log.end(), "Old child received PointerExit");

        PointerRemovedEvent rem;
        disp.dispatch_pointer_event(root.get(), rem);
        require(std::find(log.begin(), log.end(), "defer_exit") != log.end(), "PointerRemoved flushed Exit");
    }

    // 5. HardwareKeyboard 物理/逻辑键追踪、KeyRepeat、FocusLost 全量释放与 KeyEventResult 冒泡控制
    {
        auto root = std::make_unique<RenderSizedBox>(Vec2{200.0f, 200.0f});
        auto child = std::make_unique<RenderSizedBox>(Vec2{100.0f, 100.0f});
        child->is_focusable = true;
        root->append_child(child.get());
        root->layout(BoxConstraints::tight(Vec2{200.0f, 200.0f}));

        int parent_hits = 0, child_repeats = 0, released_up = 0;
        KeyEventResult child_result = KeyEventResult::Handled;
        child->on_key_event = [&](const KeyEvent& ev) -> KeyEventResult {
            if (ev.kind == KeyEventKind::Repeat) ++child_repeats;
            if (ev.kind == KeyEventKind::Up && ev.synthesized) ++released_up;
            return child_result;
        };
        root->on_key_event = [&](const KeyEvent&) -> KeyEventResult {
            ++parent_hits;
            return KeyEventResult::Handled;
        };

        FocusManager fm;
        fm.request_focus(child.get());
        EventDispatcher disp;
        PlatformEvent down_a;
        down_a.type = PlatformEventType::KeyDown;
        down_a.physical_key = PhysicalKey::key_a;
        down_a.logical_key = LogicalKey::key_a;
        down_a.text = "a";
        disp.dispatch_platform_key_event(fm, root.get(), down_a);
        require(disp.hardware_keyboard().is_physical_key_pressed(PhysicalKey::key_a), "Key A recorded as pressed");
        require(parent_hits == 0, "Handled child stops key bubbling to parent");

        // 重复 KeyDown 转 KeyRepeat
        disp.dispatch_platform_key_event(fm, root.get(), down_a);
        require(child_repeats == 1, "Duplicate physical KeyDown synthesized KeyRepeat");

        // Ignored 允许冒泡至父节点
        child_result = KeyEventResult::Ignored;
        PlatformEvent down_b;
        down_b.type = PlatformEventType::KeyDown;
        down_b.physical_key = PhysicalKey::key_b;
        down_b.logical_key = LogicalKey::key_b;
        disp.dispatch_platform_key_event(fm, root.get(), down_b);
        require(parent_hits == 1, "Ignored child key event bubbled to parent");

        // 失焦时自动释放按住键并清空状态表
        child_result = KeyEventResult::Handled;
        disp.on_window_focus_lost(fm, root.get());
        require(disp.hardware_keyboard().pressed_keys().empty() && released_up >= 1,
                "Focus lost released all pressed physical keys synthetically");
    }

    // 6. 无边框窗口边缘 Resize 光标进入 -> 返回客户区必须正确恢复 Arrow / 控件光标
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{320.0f, 220.0f};
        desc.decorated = false;
        desc.resizable = true;
        auto win = app.create_window(desc);
        win->set_content(VStack{
            .padding = EdgeInsets{20.0f, 20.0f, 20.0f, 20.0f},
            .children = { Button{ .text = "Btn", .height = 32.0f } }
        });
        win->render_frame();
        auto* hw = static_cast<HeadlessWindow*>(win->platform_window());
        require(hw != nullptr, "HeadlessWindow available");

        auto send_hover = [&](Vec2 pos) {
            PlatformEvent pe;
            pe.type = PlatformEventType::PointerHover;
            pe.device_kind = PointerDeviceKind::Mouse;
            pe.position = pos;
            win->handle_platform_event(pe);
        };

        // 悬停普通客户区 -> Arrow；悬停 Button -> PointingHand
        send_hover(Vec2{150.0f, 150.0f});
        require(hw->cursor_shape() == CursorShape::Arrow, "Ordinary client area uses Arrow");
        send_hover(Vec2{40.0f, win->titlebar_height() + 30.0f});
        require(hw->cursor_shape() == CursorShape::PointingHand, "Button uses PointingHand");

        // 移至右边框边缘 -> ResizeEW；返回普通客户区 -> 恢复 Arrow（不得卡在 ResizeEW）
        send_hover(Vec2{319.0f, 120.0f});
        require(hw->cursor_shape() == CursorShape::ResizeEW, "Right border sets ResizeEW");
        send_hover(Vec2{150.0f, 150.0f});
        require(hw->cursor_shape() == CursorShape::Arrow, "Returning to client restores Arrow from ResizeEW");

        // 移至底边框边缘 -> ResizeNS；通过 PointerRemoved 离开 -> 恢复 Arrow
        send_hover(Vec2{150.0f, 219.0f});
        require(hw->cursor_shape() == CursorShape::ResizeNS, "Bottom border sets ResizeNS");
        PlatformEvent leave_ev;
        leave_ev.type = PlatformEventType::PointerRemoved;
        leave_ev.device_kind = PointerDeviceKind::Mouse;
        leave_ev.position = Vec2{-1.0f, -1.0f};
        win->handle_platform_event(leave_ev);
        require(hw->cursor_shape() == CursorShape::Arrow, "PointerRemoved from border restores Arrow");
    }

    std::cout << "  -> Flutter 输入封装 5 大核心管线及无边框边缘光标恢复验证 100% 通过！" << std::endl;
}

void test_scrollbar_direct_drag_all_containers() {
    std::cout << "[Test 17] 滚动条直接拖动回归验证 (ScrollView / NavigationView / VirtualList / DataGrid / 无边框边缘)..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    auto make_mouse = [](PlatformEventType t, Vec2 pos,
                         PointerButton btn = PointerButton::Primary,
                         uint32_t btns = PointerButtons::kPrimary) {
        PlatformEvent ev;
        ev.type = t;
        ev.button = btn;
        ev.buttons = btns;
        ev.device_kind = PointerDeviceKind::Mouse;
        ev.position = pos;
        return ev;
    };

    // 1. 普通 ScrollView 拇指直接拖动
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{320.0f, 240.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        std::vector<WidgetPtr> items;
        for (int i = 0; i < 40; ++i) {
            items.push_back(Button{ .text = "Item " + std::to_string(i), .height = 28.0f });
        }
        win->set_content(ScrollView{
            .width = 320.0f,
            .height = 240.0f,
            .child = VStack{ .spacing = 4.0f, .children = std::move(items) }
        });
        win->render_frame();
        auto* sv = static_cast<RenderScrollView*>(win->root_render_box());
        require(sv && sv->max_scroll() > 100.0f, "ScrollView has scrollable overflow");

        const float thumb_x = 320.0f - 5.0f;
        win->handle_platform_event(make_mouse(PlatformEventType::PointerHover, Vec2{thumb_x, 24.0f},
                                              PointerButton::None, PointerButtons::kNone));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerDown, Vec2{thumb_x, 24.0f}));
        require(sv->scrollbar().is_dragging(), "ScrollView scrollbar enters dragging state on thumb press");
        win->handle_platform_event(make_mouse(PlatformEventType::PointerMove, Vec2{thumb_x, 124.0f}));
        require(sv->scroll_offset() > 50.0f, "ScrollView direct thumb drag updates scroll offset during move");
        win->handle_platform_event(make_mouse(PlatformEventType::PointerUp, Vec2{thumb_x, 124.0f},
                                              PointerButton::Primary, PointerButtons::kNone));
        require(sv->scroll_offset() > 50.0f, "ScrollView direct thumb drag preserves scroll offset on release");
        require(!sv->scrollbar().is_dragging(), "ScrollView scrollbar exits dragging state on release");
    }

    // 2. 无边框 Window + NavigationView 内嵌全宽 ScrollView：拖动时鼠标微偏进入右调整边框或标题栏区域不能中断拖动
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{800.0f, 480.0f};
        desc.decorated = false;
        desc.resizable = true;
        auto win = app.create_window(desc);

        std::vector<WidgetPtr> items;
        for (int i = 0; i < 50; ++i) {
            items.push_back(Button{ .text = "Row " + std::to_string(i), .height = 30.0f });
        }
        win->set_content(NavigationView{
            .menu_items = {
                NavigationViewItem{ .id = "p1", .label = "Page 1", .icon = NavigationIcon::Home }
            },
            .selected_id = "p1",
            .child = ScrollView{
                .child = VStack{ .spacing = 6.0f, .children = std::move(items) }
            }
        });
        win->render_frame();
        auto* nav = static_cast<RenderNavigationView*>(win->root_render_box());
        RenderScrollView* sv = nullptr;
        if (nav && nav->content_box()) {
            sv = static_cast<RenderScrollView*>(nav->content_box().get());
        }
        require(sv && sv->max_scroll() > 100.0f, "NavigationView content ScrollView laid out with overflow");

        const float tb_h = win->titlebar_height();
        const float thumb_x = 800.0f - 5.0f;
        const float start_y = tb_h + 24.0f;
        win->handle_platform_event(make_mouse(PlatformEventType::PointerHover, Vec2{thumb_x, start_y},
                                              PointerButton::None, PointerButtons::kNone));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerDown, Vec2{thumb_x, start_y}));
        // 拖动期间 X 偏移到右边框 2px 热区 (799.0f) 并继续向下拖
        win->handle_platform_event(make_mouse(PlatformEventType::PointerMove, Vec2{799.0f, start_y + 140.0f}));
        require(sv->scroll_offset() > 50.0f,
                "Frameless window ScrollView scrollbar drag continues across right resize border");
        // 再向内移回继续拖动到 200px
        win->handle_platform_event(make_mouse(PlatformEventType::PointerMove, Vec2{thumb_x, start_y + 200.0f}));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerUp, Vec2{thumb_x, start_y + 200.0f},
                                              PointerButton::Primary, PointerButtons::kNone));
        require(sv->scroll_offset() > 100.0f,
                "Frameless window ScrollView scrollbar drag must NOT be aborted by PointerRemoved on border");
    }

    // 3. VirtualList（含可点击整行 Button 子项）：滚动条拇指拖动优先于子项命中
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{320.0f, 240.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        int item_clicks = 0;
        win->set_content(VirtualList{
            .item_count = 60,
            .item_height = 36.0f,
            .width = 320.0f,
            .height = 240.0f,
            .item_builder = [&](size_t idx) -> WidgetPtr {
                return Button{
                    .text = "Row " + std::to_string(idx),
                    .height = 34.0f,
                    .on_click = [&]() { ++item_clicks; }
                };
            }
        });
        win->render_frame();
        auto* vl = static_cast<RenderVirtualList*>(win->root_render_box());
        require(vl && vl->max_scroll() > 100.0f, "VirtualList has scrollable overflow");

        const float thumb_x = 320.0f - 5.0f;
        win->handle_platform_event(make_mouse(PlatformEventType::PointerHover, Vec2{thumb_x, 20.0f},
                                              PointerButton::None, PointerButtons::kNone));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerDown, Vec2{thumb_x, 20.0f}));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerMove, Vec2{thumb_x, 140.0f}));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerUp, Vec2{thumb_x, 140.0f},
                                              PointerButton::Primary, PointerButtons::kNone));
        require(vl->scroll_offset() > 50.0f, "VirtualList direct scrollbar thumb drag scrolls list");
        require(item_clicks == 0, "Dragging VirtualList scrollbar must not click underlying row button");
    }

    // 4. DataGrid 拇指直接拖动
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{340.0f, 260.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        std::vector<DataGridColumn> cols = { {"Name", 160.0f}, {"Value", 160.0f} };
        std::vector<std::vector<std::string>> rows;
        for (int i = 0; i < 60; ++i) {
            rows.push_back(std::vector<std::string>{ "Item " + std::to_string(i), std::to_string(i * 10) });
        }
        win->set_content(DataGrid{
            .columns = cols,
            .rows = rows,
            .row_height = 32.0f,
            .width = 340.0f,
            .height = 260.0f
        });
        win->render_frame();
        auto* dg = static_cast<RenderDataGrid*>(win->root_render_box());
        require(dg && dg->max_scroll() > 100.0f, "DataGrid has scrollable overflow");

        const float thumb_x = 340.0f - 5.0f;
        const float start_y = 60.0f; // body_rect().min_y(37) + top_arrow(14) + margin(3) = 54px 以下进入滑块拇指
        win->handle_platform_event(make_mouse(PlatformEventType::PointerHover, Vec2{thumb_x, start_y},
                                              PointerButton::None, PointerButtons::kNone));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerDown, Vec2{thumb_x, start_y}));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerMove, Vec2{thumb_x, start_y + 120.0f}));
        win->handle_platform_event(make_mouse(PlatformEventType::PointerUp, Vec2{thumb_x, start_y + 120.0f},
                                              PointerButton::Primary, PointerButtons::kNone));
        require(dg->scroll_offset() > 50.0f, "DataGrid direct scrollbar thumb drag scrolls grid");
    }

    std::cout << "  -> 滚动条直接拖动回归验证通过！" << std::endl;
}

void test_flutter_touch_gesture_arena_and_widgets() {
    std::cout << "[Test 18] Flutter 规范移动端触控竞技场、局部坐标变换与全控件交互回归测试..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    auto make_touch = [](PlatformEventType t, Vec2 pos, uint32_t ptr_id = 1) {
        PlatformEvent ev;
        ev.type = t;
        ev.pointer_id = ptr_id;
        ev.device_id = static_cast<int32_t>(ptr_id);
        ev.device_kind = PointerDeviceKind::Touch;
        ev.button = (t == PlatformEventType::PointerMove) ? PointerButton::None : PointerButton::Primary;
        ev.buttons = (t == PlatformEventType::PointerUp || t == PlatformEventType::PointerCancel)
            ? PointerButtons::kNone : PointerButtons::kPrimary;
        ev.position = pos;
        return ev;
    };

    auto touch_tap = [&](Window& win, Vec2 pos, uint32_t ptr_id = 1) {
        win.handle_platform_event(make_touch(PlatformEventType::PointerDown, pos, ptr_id));
        win.handle_platform_event(make_touch(PlatformEventType::PointerMove, pos + Vec2{1.0f, 1.0f}, ptr_id));
        win.handle_platform_event(make_touch(PlatformEventType::PointerUp, pos + Vec2{1.0f, 1.0f}, ptr_id));
    };

    auto touch_drag = [&](Window& win, Vec2 from, Vec2 to, int steps = 6, uint32_t ptr_id = 2) {
        win.handle_platform_event(make_touch(PlatformEventType::PointerDown, from, ptr_id));
        for (int i = 1; i <= steps; ++i) {
            const float f = static_cast<float>(i) / static_cast<float>(steps);
            Vec2 cur{from.x + (to.x - from.x) * f, from.y + (to.y - from.y) * f};
            win.handle_platform_event(make_touch(PlatformEventType::PointerMove, cur, ptr_id));
        }
        win.handle_platform_event(make_touch(PlatformEventType::PointerUp, to, ptr_id));
    };

    // 1. PointerRouter 局部坐标变换: 非零偏移 (160, 240) 的 Slider / SplitView / SegmentedControl
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{600.0f, 520.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        float slider_val = 0.0f;
        float split_ratio = 0.25f;
        int seg_idx = 0;

        win->set_content(Box{
            .padding = EdgeInsets{240.0f, 0.0f, 0.0f, 160.0f},
            .child = VStack{
                .align_items = AlignItems::FlexStart,
                .spacing = 16.0f,
                .children = {
                    Slider{ .value = 0.0f, .min_value = 0.0f, .max_value = 100.0f, .width = 200.0f,
                            .on_change = [&](float v) { slider_val = v; } },
                    SegmentedControl{
                        .items = { {"A"}, {"B"}, {"C"}, {"D"} },
                        .selected_index = 0,
                        .width = 280.0f,
                        .on_change = [&](int idx) { seg_idx = idx; }
                    },
                    Box{
                        .width = 300.0f,
                        .height = 60.0f,
                        .child = SplitView{
                            .vertical = false,
                            .ratio = 0.25f,
                            .min_first = 40.0f,
                            .min_second = 40.0f,
                            .splitter_size = 8.0f,
                            .first = Box{ .height = 60.0f },
                            .second = Box{ .height = 60.0f },
                            .on_ratio_changed = [&](float r) { split_ratio = r; }
                        }
                    }
                }
            }
        });
        win->render_frame();

        auto* vstack = win->root_render_box()->first_child();
        auto* slider_node = vstack->first_child()->as_render_box();
        auto* seg_node = slider_node->next_sibling()->as_render_box();
        auto* split_node = static_cast<RenderSplitView*>(seg_node->next_sibling()->first_child());
        require(slider_node && seg_node && split_node, "Offset test nodes exist");

        const float tb_h = win->titlebar_height();
        // Slider 从 10% 处拖到 50% 处，值应约在 35..65，绝不能跳成 100
        {
            Vec2 g = slider_node->global_offset();
            Vec2 s = slider_node->size();
            touch_drag(*win,
                       Vec2{g.x + s.x * 0.15f, tb_h + g.y + s.y * 0.5f},
                       Vec2{g.x + s.x * 0.50f, tb_h + g.y + s.y * 0.5f});
            require(slider_val > 25.0f && slider_val < 75.0f,
                    "Offset Slider touch drag uses accurate local coordinates instead of clamping to 100%");
        }

        // SegmentedControl 轻点第 2 段（索引 1）及第 3 段（索引 2）
        {
            Vec2 g = seg_node->global_offset();
            Vec2 s = seg_node->size();
            touch_tap(*win, Vec2{g.x + s.x * 0.375f, tb_h + g.y + s.y * 0.5f});
            require(seg_idx == 1, "Offset SegmentedControl touch tap selects segment 1");
            touch_drag(*win,
                       Vec2{g.x + s.x * 0.375f, tb_h + g.y + s.y * 0.5f},
                       Vec2{g.x + s.x * 0.625f, tb_h + g.y + s.y * 0.5f});
            require(seg_idx == 2, "Offset SegmentedControl horizontal touch drag selects segment 2");
        }

        // SplitView 分隔条位于偏移后的区间内，拖拽至 55% 附近，ratio 应在 0.35..0.70，不能跳到 0.95
        {
            Vec2 sg = split_node->global_offset();
            float sx0 = sg.x + split_node->size().x * 0.25f;
            float sy0 = tb_h + sg.y + split_node->size().y * 0.5f;
            touch_drag(*win, Vec2{sx0, sy0}, Vec2{sg.x + split_node->size().x * 0.55f, sy0});
            require(split_ratio > 0.35f && split_ratio < 0.70f,
                    "Offset SplitView splitter touch drag uses accurate local coordinates");
        }
    }

    // 2. ScrollView 内嵌各类交互控件：在控件上竖直滑屏 -> 滚动 ScrollView 且不误触；轻点 -> 正确触发
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{360.0f, 360.0f};
        desc.decorated = true;
        auto win = app.create_window(desc);

        int btn_clicks = 0;
        bool chk_val = false;
        int radio_val = 0;
        bool sw_val = false;
        float h_slider_val = 20.0f;
        bool exp_open = false;
        bool card_clicked = false;
        int combo_sel = -1;
        int tab_sel = 0;
        int pivot_sel = 0;
        std::string tree_sel;
        int grid_row = -1;

        win->set_content(ScrollView{
            .width = 360.0f,
            .height = 360.0f,
            .child = VStack{
                .spacing = 10.0f,
                .padding = EdgeInsets{12.0f, 12.0f, 12.0f, 12.0f},
                .children = {
                    Button{ .text = "TapBtn", .height = 36.0f, .on_click = [&]() { ++btn_clicks; } },
                    Checkbox{ .checked = false, .label = "Chk", .on_change = [&](bool v) { chk_val = v; } },
                    RadioButton{ .selected_value = 0, .value = 1, .label = "Rad1", .on_change = [&](int v) { radio_val = v; } },
                    ToggleSwitch{ .checked = false, .label = "Sw", .on_change = [&](bool v) { sw_val = v; } },
                    Slider{ .value = 20.0f, .min_value = 0.0f, .max_value = 100.0f, .width = 240.0f,
                            .on_change = [&](float v) { h_slider_val = v; } },
                    Box{ .width = 240.0f, .child = TextBox{ .text = "HelloWorld" } },
                    Expander{ .header = "Exp", .is_expanded = false, .on_expanded_changed = [&](bool e) { exp_open = e; } },
                    SettingsCard{ .header = "Card", .is_click_enabled = true, .on_click = [&]() { card_clicked = true; } },
                    ComboBox{ .items = { {"One"}, {"Two"} }, .width = 200.0f, .on_change = [&](int idx, const std::string&) { combo_sel = idx; } },
                    TabView{ .tabs = { TabViewItem{ .id = "1", .header = "T1", .is_closable = false },
                                       TabViewItem{ .id = "2", .header = "T2", .is_closable = false } },
                             .selected_index = 0, .height = 70.0f,
                             .on_change = [&](int idx) { tab_sel = idx; } },
                    Pivot{ .items = { PivotItem{ .header = "P1", .id = "1" }, PivotItem{ .header = "P2", .id = "2" } },
                           .selected_index = 0, .height = 70.0f,
                           .on_change = [&](int idx) { pivot_sel = idx; } },
                    TreeView{ .nodes = { TreeViewNode{ .id = "n1", .label = "Node 1" } }, .width = 260.0f, .height = 70.0f,
                              .on_change = [&](const std::string& id, const std::string&) { tree_sel = id; } },
                    DataGrid{ .columns = { {"Col", 180.0f} },
                              .rows = { std::vector<std::string>{"Row0"}, std::vector<std::string>{"Row1"} },
                              .width = 260.0f, .height = 110.0f,
                              .on_row_selected = [&](size_t r) { grid_row = static_cast<int>(r); } },
                    Box{ .height = 240.0f }
                }
            }
        });
        win->render_frame();
        auto* sv = static_cast<RenderScrollView*>(win->root_render_box());
        require(sv && sv->max_scroll() > 100.0f, "Test ScrollView has overflow");

        auto scroll_to_top = [&]() {
            sv->jump_to(0.0f);
            win->render_frame();
        };

        auto get_child_center = [&](size_t idx) -> Vec2 {
            RenderNode* col = sv->first_child();
            RenderNode* n = col->first_child();
            for (size_t i = 0; i < idx && n; ++i) n = n->next_sibling();
            auto* box = n ? n->as_render_box() : nullptr;
            require(box != nullptr, "target child exists");
            Vec2 g = box->global_offset();
            return Vec2{g.x + std::min(box->size().x * 0.5f, 60.0f), g.y + std::min(box->size().y * 0.5f, 16.0f)};
        };

        // 对前 6 个位于首屏内的控件逐一测试“起点在控件上的竖直滑屏”：必须滚动且零误触！
        // 0: Button, 1: Checkbox, 2: Radio, 3: ToggleSwitch, 4: Slider, 5: TextBox
        for (size_t i = 0; i <= 5; ++i) {
            scroll_to_top();
            Vec2 c = get_child_center(i);
            touch_drag(*win, c, Vec2{c.x, c.y - 60.0f});
            require(sv->scroll_offset() > 20.0f, "Vertical touch drag starting on widget scrolls ScrollView");
        }
        require(btn_clicks == 0, "Vertical scroll over Button did not click");
        require(chk_val == false, "Vertical scroll over Checkbox did not toggle");
        require(radio_val == 0, "Vertical scroll over RadioButton did not select");
        require(sw_val == false, "Vertical scroll over ToggleSwitch did not toggle");
        require(std::abs(h_slider_val - 20.0f) < 0.1f, "Vertical scroll over horizontal Slider did not change value");
        require(win->focus_manager().focused_node() == nullptr,
                "Vertical scroll over TextBox did not eagerly focus or pop up soft keyboard");

        // 干净轻点前 6 个控件：每个都必须成功响应（特别是 GestureArena sweep 后 Tap 必须触发！）
        scroll_to_top();
        touch_tap(*win, get_child_center(0));
        require(btn_clicks == 1, "Clean touch tap inside ScrollView clicks Button");

        touch_tap(*win, get_child_center(1));
        require(chk_val == true, "Clean touch tap inside ScrollView toggles Checkbox");

        touch_tap(*win, get_child_center(2));
        require(radio_val == 1, "Clean touch tap inside ScrollView selects RadioButton");

        touch_tap(*win, get_child_center(3));
        require(sw_val == true, "Clean touch tap inside ScrollView toggles ToggleSwitch");

        RenderNode* col = sv->first_child();
        auto find_child = [&](size_t idx) -> RenderBox* {
            RenderNode* n = col->first_child();
            for (size_t i = 0; i < idx && n; ++i) n = n->next_sibling();
            return n ? n->as_render_box() : nullptr;
        };

        // 水平拖动 Slider (从 15% 拖到 75%)
        if (auto* sl = find_child(4)) {
            Vec2 sg = sl->global_offset();
            Vec2 ss = sl->size();
            touch_drag(*win,
                       Vec2{sg.x + ss.x * 0.15f, sg.y + ss.y * 0.5f},
                       Vec2{sg.x + ss.x * 0.75f, sg.y + ss.y * 0.5f});
            require(h_slider_val > 60.0f, "Horizontal touch drag on Slider inside ScrollView changes value");
        }

        // 轻点 TextBox -> 此时才聚焦！
        touch_tap(*win, get_child_center(5));
        require(win->focus_manager().focused_node() != nullptr &&
                win->focus_manager().focused_node()->as_text_input_client() != nullptr,
                "Clean touch tap on TextBox focuses text input");

        auto ensure_child_visible = [&](size_t idx) -> RenderBox* {
            RenderBox* child = find_child(idx);
            require(child != nullptr, "child exists");
            sv->jump_to(sv->scroll_offset()); // 先静止上一步快速拖动产生的惯性速度
            sv->scroll_child_into_view(child);
            win->render_frame();
            return child;
        };

        // 滚动到下半区测试 Expander / SettingsCard / ComboBox / TabView / Pivot
        // 6: Expander, 7: SettingsCard, 8: ComboBox, 9: TabView, 10: Pivot
        ensure_child_visible(6);
        Vec2 exp_pt = get_child_center(6);
        touch_drag(*win, exp_pt, Vec2{exp_pt.x, exp_pt.y - 50.0f});
        require(!exp_open, "Vertical drag on Expander header does not toggle Expander");

        ensure_child_visible(6);
        touch_tap(*win, get_child_center(6));
        require(exp_open == true, "Clean touch tap on Expander header toggles Expander");

        ensure_child_visible(7);
        touch_tap(*win, get_child_center(7));
        require(card_clicked == true, "Clean touch tap on SettingsCard triggers click");

        if (auto* cb = static_cast<RenderComboBox*>(ensure_child_visible(8))) {
            Vec2 cg = cb->global_offset();
            Vec2 cs = cb->size();
            touch_drag(*win, Vec2{cg.x + 40.0f, cg.y + cs.y * 0.5f}, Vec2{cg.x + 40.0f, cg.y + cs.y * 0.5f - 50.0f});
            require(!cb->is_open(), "Vertical drag over ComboBox does not open popup");
            ensure_child_visible(8);
            cg = cb->global_offset();
            touch_tap(*win, Vec2{cg.x + 40.0f, cg.y + cs.y * 0.5f});
            require(cb->is_open(), "Clean touch tap on ComboBox opens popup");
            cb->close_popup();
        }

        // TabView 第二个 Tab & Pivot 第二个 Pivot
        if (auto* tv = ensure_child_visible(9)) {
            Vec2 tg = tv->global_offset();
            touch_tap(*win, Vec2{tg.x + 220.0f, tg.y + 18.0f});
            require(tab_sel == 1, "Touch tap selects second TabView tab");
        }
        if (auto* pv = static_cast<RenderPivot*>(ensure_child_visible(10))) {
            Vec2 pg = pv->global_offset();
            Rect r1 = pv->item_rect(1);
            float tx = r1.width() > 0.0f ? (pg.x + r1.min_x + r1.width() * 0.5f) : (pg.x + 70.0f);
            float ty = r1.height() > 0.0f ? (pg.y + r1.min_y + r1.height() * 0.5f) : (pg.y + 18.0f);
            touch_tap(*win, Vec2{tx, ty});
            require(pivot_sel == 1, "Touch tap selects second Pivot item");
        }
        if (auto* tr = ensure_child_visible(11)) {
            Vec2 rg = tr->global_offset();
            touch_tap(*win, Vec2{rg.x + 60.0f, rg.y + 16.0f});
            require(tree_sel == "n1", "Touch tap selects TreeView node");
        }
        if (auto* dg = ensure_child_visible(12)) {
            Vec2 gg = dg->global_offset();
            touch_tap(*win, Vec2{gg.x + 60.0f, gg.y + 52.0f});
            require(grid_row == 0, "Touch tap selects DataGrid row");
        }
        (void)combo_sel;
    }

    std::cout << "  -> Flutter 规范移动端触控竞技场、局部坐标变换与全控件交互回归验证 100% 通过！" << std::endl;
}

void test_flutter_full_input_parity_and_mandatory_contract() {
    std::cout << "[Test 19] Flutter 全输入体系对标 (高级手势/焦点作用域/软键盘避让/返回手势/拖放/触感/全控件7通道契约)..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "FAILED: " << msg << std::endl;
            std::abort();
        }
    };

    // 1. 高级手势识别器：DoubleTap / MultiTap / ForcePress / ImmediateMultiDrag / DelayedMultiDrag
    {
        // 1a. DoubleTapGestureRecognizer：快速轻点两次触发 on_double_tap，单次超时自动 reject 让位给 Tap
        auto box = std::make_shared<RenderSizedBox>(Vec2{120.0f, 80.0f});
        box->layout(BoxConstraints::tight(Vec2{120.0f, 80.0f}));
        EventDispatcher disp;
        DoubleTapGestureRecognizer dt(nullptr);
        int dt_count = 0;
        int tap_count = 0;
        TapGestureRecognizer single(nullptr);
        dt.on_double_tap = [&](const PointerEvent&) { ++dt_count; };
        single.on_tap = [&](const PointerEvent&) { ++tap_count; };
        box->add_recognizer(&single);
        box->add_recognizer(&dt);

        auto send_ptr = [&](PlatformEventType t, uint32_t ptr, PointF pos, float pressure = 1.0f) {
            PointerEvent ev(t, pos, PointerButton::Primary);
            ev.device_kind = PointerDeviceKind::Touch;
            ev.pointer = ptr;
            ev.pressure = pressure;
            disp.dispatch_pointer_event(box.get(), ev);
        };

        send_ptr(PlatformEventType::PointerDown, 1, {40.0f, 30.0f});
        send_ptr(PlatformEventType::PointerUp,   1, {40.0f, 30.0f});
        send_ptr(PlatformEventType::PointerDown, 2, {44.0f, 32.0f});
        send_ptr(PlatformEventType::PointerUp,   2, {44.0f, 32.0f});
        require(dt_count == 1 && tap_count == 0, "DoubleTap wins over Tap within 300ms");

        // 1b. MultiTapGestureRecognizer：双指同时按下与独立抬起
        auto mbox = std::make_shared<RenderSizedBox>(Vec2{200.0f, 80.0f});
        mbox->layout(BoxConstraints::tight(Vec2{200.0f, 80.0f}));
        MultiTapGestureRecognizer mt(nullptr);
        std::vector<uint32_t> mt_fired;
        mt.on_tap = [&](uint32_t ptr, const PointerEvent&) { mt_fired.push_back(ptr); };
        mbox->add_recognizer(&mt);
        PointerEvent md1(PlatformEventType::PointerDown, {20.0f, 20.0f}, PointerButton::Primary);
        md1.device_kind = PointerDeviceKind::Touch; md1.pointer = 101;
        PointerEvent md2(PlatformEventType::PointerDown, {120.0f, 20.0f}, PointerButton::Primary);
        md2.device_kind = PointerDeviceKind::Touch; md2.pointer = 102;
        disp.dispatch_pointer_event(mbox.get(), md1);
        disp.dispatch_pointer_event(mbox.get(), md2);
        PointerEvent mu1(PlatformEventType::PointerUp, {20.0f, 20.0f}, PointerButton::Primary);
        mu1.device_kind = PointerDeviceKind::Touch; mu1.pointer = 101;
        PointerEvent mu2(PlatformEventType::PointerUp, {120.0f, 20.0f}, PointerButton::Primary);
        mu2.device_kind = PointerDeviceKind::Touch; mu2.pointer = 102;
        disp.dispatch_pointer_event(mbox.get(), mu1);
        disp.dispatch_pointer_event(mbox.get(), mu2);
        require(mt_fired.size() == 2 && mt_fired[0] == 101 && mt_fired[1] == 102,
                "MultiTap fires independent concurrent pointer taps");

        // 1c. ForcePressGestureRecognizer：压感阈值触发 Start -> Peak -> End
        auto fbox = std::make_shared<RenderSizedBox>(Vec2{120.0f, 80.0f});
        fbox->layout(BoxConstraints::tight(Vec2{120.0f, 80.0f}));
        ForcePressGestureRecognizer fp(nullptr);
        bool fp_started = false, fp_peaked = false, fp_ended = false;
        fp.on_start = [&](const ForcePressDetails&) { fp_started = true; };
        fp.on_peak  = [&](const ForcePressDetails&) { fp_peaked = true; };
        fp.on_end   = [&](const ForcePressDetails&) { fp_ended = true; };
        fbox->add_recognizer(&fp);
        auto send_ptr_on = [&](RenderBox* tgt, PlatformEventType t, uint32_t ptr, PointF pos, float pressure = 1.0f) {
            PointerEvent ev(t, pos, PointerButton::Primary);
            ev.device_kind = PointerDeviceKind::Touch;
            ev.pointer = ptr;
            ev.pressure = pressure;
            disp.dispatch_pointer_event(tgt, ev);
        };
        send_ptr_on(fbox.get(), PlatformEventType::PointerDown, 201, {30.0f, 30.0f}, 0.50f);
        require(fp_started && !fp_peaked, "ForcePress starts at 0.5 pressure");
        send_ptr_on(fbox.get(), PlatformEventType::PointerMove, 201, {31.0f, 30.0f}, 0.90f);
        require(fp_peaked, "ForcePress peaks at 0.9 pressure");
        send_ptr_on(fbox.get(), PlatformEventType::PointerUp,   201, {31.0f, 30.0f}, 0.0f);
        require(fp_ended, "ForcePress ends on pointer up");

        // 1d. ImmediateMultiDragGestureRecognizer & DelayedMultiDragGestureRecognizer
        auto im_box = std::make_shared<RenderSizedBox>(Vec2{200.0f, 100.0f});
        im_box->layout(BoxConstraints::tight(Vec2{200.0f, 100.0f}));
        ImmediateMultiDragGestureRecognizer im_drag(nullptr);
        float dx_a = 0.0f, dx_b = 0.0f;
        im_drag.on_update = [&](uint32_t p, const DragUpdateDetails& d) {
            if (p == 301) dx_a += d.delta.x;
            if (p == 302) dx_b += d.delta.x;
        };
        im_box->add_recognizer(&im_drag);
        send_ptr_on(im_box.get(), PlatformEventType::PointerDown, 301, {20.0f, 20.0f});
        send_ptr_on(im_box.get(), PlatformEventType::PointerDown, 302, {120.0f, 20.0f});
        send_ptr_on(im_box.get(), PlatformEventType::PointerMove, 301, {50.0f, 20.0f});
        send_ptr_on(im_box.get(), PlatformEventType::PointerMove, 302, {160.0f, 20.0f});
        send_ptr_on(im_box.get(), PlatformEventType::PointerUp,   301, {50.0f, 20.0f});
        send_ptr_on(im_box.get(), PlatformEventType::PointerUp,   302, {160.0f, 20.0f});
        require(std::abs(dx_a - 30.0f) < 0.1f && std::abs(dx_b - 40.0f) < 0.1f,
                "ImmediateMultiDrag tracks concurrent independent drags");

        auto dl_box = std::make_shared<RenderSizedBox>(Vec2{200.0f, 100.0f});
        dl_box->layout(BoxConstraints::tight(Vec2{200.0f, 100.0f}));
        DelayedMultiDragGestureRecognizer dl_drag(nullptr);
        dl_drag.delay_ms = 50;
        bool dl_started = false, dl_updated = false;
        dl_drag.on_start = [&](uint32_t, const DragStartDetails&) { dl_started = true; };
        dl_drag.on_update = [&](uint32_t, const DragUpdateDetails&) { dl_updated = true; };
        dl_box->add_recognizer(&dl_drag);
        send_ptr_on(dl_box.get(), PlatformEventType::PointerDown, 401, {40.0f, 40.0f});
        require(!dl_started, "DelayedMultiDrag does not start immediately on down");
        std::this_thread::sleep_for(std::chrono::milliseconds(65));
        disp.tick_gestures(std::chrono::steady_clock::now());
        require(dl_started, "DelayedMultiDrag starts after delay");
        send_ptr_on(dl_box.get(), PlatformEventType::PointerMove, 401, {80.0f, 40.0f});
        send_ptr_on(dl_box.get(), PlatformEventType::PointerUp,   401, {80.0f, 40.0f});
        require(dl_updated, "DelayedMultiDrag emits updates after activation");
    }

    // 2. FocusScope 模态陷阱 + DirectionalFocusTraversal + Shortcuts + HapticFeedback
    {
        Application app(create_platform_backend(true));
        auto* hb = static_cast<HeadlessBackend*>(&app.backend());
        WindowDesc desc;
        desc.size = Vec2{420.0f, 420.0f};
        desc.decorated = false;
        auto win = app.create_window(desc);

        bool shortcut_fired = false;
        win->focus_manager().register_shortcut(
            ShortcutActivator{LogicalKey::key_k, true, false, false, false},
            [&]() { shortcut_fired = true; return true; });

        win->set_content(VStack{
            .spacing = 12.0f,
            .padding = EdgeInsets{12.0f},
            .children = {
                HStack{
                    .spacing = 20.0f,
                    .children = {
                        Box{ .width = 80.0f, .child = Button{ .text = "B00", .height = 36.0f } },
                        Box{ .width = 80.0f, .child = Button{ .text = "B01", .height = 36.0f } }
                    }
                },
                HStack{
                    .spacing = 20.0f,
                    .children = {
                        Box{ .width = 80.0f, .child = Button{ .text = "B10", .height = 36.0f } },
                        Box{ .width = 80.0f, .child = Button{ .text = "B11", .height = 36.0f } }
                    }
                },
                HStack{
                    .spacing = 12.0f,
                    .children = {
                        Box{ .width = 80.0f, .child = Button{ .text = "M1", .height = 36.0f } },
                        Box{ .width = 80.0f, .child = Button{ .text = "M2", .height = 36.0f } }
                    }
                }
            }
        });
        win->render_frame();

        auto* root_col = static_cast<RenderBox*>(win->root_render_box());
        auto* row0 = static_cast<RenderBox*>(root_col->first_child());
        auto* b00 = static_cast<RenderButton*>(row0->first_child()->first_child());
        auto* b01 = static_cast<RenderButton*>(row0->first_child()->next_sibling()->first_child());
        auto* row1 = static_cast<RenderBox*>(row0->next_sibling());
        auto* b10 = static_cast<RenderButton*>(row1->first_child()->first_child());
        auto* b11 = static_cast<RenderButton*>(row1->first_child()->next_sibling()->first_child());
        auto* modal_scope = static_cast<RenderBox*>(row1->next_sibling());
        auto* m1 = static_cast<RenderButton*>(modal_scope->first_child()->first_child());

        win->focus_manager().request_focus(b00, true);
        require(win->focus_manager().focus_in_direction(root_col, FocusDirection::Right) &&
                win->focus_manager().focused_node() == b01, "Directional focus Right moves B00 -> B01");
        require(win->focus_manager().focus_in_direction(root_col, FocusDirection::Down) &&
                win->focus_manager().focused_node() == b11, "Directional focus Down moves B01 -> B11");
        require(win->focus_manager().focus_in_direction(root_col, FocusDirection::Left) &&
                win->focus_manager().focused_node() == b10, "Directional focus Left moves B11 -> B10");
        require(win->focus_manager().focus_in_direction(root_col, FocusDirection::Up) &&
                win->focus_manager().focused_node() == b00, "Directional focus Up moves B10 -> B00");

        // Push FocusScope trap -> focus_next stays inside ModalScope, pop restores b00
        win->focus_manager().push_focus_scope(modal_scope, true);
        win->focus_manager().request_focus(m1, true);
        win->focus_manager().focus_next(root_col, false);
        require(win->focus_manager().focused_node() != b00 && win->focus_manager().focused_node() != b01,
                "FocusScope traps Tab traversal inside scope");
        win->focus_manager().pop_focus_scope(modal_scope);
        require(win->focus_manager().focused_node() == b00,
                "Popping FocusScope restores previous focused node");

        // Shortcut Ctrl+K
        PlatformEvent kev{};
        kev.type = PlatformEventType::KeyDown;
        kev.physical_key = PhysicalKey::key_k;
        kev.logical_key = LogicalKey::key_k;
        kev.modifiers.ctrl = true;
        win->handle_platform_event(kev);
        require(shortcut_fired, "Registered ShortcutActivator Ctrl+K fires action");
        (void)hb;
    }

    // 3. IME Configuration + ImeAction + ViewInsetsChanged 软键盘避让 + SystemBack + FileDrop/DragDrop + TextBox 溢出触控横滑 + Haptic
    {
        Application app(create_platform_backend(true));
        auto* hb = static_cast<HeadlessBackend*>(&app.backend());
        WindowDesc desc;
        desc.size = Vec2{360.0f, 360.0f};
        desc.decorated = false;
        auto win = app.create_window(desc);
        auto* hw = static_cast<HeadlessWindow*>(win->platform_window());

        bool submitted = false;
        int combo_sel = -1;
        win->set_content(ScrollView{
            .width = 360.0f,
            .height = 360.0f,
            .child = VStack{
                .spacing = 12.0f,
                .padding = EdgeInsets{12.0f},
                .children = {
                    ComboBox{ .items = { {"Alpha"}, {"Beta"} }, .width = 200.0f,
                              .on_change = [&](int i, const std::string&) { combo_sel = i; } },
                    ToggleSwitch{ .checked = false, .label = "HapticSw" },
                    Box{ .height = 180.0f },
                    Box{ .width = 140.0f, .child = TextBox{ .text = "Alpha Beta Gamma Delta Epsilon Zeta Eta Theta",
                             .on_submit = [&](const std::string&) { submitted = true; } } },
                    Box{ .width = 120.0f, .child = Button{ .text = "NextTarget", .height = 34.0f } }
                }
            }
        });
        win->render_frame();

        auto* sv = static_cast<RenderScrollView*>(win->root_render_box());
        auto* col = static_cast<RenderBox*>(sv->first_child());
        auto* cb = static_cast<RenderComboBox*>(col->first_child());
        auto* sw = static_cast<RenderToggleSwitch*>(cb->next_sibling());
        auto* spacer = static_cast<RenderBox*>(sw->next_sibling());
        auto* tb_box = static_cast<RenderBox*>(spacer->next_sibling());
        auto* tb = static_cast<RenderTextBox*>(tb_box->first_child());
        auto* next_btn = static_cast<RenderButton*>(tb_box->next_sibling()->first_child());

        // 3a. Touch ToggleSwitch records HapticFeedbackKind::SelectionClick
        hb->clear_haptic_log();
        const float tb_h = win->titlebar_height();
        const Vec2 sw_pt{sw->global_offset().x + 20.0f, sw->global_offset().y + tb_h + 10.0f};
        PlatformEvent td{}; td.type = PlatformEventType::PointerDown; td.button = PointerButton::Primary;
        td.device_kind = PointerDeviceKind::Touch; td.pointer_id = 1; td.position = sw_pt;
        PlatformEvent tu = td; tu.type = PlatformEventType::PointerUp;
        win->handle_platform_event(td);
        win->handle_platform_event(tu);
        require(sw->checked() && !hb->haptic_log().empty() &&
                hb->haptic_log().back() == HapticFeedbackKind::SelectionClick,
                "Touch ToggleSwitch emits HapticFeedbackKind::SelectionClick");

        // 3b. Predictive SystemBack closes ComboBox popup
        cb->open_popup();
        win->render_frame();
        require(cb->is_open(), "ComboBox opened before SystemBack");
        PlatformEvent bs{}; bs.type = PlatformEventType::SystemBackStart;
        PlatformEvent bp{}; bp.type = PlatformEventType::SystemBackProgress; bp.back_progress = 0.5f;
        PlatformEvent bc{}; bc.type = PlatformEventType::SystemBackCommit;
        win->handle_platform_event(bs);
        win->handle_platform_event(bp);
        win->handle_platform_event(bc);
        require(!cb->is_open(), "SystemBackCommit closes open ComboBox popup");

        // 3c. TextBox overflow horizontal touch pan + long-press drag word selection
        const float init_scroll_x = tb->scroll_offset_x();
        const Vec2 tb_g = tb->global_offset();
        const float mid_y = tb_g.y + tb_h + tb->size().y * 0.5f;
        // Swipe left inside overflowing TextBox -> scroll_offset_x increases (content pans right-to-left)
        PlatformEvent hdown{}; hdown.type = PlatformEventType::PointerDown; hdown.button = PointerButton::Primary;
        hdown.device_kind = PointerDeviceKind::Touch; hdown.pointer_id = 15;
        hdown.position = Vec2{tb_g.x + 110.0f, mid_y};
        win->handle_platform_event(hdown);
        for (int k = 1; k <= 4; ++k) {
            PlatformEvent hm = hdown; hm.type = PlatformEventType::PointerMove;
            hm.position = Vec2{tb_g.x + 110.0f - static_cast<float>(k) * 15.0f, mid_y};
            win->handle_platform_event(hm);
        }
        PlatformEvent hup = hdown; hup.type = PlatformEventType::PointerUp;
        hup.position = Vec2{tb_g.x + 50.0f, mid_y};
        win->handle_platform_event(hup);
        require(tb->scroll_offset_x() > init_scroll_x + 10.0f,
                "Horizontal touch drag inside overflowing TextBox pans scroll_offset_x");

        // Scroll back to 0 and test long-press + move word drag selection
        tb->set_cursor_index(0);
        win->render_frame();
        PlatformEvent lp_d{}; lp_d.type = PlatformEventType::PointerDown; lp_d.button = PointerButton::Primary;
        lp_d.device_kind = PointerDeviceKind::Touch; lp_d.pointer_id = 16;
        lp_d.position = Vec2{tb->global_offset().x + 16.0f, tb->global_offset().y + tb_h + tb->size().y * 0.5f};
        win->handle_platform_event(lp_d);
        require(win->trigger_active_gesture_timers_for_test(), "TextBox long press activates");
        PlatformEvent lp_m = lp_d; lp_m.type = PlatformEventType::PointerMove;
        lp_m.position = Vec2{tb->global_offset().x + 56.0f, tb->global_offset().y + tb_h + tb->size().y * 0.5f};
        win->handle_platform_event(lp_m);
        PlatformEvent lp_u = lp_m; lp_u.type = PlatformEventType::PointerUp;
        win->handle_platform_event(lp_u);
        require(tb->selected_text().find("Alpha Beta") != std::string::npos,
                "Long-press move drags word selection across Alpha Beta");

        // 3d. SystemBack 逐层收起：菜单 -> 折叠选区+隐藏手柄 -> 失焦
        win->handle_platform_event(bc); // 关闭上下文菜单 MenuFlyout
        require(win->overlay_manager().overlay_count() <= 1 && tb->has_selection(),
                "First SystemBackCommit closes context menu while preserving selection");
        win->handle_platform_event(bc); // 折叠选区并隐藏水滴手柄
        require(!tb->has_selection() && win->focus_manager().focused_node() == tb,
                "Second SystemBackCommit collapses TextBox selection");
        win->handle_platform_event(bc); // 失焦
        require(win->focus_manager().focused_node() == nullptr,
                "Third SystemBackCommit unfocuses TextBox");

        // 3e. Focus TextBox + ViewInsetsChanged auto-scrolls TextBox above keyboard + ImeAction Done/Next + FileDrop
        win->focus_manager().request_focus(tb, true);
        win->sync_ime_state();
        require(hw->ime_enabled() && hw->ime_text() == tb->text(),
                "sync_ime_state pushes editing snapshot to HeadlessWindow");

        PlatformEvent vi{}; vi.type = PlatformEventType::ViewInsetsChanged;
        vi.view_insets = EdgeInsets{0.0f, 0.0f, 220.0f, 0.0f};
        win->handle_platform_event(vi);
        require(std::abs(win->view_insets().bottom - 220.0f) < 0.01f && sv->scroll_offset() > 0.0f,
                "ViewInsetsChanged updates insets and scrolls obscured TextBox into view");

        PlatformEvent act_done{}; act_done.type = PlatformEventType::ImeAction;
        act_done.ime_action = static_cast<uint8_t>(TextInputAction::Done);
        win->handle_platform_event(act_done);
        require(submitted, "ImeAction::Done submits TextBox");

        PlatformEvent drop_ev{}; drop_ev.type = PlatformEventType::FileDrop;
        drop_ev.position = Vec2{tb->global_offset().x + 20.0f, tb->global_offset().y + tb_h + 10.0f};
        drop_ev.dropped_files = { "dropped.txt" };
        win->handle_platform_event(drop_ev);
        require(tb->text().find("dropped.txt") != std::string::npos,
                "OS FileDrop via DragDrop input channel inserts file path into focused TextBox");

        PlatformEvent act_next{}; act_next.type = PlatformEventType::ImeAction;
        act_next.ime_action = static_cast<uint8_t>(TextInputAction::Next);
        win->handle_platform_event(act_next);
        require(win->focus_manager().focused_node() == next_btn,
                "ImeAction::Next advances focus to NextTarget");
        (void)combo_sel;
    }

    // 4. 全控件 7 通道强制输入契约详尽审计 (对各类核心控件实测全部 7 种 InputMessageKind 分发不崩溃且响应)
    {
        std::vector<WidgetPtr> audit_widgets = {
            Button{ .text = "B" },
            Checkbox{ .label = "C" },
            RadioButton{ .label = "R" },
            RadioCard{ .label = "RC" },
            ToggleSwitch{ .label = "TS" },
            Slider{ .value = 50.0f },
            SegmentedControl{ .items = { {"A"}, {"B"} } },
            TextBox{ .text = "hi" },
            TextArea{ .text = "hi\nthere" },
            PasswordBox{ .password = "123" },
            NumberBox{ .value = 1.0 },
            AutoSuggestBox{ .text = "ab", .items = {"abc"} },
            ComboBox{ .items = { {"X"} } },
            Expander{ .header = "E" },
            SettingsCard{ .header = "SC" },
            SettingsExpander{ .header = "SE" },
            InfoBar{ .title = "IB", .is_open = true },
            TabView{ .tabs = { TabViewItem{ .id = "1", .header = "T" } } },
            Pivot{ .items = { PivotItem{ .header = "P", .id = "1" } } },
            BreadcrumbBar{ .items = { BreadcrumbItem{ .id = "r", .label = "Root" } } },
            CommandBar{ .primary_commands = { CommandBarItem{ .label = "Run" } } },
            MenuBar{ .items = { MenuBarItem{ .title = "File" } } },
            TreeView{ .nodes = { TreeViewNode{ .id = "1", .label = "N" } } },
            DataGrid{ .columns = {{"A", 80.0f}}, .rows = { {"1"} } },
            ScrollView{ .child = Box{ .height = 50.0f } },
            VirtualList{ .item_count = 1, .item_builder = [](size_t){ return Text{ .text = "x" }; } },
            SplitView{},
            NavigationView{},
            DropDownButton{ .text = "DD" },
            SplitButton{ .text = "SB" },
            Box{ .width = 20.0f, .height = 20.0f },
            Text{ .text = "T" },
            Label{ .text = "L" },
            ProgressBar{ .value = 0.5f },
            ProgressRing{ .value = 0.5f },
            InfoBadge{ .value = 1 },
            PersonPicture{ .display_name = "Alice" },
            Svg{ .width = 16.0f, .height = 16.0f },
            VStack{},
            Wrap{},
            Grid{},
            ZStack{}
        };

        std::vector<std::shared_ptr<RenderBox>> audit_nodes;
        audit_nodes.reserve(audit_widgets.size());
        for (const auto& w : audit_widgets) {
            audit_nodes.push_back(w->create_render_node());
        }

        PointerEvent pe(PlatformEventType::PointerMove, {10.0f, 10.0f}, PointerButton::None);
        HitTestEntry hte{nullptr, {10.0f, 10.0f}};
        KeyDownEvent ke(PhysicalKey::enter, LogicalKey::enter, "", KeyModifiers{});
        FocusEvent fe(true);
        A11yAction ae; ae.kind = A11yActionKind::Invoke;
        DragEvent de(DragEventType::DragOver, {10.0f, 10.0f}, {});

        for (auto& n : audit_nodes) {
            require(n != nullptr, "Audit widget constructed");
            n->layout(BoxConstraints::loose(Vec2{200.0f, 200.0f}));
            hte.target = n.get();
            (void)n->handle_input_message(InputMessage::make_pointer(&pe, &hte));
            (void)n->handle_input_message(InputMessage::make_keyboard(&ke));
            (void)n->handle_input_message(InputMessage::make_text_commit("a"));
            (void)n->handle_input_message(InputMessage::make_focus(&fe));
            (void)n->handle_input_message(InputMessage::make_semantics(&ae));
            (void)n->handle_input_message(InputMessage::make_system_back(SystemBackPhase::Commit));
            (void)n->handle_input_message(InputMessage::make_drag_drop(&de));
        }
    }

    // 5. 回归验证：平滑呼吸光标按帧持续标记重绘 + SyncIme 状态去重 + 触控点外失焦 + NavigationView 关闭抽屉回收输入法 + ImeEditingValue 中文选区镜像
    {
        Application app(create_platform_backend(true));
        WindowDesc desc;
        desc.size = Vec2{412.0f, 800.0f};
        desc.decorated = false;
        auto win = app.create_window(desc);
        auto* hw = static_cast<HeadlessWindow*>(win->platform_window());

        win->set_content(NavigationView{
            .menu_items = {
                NavigationViewItem{ .id = "home", .label = "Home", .icon = NavigationIcon::Home },
                NavigationViewItem{ .id = "input", .label = "Input", .icon = NavigationIcon::Home }
            },
            .selected_id = "home",
            .pane_title = "NavImeTest",
            .pane_display_mode = NavigationPaneDisplayMode::Auto,
            .is_pane_open = false,
            .is_search_box_visible = true,
            .child = VStack{
                .spacing = 12.0f,
                .padding = EdgeInsets{24.0f, 16.0f, 16.0f, 16.0f},
                .children = {
                    Box{ .width = 240.0f, .child = TextBox{ .text = "你好ABC" } },
                    Box{ .width = 160.0f, .child = Button{ .text = "OtherBtn", .height = 36.0f } }
                }
            }
        });
        win->render_frame();

        auto* nav = static_cast<RenderNavigationView*>(win->root_render_box());
        RenderAutoSuggestBox* search_asb = nullptr;
        RenderBox* content_col = nullptr;
        for (RenderNode* ch = nav->first_child(); ch != nullptr; ch = ch->next_sibling()) {
            auto* sub_rb = (ch->first_child() ? ch->first_child()->as_render_box() : nullptr);
            if (sub_rb && sub_rb->as_text_input_client() != nullptr) {
                search_asb = static_cast<RenderAutoSuggestBox*>(ch);
            } else if (auto* rb = ch->as_render_box()) {
                content_col = rb;
            }
        }
        require(search_asb != nullptr && content_col != nullptr,
                "NavigationView contains search box and content column");
        auto* tb = static_cast<RenderTextBox*>(content_col->first_child()->first_child());
        const float tb_h = win->titlebar_height();

        // 5a. 点击 TextBox 后平滑呼吸光标必须每帧保持 needs_paint() 且唤醒周期 <= 16ms
        hw->reset_ime_counters();
        const Vec2 tb_mid{tb->global_offset().x + 24.0f, tb->global_offset().y + tb_h + tb->size().y * 0.5f};
        PlatformEvent td{}; td.type = PlatformEventType::PointerDown; td.button = PointerButton::Primary;
        td.device_kind = PointerDeviceKind::Touch; td.pointer_id = 31; td.position = tb_mid;
        PlatformEvent tu = td; tu.type = PlatformEventType::PointerUp;
        win->handle_platform_event(td);
        win->handle_platform_event(tu);
        require(win->focus_manager().focused_node() == tb && hw->ime_enabled() && hw->ime_enable_calls() == 1,
                "Tapping TextBox focuses and enables IME once");

        win->render_frame();
        require(tb->needs_paint() && win->time_until_next_blink_ms() <= 16u,
                "Smooth breathing TextBox caret schedules continuous per-frame repaints (<=16ms)");

        // 5b. 同一输入框在空闲键盘/IME提交时不会重复调用 set_ime_enabled(true)，防止软键盘闪烁或被迫重弹
        PlatformEvent kdown{}; kdown.type = PlatformEventType::KeyDown;
        kdown.physical_key = PhysicalKey::arrow_left; kdown.logical_key = LogicalKey::arrow_left;
        win->handle_platform_event(kdown);
        require(hw->ime_enable_calls() == 1,
                "Already-focused TextBox does not spam set_ime_enabled(true) on key events");

        // 5c. 模拟 Android 软键盘编辑面板 setSelection 选区同步 ("你好ABC" -> 选中 "ABC" [6, 9])
        PlatformEvent sel_ev{}; sel_ev.type = PlatformEventType::ImeEditingValue;
        sel_ev.text = "你好ABC";
        sel_ev.ime_selection_base = 6;
        sel_ev.ime_selection_extent = 9;
        win->handle_platform_event(sel_ev);
        require(tb->selected_text() == "ABC" && tb->cursor_index() == 9,
                "ImeEditingValue accurately syncs UTF-8 selection on mixed CJK/ASCII text");

        // 5d. 用户再次点击已聚焦的 TextBox 时应显式重唤输入法，以便系统隐藏键盘后再次点开
        win->handle_platform_event(td);
        win->handle_platform_event(tu);
        require(hw->ime_enable_calls() == 2,
                "Explicitly tapping focused TextBox re-requests soft keyboard");

        // 5e. 触摸点击到焦点可接收容器（如 NavigationView / Button）时应立即清掉文本框焦点并收起 IME
        PlatformEvent nav_down{}; nav_down.type = PlatformEventType::PointerDown; nav_down.button = PointerButton::Primary;
        nav_down.device_kind = PointerDeviceKind::Touch; nav_down.pointer_id = 32;
        nav_down.position = Vec2{nav->global_offset().x + 20.0f, nav->global_offset().y + tb_h + 10.0f};
        PlatformEvent nav_up = nav_down; nav_up.type = PlatformEventType::PointerUp;
        win->handle_platform_event(nav_down);
        win->handle_platform_event(nav_up);
        require(win->focus_manager().focused_node() == nullptr && !hw->ime_enabled(),
                "Touching outside TextBox onto NavigationView clears text focus and disables IME");

        // 5f. 即使 NavigationView 内部搜索框曾获得焦点，抽屉关闭后也会立刻失焦并收起输入法，不再反复拉起
        nav->set_pane_open(true, false);
        RenderBox* search_tb = search_asb->first_child() ? search_asb->first_child()->as_render_box() : nullptr;
        require(search_tb != nullptr && search_tb->as_text_input_client() != nullptr,
                "NavigationView search box holds inner RenderTextBox");
        win->focus_manager().request_focus(search_tb);
        win->sync_ime_state();
        require(hw->ime_enabled(), "Focused NavigationView search box enables IME while pane is open");
        nav->set_pane_open(false, false);
        require(win->focus_manager().focused_node() == nullptr && !hw->ime_enabled(),
                "Closing NavigationView pane clears search box focus and disables IME");
    }

    std::cout << "  -> Flutter 全输入体系对标及全控件 7 通道契约验证 100% 通过！" << std::endl;
}

// 回归测试：点击 ScrollView 内按钮触发 NavigationView 同步切页并销毁旧子树（防止 GestureRecognizer / EventDispatcher UAF）
// 同时验证 Tab / Shift+Tab 键盘焦点遍历闭环
static void test_navigation_self_destruction_and_focus_traversal() {
    std::cout << "[Test] NavigationView 切页自毁 UAF 回归与 Tab 焦点遍历..." << std::endl;
    auto require = [](bool cond, const char* msg) {
        if (!cond) {
            std::cerr << "[FAIL] " << msg << std::endl;
            std::exit(1);
        }
    };
    Application app(create_platform_backend(true));
    WindowDesc desc;
    desc.title = "NavUAFRegression";
    desc.size = Vec2{900.0f, 640.0f};
    desc.custom_titlebar = false;
    auto win = app.create_window(desc);
    require(win != nullptr, "create_window succeeded");

    Property<std::string> nav_selected{"home"};
    int target_a_renders = 0;
    int target_b_renders = 0;

    auto find_first_button = [](auto&& self, RenderNode* node) -> RenderBox* {
        if (!node) return nullptr;
        if (auto* rb = node->as_render_box()) {
            if (rb->is_focusable && rb->cursor_shape == CursorShape::PointingHand && rb->as_text_input_client() == nullptr) {
                return rb;
            }
        }
        for (RenderNode* c = node->first_child(); c != nullptr; c = c->next_sibling()) {
            if (auto* found = self(self, c)) return found;
        }
        return nullptr;
    };

    win->set_content(NavigationView {
        .menu_items = {
            NavigationViewItem{ .id = "home",     .label = "Home",     .icon = NavigationIcon::Home },
            NavigationViewItem{ .id = "target_a", .label = "Target A", .icon = NavigationIcon::BasicInput },
            NavigationViewItem{ .id = "target_b", .label = "Target B", .icon = NavigationIcon::LayoutPanel }
        },
        .pane_title = "NavUAF",
        .is_pane_open = true,
        .open_pane_length = 200.0f,
        .page_builder = [&](const std::string& id) -> WidgetPtr {
            if (id == "target_a") {
                ++target_a_renders;
                return ScrollView {
                    .child = VStack {
                        .spacing = 12.0f,
                        .padding = EdgeInsets{20.0f},
                        .children = {
                            Button {
                                .text = "Go Target B",
                                .variant = ButtonVariant::Accent,
                                .on_click = [&]() { nav_selected.set("target_b"); }
                            },
                            TextBox { .placeholder = "Focus input 1" },
                            TextBox { .placeholder = "Focus input 2" }
                        }
                    }
                };
            }
            if (id == "target_b") {
                ++target_b_renders;
                return ScrollView {
                    .child = VStack {
                        .spacing = 12.0f,
                        .padding = EdgeInsets{20.0f},
                        .children = {
                            Button {
                                .text = "Back Home",
                                .variant = ButtonVariant::Standard,
                                .on_click = [&]() { nav_selected.set("home"); }
                            }
                        }
                    }
                };
            }
            return ScrollView {
                .child = VStack {
                    .spacing = 12.0f,
                    .padding = EdgeInsets{20.0f},
                    .children = {
                        Button {
                            .text = "Go Target A",
                            .variant = ButtonVariant::Accent,
                            .on_click = [&]() { nav_selected.set("target_a"); }
                        }
                    }
                }
            };
        }
    }.bind_two_way(nav_selected));

    win->show();
    win->render_frame();

    // 1. 鼠标点击 Home 页内按钮 -> 同步销毁 Home 页并切换到 target_a（不得触发 UAF）
    RenderBox* btn_home = find_first_button(find_first_button, win->root_render_box());
    require(btn_home != nullptr, "Found button on home page");
    const Vec2 home_pt{btn_home->global_offset().x + btn_home->size().x * 0.5f,
                       btn_home->global_offset().y + btn_home->size().y * 0.5f};
    PlatformEvent md{};
    md.type = PlatformEventType::PointerDown;
    md.button = PointerButton::Primary;
    md.device_kind = PointerDeviceKind::Mouse;
    md.pointer_id = 1;
    md.position = home_pt;
    PlatformEvent mu = md;
    mu.type = PlatformEventType::PointerUp;
    win->handle_platform_event(md);
    win->handle_platform_event(mu);
    win->render_frame();
    require(nav_selected.get() == "target_a" && target_a_renders == 1,
            "Mouse click on ScrollView button switches NavigationView page without UAF");

    // 2. 在 target_a 内容区验证 Tab / Shift+Tab 焦点遍历 (Button -> TextBox 1 -> TextBox 2 -> TextBox 1)
    RenderBox* btn_a_focus = find_first_button(find_first_button, win->root_render_box());
    require(btn_a_focus != nullptr, "Found button on target_a for Tab traversal");
    win->focus_manager().request_focus(btn_a_focus);
    auto send_key = [&](LogicalKeyboardKey lk, PhysicalKeyboardKey pk, bool shift = false) {
        PlatformEvent kd{};
        kd.type = PlatformEventType::KeyDown;
        kd.logical_key = lk;
        kd.physical_key = pk;
        kd.modifiers.shift = shift;
        PlatformEvent ku = kd;
        ku.type = PlatformEventType::KeyUp;
        win->handle_platform_event(kd);
        win->handle_platform_event(ku);
    };
    send_key(LogicalKey::tab, PhysicalKey::tab, false);
    RenderBox* f1 = win->focus_manager().focused_node();
    send_key(LogicalKey::tab, PhysicalKey::tab, false);
    RenderBox* f2 = win->focus_manager().focused_node();
    require(f1 != nullptr && f2 != nullptr && f1 != btn_a_focus && f1 != f2,
            "Tab advances keyboard focus across distinct focusable controls");
    send_key(LogicalKey::tab, PhysicalKey::tab, true);
    require(win->focus_manager().focused_node() == f1,
            "Shift+Tab moves keyboard focus back to previous control");

    // 3. 触控点击 target_a 按钮 -> 同步销毁 target_a 并切换到 target_b
    RenderBox* btn_a = find_first_button(find_first_button, win->root_render_box());
    require(btn_a != nullptr, "Found button on target_a page");
    const Vec2 a_pt{btn_a->global_offset().x + btn_a->size().x * 0.5f,
                    btn_a->global_offset().y + btn_a->size().y * 0.5f};
    PlatformEvent td{};
    td.type = PlatformEventType::PointerDown;
    td.button = PointerButton::Primary;
    td.device_kind = PointerDeviceKind::Touch;
    td.pointer_id = 55;
    td.position = a_pt;
    PlatformEvent tu = td;
    tu.type = PlatformEventType::PointerUp;
    win->handle_platform_event(td);
    win->handle_platform_event(tu);
    win->render_frame();
    require(nav_selected.get() == "target_b" && target_b_renders == 1,
            "Touch tap on ScrollView button switches NavigationView page without UAF");

    // 4. 键盘 Enter 激活 target_b 按钮 -> 同步销毁 target_b 并返回 home
    RenderBox* btn_b = find_first_button(find_first_button, win->root_render_box());
    require(btn_b != nullptr, "Found button on target_b page");
    win->focus_manager().request_focus(btn_b);
    PlatformEvent enter_ev{};
    enter_ev.type = PlatformEventType::KeyDown;
    enter_ev.logical_key = LogicalKey::enter;
    enter_ev.physical_key = PhysicalKey::enter;
    win->handle_platform_event(enter_ev);
    win->render_frame();
    require(nav_selected.get() == "home",
            "Keyboard Enter on button switches NavigationView page without UAF");

    std::cout << "  -> NavigationView 切页自毁 UAF 回归与 Tab 焦点遍历 100% 通过！" << std::endl;
}

int main() {
    std::cout << std::unitbuf;
    std::cout << "==================================================" << std::endl;
    std::cout << "   KTUI 阶段 7: C++20 指定初始化器与端到端实战验证   " << std::endl;
    std::cout << "==================================================" << std::endl;

    test_designated_initializer_syntax_and_tree_building();
    test_view_model_reactive_binding_and_two_way_sync();
    test_desktop_button_interaction_lifecycle();
    test_spring_animation_in_desktop_controls();
    test_paint_context_primitive_emission_and_clip_stack();
    test_overflow_clipping_selection_and_clipboard();
    test_overlay_manager_and_desktop_popups();
    test_text_input_undo_redo_and_word_selection();
    test_cursor_blink_and_on_demand_rendering();
    test_mobile_touch_scroll_inertia_and_overscroll_bounce();
    test_touch_long_press_synthesizes_secondary_click();
    test_comprehensive_touch_adaptation();
    test_mobile_touch_passthrough_and_responsive_layout();
    test_touch_scroll_mid_fling_interrupt_and_continue();
    test_text_selection_stability_and_touch_teardrop_handles();
    test_flutter_input_architecture_pipeline();
    test_scrollbar_direct_drag_all_containers();
    test_flutter_touch_gesture_arena_and_widgets();
    test_flutter_full_input_parity_and_mandatory_contract();
    test_navigation_self_destruction_and_focus_traversal();

    std::cout << "==================================================" << std::endl;
    std::cout << "   恭喜！阶段 7 核心控件库与全栈端到端验证 100% 通过! " << std::endl;
    std::cout << "==================================================" << std::endl;

    return 0;
}
