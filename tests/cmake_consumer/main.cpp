#include <ktui/ktui.hpp>

int main() {
    ktui::WidgetPtr widget = ktui::Slider(42.f);
    auto slider = std::static_pointer_cast<ktui::RenderSlider>(widget->create_render_node());
    if (!slider || slider->value() != 42.f) return 1;

    ktui::State<float> value{10.f};
    auto observer = value.subscribe([&](float v) {
        if (v > 50.f) value.set(50.f);
    });
    ktui::WidgetPtr bound = ktui::Slider().bind_two_way(
        [](ktui::RenderSlider& s, float v) { s.set_value(v, false); },
        [](ktui::RenderSlider& s, auto publish) { s.set_on_change(std::move(publish)); }, value);
    bound->update_render_node(slider);
    slider->set_value(80.f);
    value.unsubscribe(observer);
    if (value.get() != 50.f || slider->value() != 50.f) return 4;

    ktui::WidgetPtr parent = ktui::VStack{bound};
    auto root = parent->create_render_node();
    std::weak_ptr<ktui::RenderBox> target = bound->render_node();
    {
        ktui::DeferredUnmountQueue::DispatchScope scope;
        ktui::WidgetPtr empty = ktui::VStack{};
        empty->update_render_node(root);
        if (root->first_child() || target.expired()) return 5;
    }
    if (!target.expired()) return 6;

    struct Task { std::string id, name; };
    ktui::ListState<Task> tasks{{"a", "build"}, {"b", "build"}};
    ktui::State<std::vector<std::string>> selected{std::vector<std::string>{"b"}};
    ktui::WidgetPtr table = ktui::DataGrid()
        .columns({ktui::DataGridColumn("Name")})
        .bind_rows(tasks,
            [](const Task& t) { return std::vector<std::string>{t.name}; },
            [](const Task& t) { return t.id; })
        .bind_selected_ids(selected);
    auto grid = std::static_pointer_cast<ktui::RenderDataGrid>(table->create_render_node());
    if (grid->selected_row() != 1) return 2;
    tasks.replace_all({{"b", "test"}, {"a", "build"}});
    return grid->selected_row() == 0 && grid->selected_ids() == selected.get() ? 0 : 3;
}
