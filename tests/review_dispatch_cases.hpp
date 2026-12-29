#pragma once

void test_window_dispatch() {
    Window window(101, nullptr, false);
    window.set_content(Box(Text("old")));
    window.set_titlebar_center_widget(Text("title"));
    auto old = window.root_render_box()->alive_token();
    std::weak_ptr<RenderBox> title = window.titlebar_center_box();
    bool handled = false;
    window.set_on_system_back([&](SystemBackPhase, float) {
        handled = true;
        window.set_content(Box(Text("next")));
        window.set_titlebar_center_widget(nullptr);
        check(!old.expired() && window.root_render_box(), "Window retains its previous root during system back");
        check(!title.expired() && !window.titlebar_center_box(), "Window retains removed titlebar content during input");
        return true;
    });
    PlatformEvent back{};
    back.type = PlatformEventType::SystemBackCommit;
    window.handle_platform_event(back);
    check(handled && old.expired() && title.expired(), "Window releases replaced content when input ends");
    auto current = window.root_render_box()->alive_token();
    {
        DeferredUnmountQueue::DispatchScope scope;
        window.close();
        check(window.is_closed() && !window.root_render_box() && !current.expired(),
              "Closing during input clears the root immediately and defers destruction");
    }
    check(current.expired(), "Closed window releases the root at dispatch completion");

    OverlayManager overlays;
    auto check_dismiss = [&](auto dismiss, const char* message) {
        OverlayEntry entry;
        entry.content = make_render_node<RenderDecoratedBox>();
        std::weak_ptr<RenderBox> content = entry.content;
        int callbacks = 0;
        entry.on_dismiss = [&] { ++callbacks; };
        auto id = overlays.show(std::move(entry));
        {
            DeferredUnmountQueue::DispatchScope scope;
            dismiss(id);
            check(!overlays.has_active_overlay() && callbacks == 1 && !content.expired(), message);
        }
        check(content.expired() && callbacks == 1, "Dismissed overlay is released exactly once");
    };
    check_dismiss([&](uint64_t id) { overlays.hide(id); }, "Hiding by ID retains the event target");
    check_dismiss([&](uint64_t) { overlays.dismiss_top(); }, "Dismissing the top overlay retains the event target");
    check_dismiss([&](uint64_t) { overlays.dismiss_all(); }, "Dismissing all overlays retains the event target");
    check_dismiss([&](uint64_t) { overlays.dismiss_non_modal(); }, "Dismissing nonmodal overlays retains the event target");
}

void test_container_dispatch() {
    test_window_dispatch();
    struct Child : RenderDecoratedBox {
        int unmounts = 0;
        void on_unmounted() override { ++unmounts; }
    };
    auto check_remove = [](auto& parent, auto set_child, const char* message) {
        auto target = make_render_node<Child>();
        std::weak_ptr<Child> removed = target;
        set_child(std::move(target));
        {
            DeferredUnmountQueue::DispatchScope outer;
            {
                DeferredUnmountQueue::DispatchScope inner;
                set_child(nullptr);
            }
            auto alive = removed.lock();
            check(!parent.first_child() && alive && !alive->parent() && alive->unmounts == 1, message);
        }
        check(removed.expired(), "Detached child is released after the outermost event");
        target = make_render_node<Child>();
        removed = target;
        set_child(std::move(target));
        set_child(nullptr);
        check(removed.expired(), "Outside dispatch a removed child is released immediately");
    };
    RenderDecoratedBox box;
    RenderSplitView split;
    check_remove(box, [&](auto c) { box.set_child_box(std::move(c)); }, "Box retains its detached child");
    check_remove(split, [&](auto c) { split.set_panes(std::move(c), nullptr); }, "SplitView retains its detached pane");
    auto check_single = [&](auto&& parent, const char* message) {
        check_remove(parent, [&](auto c) { parent.set_child_box(std::move(c)); }, message);
    };
    check_single(RenderScrollView{}, "ScrollView retains its detached child");
    check_single(RenderButton{}, "Button retains its detached child");
    check_single(RenderHyperlinkButton{}, "HyperlinkButton retains its detached child");
    check_single(RenderGridItem{}, "GridItem retains its detached child");
    check_single(RenderPositioned{}, "Positioned retains its detached child");
    check_single(RenderFlexItem{}, "FlexItem retains its detached child");
    check_single(RenderAlign{}, "Align retains its detached child");
    check_single(RenderPadding{}, "Padding retains its detached child");
    check_single(RenderAspectRatio{}, "AspectRatio retains its detached child");
    check_single(RenderVisibility{}, "Visibility retains its detached child");
    check_single(RenderHero{}, "Hero retains its detached child");
    check_single(RenderContextMenuArea{}, "ContextMenuArea retains its detached child");
    check_single(RenderTooltipArea{}, "TooltipArea retains its detached child");
    auto check_content = [&](auto&& parent, const char* message) {
        check_remove(parent, [&](auto c) { parent.set_content_box(std::move(c)); }, message);
    };
    check_content(RenderExpander{}, "Expander retains its detached content");
    check_content(RenderSettingsCard{}, "SettingsCard retains its detached content");
    check_content(RenderNavigationView{}, "NavigationView retains its detached content");
    RenderSettingsExpander settings;
    check_remove(settings, [&](auto c) { settings.set_header_content_box(std::move(c)); },
                 "SettingsExpander retains its detached header");
    check_remove(settings, [&](std::shared_ptr<RenderBox> c) {
        if (c) settings.set_item_boxes({c});
        else settings.set_item_boxes({});
    }, "SettingsExpander retains its detached items");

    auto check_many = [&](auto& parent, const char* message) {
        check_remove(parent, [&](std::shared_ptr<RenderBox> c) {
            if (c) parent.set_child_boxes({c});
            else parent.set_child_boxes({});
        }, message);
        auto a = make_render_node<Child>();
        auto b = make_render_node<Child>();
        parent.set_child_boxes({a, b});
        {
            DeferredUnmountQueue::DispatchScope scope;
            parent.set_child_boxes({b, a});
            check(parent.first_child() == b.get() && parent.last_child() == a.get() &&
                  !a->unmounts && !b->unmounts && DeferredUnmountQueue::global().pending_count() == 0,
                  "Moving siblings neither unmounts nor queues them");
        }
    };
    RenderFlexBox flex(FlexDirection::Column);
    RenderGrid grid;
    RenderWrap wrap;
    RenderZStack stack;
    check_many(flex, "Flex retains its detached child");
    check_many(grid, "Grid retains its detached child");
    check_many(wrap, "Wrap retains its detached child");
    check_many(stack, "ZStack retains its detached child");

    auto check_description = [](auto make_parent, const char* message) {
        WidgetPtr child = Text("target");
        WidgetPtr original = make_parent(child);
        auto root = original->create_render_node();
        std::weak_ptr<RenderBox> old = child->render_node();
        {
            DeferredUnmountQueue::DispatchScope scope;
            WidgetPtr replacement = make_parent(nullptr);
            replacement->update_render_node(root);
            check(!old.expired() && !root->first_child(), "An updated description detaches before destruction");
        }
        check(old.expired(), message);
    };
    check_description([](WidgetPtr w) { return VStack{w}; }, "VStack description releases removed nodes");
    check_description([](WidgetPtr w) { return HStack{w}; }, "HStack description releases removed nodes");
    check_description([](WidgetPtr w) { return Grid{w}; }, "Grid description releases removed nodes");
    check_description([](WidgetPtr w) { return Wrap{w}; }, "Wrap description releases removed nodes");
    check_description([](WidgetPtr w) { return ZStack{w}; }, "ZStack description releases removed nodes");
    check_description([](WidgetPtr w) { return SplitView(w); }, "SplitView description releases removed nodes");

    State<std::string> title{"A"};
    WidgetPtr repeated = Text("").bind(&RenderText::set_text, title);
    WidgetPtr duplicates = VStack{repeated, repeated};
    auto pair = duplicates->create_render_node();
    duplicates->update_render_node(pair);
    title.set("B");
    check(pair->child_count() == 2 && pair->first_child() != pair->last_child() &&
          static_cast<RenderText*>(pair->first_child())->text() == "B" &&
          static_cast<RenderText*>(pair->last_child())->text() == "B",
          "Repeated descriptions retain distinct live children after parent updates");
    auto header = make_render_node<Child>();
    auto item = make_render_node<Child>();
    settings.set_header_content_box(header);
    settings.set_item_boxes({item});
    settings.set_item_boxes({make_render_node<Child>(), item});
    check(settings.first_child() == header.get() && settings.last_child() == item.get() &&
          !header->unmounts && !item->unmounts, "Updating settings items preserves header and reused child");
    WidgetPtr settings_row = Text("row");
    WidgetPtr initial = SettingsExpander("Group", {settings_row});
    auto group = initial->create_render_node();
    WidgetPtr inserted = Text("inserted");
    WidgetPtr changed = SettingsExpander("Group", {inserted, settings_row});
    changed->update_render_node(group);
    check(group->child_count() == 2 && group->first_child() == inserted->render_node().get() &&
          group->last_child() == settings_row->render_node().get(),
          "A new settings item cannot claim a sibling still in the new order");

    auto check_switch = [](RenderBox& parent, auto change, const char* message) {
        auto* old = parent.first_child();
        check(old != nullptr, "Content switch starts with a mounted child");
        if (!old) return;
        auto life = old->alive_token();
        {
            DeferredUnmountQueue::DispatchScope scope;
            change();
            auto live = life.lock();
            check(live && *live && !old->parent(), message);
        }
        check(life.expired(), "Switched content is released at the end of dispatch");
    };
    RenderTabView tabs;
    tabs.set_properties({TabViewItem("A"), TabViewItem("B")}, 0, false, 200.f,
                        [](const std::string& id) -> WidgetPtr { return Text(id); }, {}, {}, {});
    check_switch(tabs, [&] { tabs.set_selected_index(1); }, "TabView retains the previous tab during dispatch");
    RenderPivot pivot;
    pivot.set_properties({PivotItem("A"), PivotItem("B")}, 0, 200.f, 100.f, 14.f, 4.f, false, false,
                         PivotOverflowMode::Wrap, [](int i) -> WidgetPtr { return Text(std::to_string(i)); }, {});
    check_switch(pivot, [&] { pivot.set_selected_index(1); }, "Pivot retains the previous tab during dispatch");
    RenderComboBox combo;
    combo.set_editable(true);
    check_switch(combo, [&] { combo.set_editable(false); }, "ComboBox retains its detached editor");
    RenderNavigationView nav;
    nav.set_search_options(true, "");
    check_switch(nav, [&] { nav.set_search_options(false, ""); }, "NavigationView retains its detached search box");
    auto router = Router::create("/a");
    router->route("/a", [](const RouteMatch&) -> WidgetPtr { return Text("A"); });
    router->route("/b", [](const RouteMatch&) -> WidgetPtr { return Text("B"); });
    RenderRouterView view;
    view.set_transition_override(RouteTransition::None);
    view.set_router(router);
    check_switch(view, [&] { router->push("/b"); }, "RouterView detaches a page without leaving it in the tree");

    auto target = make_render_node<Child>();
    std::weak_ptr<Child> removed = target;
    box.set_child_box(std::move(target));
    box.on_key_event = [&](const KeyEvent&) {
        box.set_child_box(nullptr);
        check(!removed.expired(), "Keyboard dispatch retains detached children until the handler returns");
        return KeyEventResult::Handled;
    };
    FocusManager focus;
    check(focus.dispatch_key_event(&box, KeyEvent{}) == KeyEventResult::Handled && removed.expired(),
          "Keyboard dispatch flushes detached children at completion");
    target = make_render_node<Child>();
    removed = target;
    box.set_child_box(std::move(target));
    EventDispatcher dispatcher;
    dispatcher.hardware_keyboard().add_handler([&](const KeyEvent&) {
        box.set_child_box(nullptr);
        check(!removed.expired(), "Global keyboard handlers also retain detached children");
        return KeyEventResult::Handled;
    });
    check(dispatcher.dispatch_key_event_direct(focus, &box, KeyEvent{}) == KeyEventResult::Handled &&
          removed.expired(), "Global keyboard dispatch releases removed nodes at completion");

    bool down_handled = false;
    target = make_render_node<Child>();
    removed = target;
    target->on_pointer_down = [&](PointerEvent&) {
        box.set_child_box(make_render_node<Child>());
        auto live = removed.lock();
        down_handled = live && !live->parent() && live.get() != box.first_child();
    };
    box.set_child_box(std::move(target));
    box.layout(BoxConstraints::tight(Vec2{100.f, 100.f}));
    PointerDownEvent down;
    down.position = PointF{10.f, 10.f};
    dispatcher.dispatch_pointer_event(&box, down);
    check(down_handled && removed.expired(), "Replacing a pointer target inside its own handler defers its release");
}
