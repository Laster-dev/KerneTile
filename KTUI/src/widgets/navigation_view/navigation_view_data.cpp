#include <ktui/widgets/navigation_view/navigation_view_data.hpp>

namespace ktui {

NavigationViewItem NavigationViewItem::header(std::string title) {
    return NavigationViewItem(std::move(title)).kind(NavigationItemKind::Header);
}

NavigationViewItem NavigationViewItem::separator() {
    return NavigationViewItem().kind(NavigationItemKind::Separator);
}

} // namespace ktui
