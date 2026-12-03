#include <ktui/widgets/command_bar/command_bar_data.hpp>

namespace ktui {

CommandBarItem CommandBarItem::separator() {
    CommandBarItem it;
    it.is_separator = true;
    return it;
}

} // namespace ktui
