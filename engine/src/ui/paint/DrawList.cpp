#include "haylen/ui/paint/DrawList.hpp"

#include <algorithm>
#include <span>
#include <variant>

namespace haylen::ui {

std::size_t DrawList::findChildren() const noexcept {
    const std::span<const graphics2d::DrawList2D::Command> recorded = draws.getCommands();
    // clang-format off
    const auto found = std::ranges::find_if(recorded, [](const graphics2d::DrawList2D::Command& command) {
        const auto* mark = std::get_if<graphics2d::DrawList2D::Mark>(&command);
        return mark != nullptr && mark->value == kChildren;
    });
    // clang-format on
    return static_cast<std::size_t>(found - recorded.begin());
}

bool DrawList::hasLayer(PaintLayer layer) const noexcept {
    const std::uint32_t value = getLayerMark(layer);
    for (const graphics2d::DrawList2D::Command& command : draws.getCommands()) {
        const auto* mark = std::get_if<graphics2d::DrawList2D::Mark>(&command);
        if (mark != nullptr && mark->value == value) {
            return true;
        }
    }

    return false;
}

std::uint32_t DrawList::getLayerMark(PaintLayer layer) noexcept {
    return kFirstLayer + static_cast<std::uint32_t>(layer);
}

std::optional<PaintLayer> DrawList::findLayer(const graphics2d::DrawList2D::Mark& mark) noexcept {
    if (mark.value < kFirstLayer) {
        return std::nullopt;
    }

    return static_cast<PaintLayer>(mark.value - kFirstLayer);
}

} // namespace haylen::ui
