#include "haylen/ui/paint/DrawList.hpp"

#include <algorithm>

namespace haylen::ui {

std::size_t DrawList::findChildren() const noexcept {
    const std::span<const Command> recorded = getCommands();
    const auto found = std::ranges::find_if(recorded, [](const Command& command) { return std::holds_alternative<Children>(command); });
    return static_cast<std::size_t>(found - recorded.begin());
}

bool DrawList::hasLayer(PaintLayer layer) const noexcept {
    for (const Command& command : getCommands()) {
        const Layer* placed = std::get_if<Layer>(&command);
        if (placed != nullptr && placed->layer == layer) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::ui
