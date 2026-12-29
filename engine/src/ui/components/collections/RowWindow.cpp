#include "ui/components/collections/RowWindow.hpp"

#include <algorithm>
#include <limits>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"

namespace haylen::ui {

RowWindow::Reach RowWindow::getReach(Context& context) {
    if (context.getAccessibility().isEnabled()) {
        return {.top = std::numeric_limits<float>::lowest(), .bottom = std::numeric_limits<float>::max()};
    }

    const std::optional<math::Rect2D> clip = context.getClip();
    return clip ? Reach{.top = clip->y - clip->height, .bottom = clip->getBottom() + clip->height} : Reach{};
}

void RowWindow::choose(std::size_t first, std::size_t last, std::size_t count, std::initializer_list<std::optional<std::size_t>> kept) {
    rows.clear();
    for (std::size_t index = first; index < std::min(last, count); ++index) {
        rows.push_back(index);
    }

    if (count > 0) {
        rows.push_back(0);
        rows.push_back(count - 1);
    }

    for (const std::optional<std::size_t> index : kept) {
        if (index && *index < count) {
            rows.push_back(*index > 0 ? *index - 1 : *index);
            rows.push_back(*index);
            rows.push_back(std::min(*index + 1, count - 1));
        }
    }

    std::ranges::sort(rows);
    const auto repeated = std::ranges::unique(rows);
    rows.erase(repeated.begin(), repeated.end());
}

void RowWindow::note(Context& context, ItemStack::Id item, std::size_t index, std::string_view id) {
    if (context.getFocus().getFocusedTarget() != item) {
        return;
    }

    found = true;
    focusedIndex = index;
    if (focused != id) {
        focused = id;
    }
}

void RowWindow::end() noexcept {
    if (!found) {
        focused.clear();
    }
}

} // namespace haylen::ui
