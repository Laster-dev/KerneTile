#pragma once

template<class Radio, class RenderRadio>
void check_radio_semantics() {
    int calls = 0, last_value = 0;
    WidgetPtr widget = Radio("Example").value(7).selected_value(0).on_change([&](int value) {
        ++calls;
        last_value = value;
    });
    auto radio = std::static_pointer_cast<RenderRadio>(widget->create_render_node());
    radio->layout(BoxConstraints::tight(Vec2{160.f, 32.f}));
    A11yTree tree;
    OverlayManager overlays;
    const auto verify = [&](uint32_t expected, const char* message) {
        tree.rebuild(radio.get(), overlays, nullptr, 0.f, Vec2{320.f, 200.f}, "Radio");
        const auto* node = tree.find_node(radio->a11y_id());
        constexpr uint32_t mask = A11yState_Focusable | A11yState_Disabled | A11yState_Checked | A11yState_Selected;
        check(node && node->info.role == A11yRole::RadioButton && node->info.name == "Example"
              && (node->info.state & mask) == expected, message);
    };
    const auto perform = [&](A11yActionKind kind) {
        A11yAction action{};
        action.kind = kind;
        return radio->handle_input_message(InputMessage::make_semantics(&action)) == InputMessageResult::Handled;
    };
    verify(A11yState_Focusable, "Unselected radio exposes its name, role and focusability");
    check(!perform(A11yActionKind::SetValue) && calls == 0 && !radio->checked(),
          "An unsupported action leaves the radio unchanged");
    check(perform(A11yActionKind::Select) && calls == 1 && last_value == 7,
          "Semantic selection calls the radio handler once with its value");
    verify(A11yState_Focusable | A11yState_Checked | A11yState_Selected, "Selected radio exposes checked state");
    radio->set_disabled(true);
    verify(A11yState_Disabled | A11yState_Checked | A11yState_Selected, "Disabled radio remains in the semantic tree");
    check(radio->is_focus_disabled() && !perform(A11yActionKind::Select) && !perform(A11yActionKind::Invoke)
          && calls == 1, "Disabled radio rejects semantic activation");
    radio->set_checked(false, false);
    verify(A11yState_Disabled, "Disabled unselected radio retains its name and role");
    radio->set_disabled(false);
    check(perform(A11yActionKind::Invoke) && radio->checked() && calls == 2,
          "Re-enabled radio supports semantic invocation");

    State<bool> disabled{true};
    WidgetPtr bound = Radio("Example").value(7).selected_value(7).bind(&RenderRadio::set_disabled, disabled);
    radio = std::static_pointer_cast<RenderRadio>(bound->create_render_node());
    radio->layout(BoxConstraints::tight(Vec2{160.f, 32.f}));
    verify(A11yState_Disabled | A11yState_Checked | A11yState_Selected,
           "Disabled binding preserves the declared selection");
    disabled.set(false);
    verify(A11yState_Focusable | A11yState_Checked | A11yState_Selected,
           "Enabling a bound radio preserves its selection");

    State<int> selected{0};
    WidgetPtr corrected = Radio("Example").value(7).on_change([&](int) {
        ++calls;
        selected.set(0);
    }).bind_two_way(selected);
    corrected->update_render_node(radio);
    check(perform(A11yActionKind::Select) && calls == 3 && selected.get() == 0,
          "Selecting a bound radio respects the model correction and invokes one callback");
    verify(A11yState_Focusable, "Radio semantics reflect the corrected model");
}

void test_review_radio_cases() {
    check_radio_semantics<RadioButton, RenderRadioButton>();
    check_radio_semantics<RadioCard, RenderRadioCard>();
}
