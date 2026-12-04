#include <ktui/widgets/menu_flyout/menu_flyout_data.hpp>

namespace ktui {

MenuFlyoutItem MenuFlyoutItem::separator() {
    return MenuFlyoutItem().is_separator(true);
}

MenuFlyoutItem MenuFlyoutItem::widget(WidgetPtr w, float height) {
    return MenuFlyoutItem().custom_widget(std::move(w)).custom_height(height);
}

} // namespace ktui
