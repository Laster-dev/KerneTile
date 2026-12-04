#include <ktui/widgets/command_bar/command_bar_data.hpp>

namespace ktui {

CommandBarItem CommandBarItem::separator() {
    return CommandBarItem().is_separator(true);
}

} // namespace ktui
