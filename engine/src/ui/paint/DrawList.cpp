#include "haylen/ui/paint/DrawList.hpp"

#include <algorithm>
#include <span>
#include <utility>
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

void DrawList::addNested(Nested value) {
    draws.add<graphics2d::DrawList2D::Mark>().value = kFirstNested + static_cast<std::uint32_t>(nested.size());
    nested.push_back(std::move(value));
}

math::Rect2D DrawList::getBounds() const {
    math::Rect2D bounds = draws.getBounds();
    for (const Nested& entry : nested) {
        const math::Rect2D painted = entry.list->getBounds();
        if (!painted.isEmpty()) {
            const math::Rect2D placed = painted.translated(entry.origin);
            bounds = bounds.isEmpty() ? placed : bounds.merged(placed);
        }
    }

    return bounds;
}

const DrawList::Nested* DrawList::findNested(const graphics2d::DrawList2D::Mark& mark) const noexcept {
    return mark.value >= kFirstNested ? &nested[mark.value - kFirstNested] : nullptr;
}

std::uint32_t DrawList::getLayerMark(PaintLayer layer) noexcept {
    return kFirstLayer + static_cast<std::uint32_t>(layer);
}

std::optional<PaintLayer> DrawList::findLayer(const graphics2d::DrawList2D::Mark& mark) noexcept {
    if (mark.value < kFirstLayer || mark.value >= kFirstNested) {
        return std::nullopt;
    }

    return static_cast<PaintLayer>(mark.value - kFirstLayer);
}

} // namespace haylen::ui
