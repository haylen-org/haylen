#include "ui/ContractChildren.hpp"

#include <format>

#include "haylen/core/ContractError.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

std::uint32_t ContractChildren::getCount() noexcept {
    return static_cast<std::uint32_t>(children.size());
}

math::Vec2 ContractChildren::measure(std::uint32_t index, math::Vec2 available) {
    return at(index).measure(layout, Constraints::fromRoom(available));
}

void ContractChildren::place(std::uint32_t index, math::Rect2D bounds) {
    at(index).arrange(layout, bounds);
    placed[index] = true;
}

Component& ContractChildren::at(std::uint32_t index) const {
    if (index >= children.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The node has {} children, so it has no child {}.", children.size(), index));
    }

    return *children[index];
}

} // namespace haylen::ui
