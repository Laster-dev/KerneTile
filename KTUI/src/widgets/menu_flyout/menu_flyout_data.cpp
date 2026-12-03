#include <ktui/widgets/menu_flyout/menu_flyout_data.hpp>

namespace ktui {

MenuFlyoutItem MenuFlyoutItem::separator() {
    MenuFlyoutItem it;
    it.is_separator = true;
    return it;
}

MenuFlyoutItem MenuFlyoutItem::widget(WidgetPtr w, float height) {
    MenuFlyoutItem it;
    it.custom_widget = std::move(w);
    it.custom_height = height;
    return it;
}

} // namespace ktui
