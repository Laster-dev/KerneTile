#pragma once

void test_binding_ownership() {
    State<std::string> first{"one"}, second{"two"};
    WidgetPtr label = Text("").bind(&RenderText::set_text, first);
    WidgetPtr parent = Box(label);
    auto root = parent->create_render_node();
    auto shared = std::static_pointer_cast<RenderText>(label->render_node());
    auto sibling = std::static_pointer_cast<RenderText>(label->create_render_node());
    first.set("both");
    check(shared && shared->text() == "both" && sibling->text() == "both",
          "A shared description subscribes each render node independently");
    if (!shared) return;

    WidgetPtr next = Text("").bind(&RenderText::set_text, second);
    WidgetPtr replacement = Box(next);
    replacement->update_render_node(root);
    first.set("sibling only");
    check(next->render_node() == shared && shared->text() == "two" && sibling->text() == "sibling only",
          "Rebinding a reused child leaves the other instance subscribed");
    label->update_render_node(shared);
    second.set("stale");
    check(shared->text() == "sibling only", "A retained old description cannot overwrite the new binding");
    WidgetPtr fixed = Text("fixed");
    fixed->update_render_node(shared);
    first.set("late");
    check(shared->text() == "fixed" && sibling->text() == "late", "Static replacement removes only its own subscription");

    std::weak_ptr<Property<std::string>> property;
    {
        State<std::string> local{"local"};
        property = local.shared();
        WidgetPtr temporary = Text("").bind(&RenderText::set_text, local);
        temporary->update_render_node(shared);
    }
    if (auto model = property.lock()) model->set("retained");
    check(shared->text() == "retained", "The bound node keeps the managed property alive without its description");
    fixed->update_render_node(shared);
    check(property.expired(), "Replacing the binding releases its managed property");

    State<float> a{10.f}, b{20.f};
    WidgetPtr old_slider = Slider().bind_two_way(a);
    auto slider = std::static_pointer_cast<RenderSlider>(old_slider->create_render_node());
    WidgetPtr new_slider = Slider().bind_two_way(b);
    new_slider->update_render_node(slider);
    a.set(35.f);
    check(slider->value() == 20.f, "A stale two-way model cannot write through a reused slider");
    slider->set_value(45.f);
    check(a.get() == 35.f && b.get() == 45.f, "Slider input writes only to the current model");
}

template <typename Source>
void check_explicit_two_way(Source& model, const char* correction_message) {
    int writes = 0;
    WidgetPtr widget = Slider().bind_two_way(
        [&](RenderSlider& slider, float value) {
            ++writes;
            slider.set_value(value, false);
        },
        [](RenderSlider& slider, auto publish) { slider.set_on_change(std::move(publish)); },
        model);
    auto node = std::static_pointer_cast<RenderSlider>(widget->create_render_node());
    check(node->value() == 10.f && writes == 1, "Explicit binding initializes the view once");
    node->set_value(20.f);
    check(model.get() == 20.f && writes == 1, "Unmodified input does not echo through the setter");

    auto id = model.subscribe([&](float value) {
        if (value > 60.f) model.set(60.f);
        else if (value > 50.f) model.set(50.f);
    });
    node->set_value(80.f);
    check(model.get() == 50.f && node->value() == 50.f && writes == 2, correction_message);
    model.unsubscribe(id);
    int before = writes;
    model.set(25.f);
    check(node->value() == 25.f && writes == before + 1, "External writes still reach the corrected view");

    auto old_publish = node->on_change_handler();
    WidgetPtr fixed = Slider(30.f);
    fixed->update_render_node(node);
    old_publish(45.f);
    check(model.get() == 25.f && node->value() == 30.f, "Detached explicit callbacks stay inactive");

    widget->update_render_node(node);
    id = model.subscribe([&](float value) {
        if (value == 80.f) {
            model.set(50.f);
            WidgetPtr replacement = Slider(35.f);
            replacement->update_render_node(node);
        }
    });
    node->set_value(80.f);
    model.unsubscribe(id);
    check(node->value() == 35.f && model.get() == 50.f,
          "A correction cannot overwrite a replacement installed during notification");
}

void test_review_form_cases() {
    test_binding_ownership();
    Property<float> borrowed{10.f};
    State<float> managed{10.f};
    check_explicit_two_way(borrowed, "Property binding applies the final synchronous correction once");
    check_explicit_two_way(managed, "State binding applies the final synchronous correction once");
    {
        auto setter = [](RenderSlider& slider, float value) { slider.set_value(value); };
        auto attach = [](RenderSlider& slider, auto publish) { slider.set_on_change(std::move(publish)); };
        std::shared_ptr<RenderSlider> node;
        std::weak_ptr<Property<float>> model;
        {
            State<float> local{10.f};
            model = local.shared();
            WidgetPtr description = Slider().step(5.f).bind_two_way(setter, attach, local);
            node = std::static_pointer_cast<RenderSlider>(description->create_render_node());
            local.set(32.f);
            check(node->value() == 30.f && local.get() == 32.f,
                  "A notifying setter cannot publish quantization back to the model");
        }
        auto saved = node->on_change_handler();
        node->set_value(45.f);
        check(!model.expired() && model.lock()->get() == 45.f, "Managed explicit binding outlives its description");
        node.reset();
        saved(50.f);
        check(model.expired(), "Retaining the publish callback does not retain an unbound model");
        {
            Property<float> local{10.f};
            WidgetPtr description = Slider().bind_two_way(setter, attach, local);
            node = std::static_pointer_cast<RenderSlider>(description->create_render_node());
        }
        node->set_value(20.f);
        check(node->value() == 20.f, "Input after borrowed property destruction is harmless");
    }
    State<bool> disabled{false};
    int changes = 0;
    WidgetPtr slider = Slider(42.f).on_change([&](float) { ++changes; })
        .bind(&RenderSlider::set_disabled, disabled);
    WidgetPtr checkbox = Checkbox("Check").checked(true).on_change([&](bool) { ++changes; })
        .bind(&RenderCheckbox::set_disabled, disabled);
    WidgetPtr toggle = ToggleSwitch().checked(true).on_change([&](bool) { ++changes; })
        .bind(&RenderToggleSwitch::set_disabled, disabled);
    auto s = std::static_pointer_cast<RenderSlider>(slider->create_render_node());
    auto c = std::static_pointer_cast<RenderCheckbox>(checkbox->create_render_node());
    auto t = std::static_pointer_cast<RenderToggleSwitch>(toggle->create_render_node());
    check(s->value() == 42.f, "Disabled binding keeps Slider initial value");
    check(c->checked(), "Disabled binding keeps Checkbox initial value");
    check(t->checked(), "Disabled binding keeps ToggleSwitch initial value");
    disabled.set(true);
    check(s->is_focus_disabled() && c->is_focus_disabled() && t->is_focus_disabled(),
          "Disabled binding remains live");
    disabled.set(false);
    check(changes == 0, "Initializing or disabling controls does not emit value changes");

    s->set_value(30.f);
    c->toggle();
    t->toggle();
    slider->update_render_node(s);
    checkbox->update_render_node(c);
    toggle->update_render_node(t);
    check(s->value() == 30.f && !c->checked() && !t->checked() && changes == 3,
          "Reapplying unrelated bindings preserves user input without duplicate events");

    slider = Slider(42.f).width(220.f).bind(&RenderSlider::set_disabled, disabled);
    slider->update_render_node(s);
    check(s->value() == 30.f, "A replacement Slider description with only style changes keeps input");
    slider = Slider(66.f).bind(&RenderSlider::set_disabled, disabled);
    slider->update_render_node(s);
    check(s->value() == 66.f, "A new Slider declaration applies alongside a disabled binding");

    State<float> model{10.f};
    int calls = 0;
    WidgetPtr corrected = Slider(42.f).range(0.f, 100.f).on_change([&](float value) {
        ++calls;
        if (value > 50.f) model.set(50.f);
    }).bind_two_way(model);
    auto bound = std::static_pointer_cast<RenderSlider>(corrected->create_render_node());
    check(bound->value() == 10.f && calls == 0, "Slider model overrides static value silently");
    corrected->update_render_node(bound);
    bound->set_value(80.f);
    check(model.get() == 50.f && bound->value() == 50.f && calls == 1,
          "Slider reflects on_change correction after exactly one user callback");
    model.set(25.f);
    check(bound->value() == 25.f && calls == 1, "External Slider update is silent after correction");

    State<bool> enabled{false};
    int corrections = 0;
    auto reject = [&](bool value) {
        ++corrections;
        if (value) enabled.set(false);
    };
    WidgetPtr check_widget = Checkbox().checked(true).on_change(reject).bind_two_way(enabled);
    WidgetPtr switch_widget = ToggleSwitch().checked(true).on_change(reject).bind_two_way(enabled);
    auto check_node = std::static_pointer_cast<RenderCheckbox>(check_widget->create_render_node());
    auto switch_node = std::static_pointer_cast<RenderToggleSwitch>(switch_widget->create_render_node());
    check(!check_node->checked() && !switch_node->checked() && corrections == 0,
          "Boolean models override checked declarations silently");
    check_node->toggle();
    switch_node->toggle();
    check(!enabled.get() && !check_node->checked() && !switch_node->checked() && corrections == 2,
          "Shared Checkbox and ToggleSwitch models reflect both corrections without recursion");
    enabled.set(true);
    check(check_node->checked() && switch_node->checked() && corrections == 2,
          "Both boolean controls still follow external updates silently");

    State<CheckState> tri{CheckState::Unchecked};
    int tri_changes = 0;
    WidgetPtr tri_widget = Checkbox().three_state(true).on_state_change([&](CheckState state) {
        ++tri_changes;
        if (state == CheckState::Checked) tri.set(CheckState::Indeterminate);
    }).bind_two_way(tri);
    auto tri_node = std::static_pointer_cast<RenderCheckbox>(tri_widget->create_render_node());
    tri_node->toggle();
    check(tri.get() == CheckState::Indeterminate && tri_node->state() == tri.get() && tri_changes == 1,
          "A three-state Checkbox accepts a corrected model state silently");
}
