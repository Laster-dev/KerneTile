#include <ktui/widgets/navigation_view/navigation_view_data.hpp>

namespace ktui {

NavigationViewItem NavigationViewItem::header(std::string title) {
    NavigationViewItem it;
    it.kind = NavigationItemKind::Header;
    it.label = std::move(title);
    return it;
}

NavigationViewItem NavigationViewItem::separator() {
    NavigationViewItem it;
    it.kind = NavigationItemKind::Separator;
    return it;
}

} // namespace ktui
