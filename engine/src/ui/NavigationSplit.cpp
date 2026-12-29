#include "haylen/ui/NavigationSplit.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/Screen.hpp"

namespace haylen::ui {

NavigationSplit::NavigationSplit(Navigation& owner, Region primaryRegion, Region detailRegion, std::shared_ptr<Screen> root, Factory placeholderFactory, bool startCollapsed) : navigation(owner), placeholder(std::move(placeholderFactory)), collapsed(startCollapsed) {
    if (!root) {
        throw std::invalid_argument("A navigation split needs the root screen of its list.");
    }

    primary = navigation.createStack({.region = std::move(primaryRegion), .root = std::move(root)});
    detail = navigation.createStack({.region = std::move(detailRegion)});
    primaryChanged = core::ScopedConnection(primary->changed.connect([this](NavigationStack&) { followPrimary(); }));
    if (collapsed) {
        return;
    }

    // A placeholder that fails leaves no stack of the split behind.
    try {
        showPlaceholder();
    } catch (...) {
        primary->close();
        detail->close();
        throw;
    }
}

NavigationSplit::~NavigationSplit() = default;

void NavigationSplit::checkOpen() const {
    if (closed) {
        throw std::logic_error("The navigation split is closed.");
    }
}

void NavigationSplit::followPrimary() {
    if (detailStart && primary->size() <= *detailStart) {
        detailStart.reset();
    }
}

void NavigationSplit::showDetail(std::shared_ptr<Screen> screen, const std::optional<NavigationTransition>& transition) {
    checkOpen();
    if (collapsed) {
        primary->settle();
        checkOpen();
        const std::size_t start = detailStart.value_or(primary->size());
        const std::vector<std::shared_ptr<Screen>>& list = primary->getScreens();
        std::vector<std::shared_ptr<Screen>> next(list.begin(), std::next(list.begin(), static_cast<std::ptrdiff_t>(start)));
        next.push_back(std::move(screen));

        // The start stands before the change, so a hook of the detail that takes it away finds it, and a detail that the stack refuses leaves the one before it.
        const std::optional<std::size_t> before = std::exchange(detailStart, start);
        try {
            primary->replaceAll(std::move(next), transition.value_or(NavigationTransition{}));
        } catch (...) {
            detailStart = before;
            throw;
        }

        return;
    }

    // A detail that the stack refuses leaves the placeholder, and a hook that clears the detail again shows a placeholder of its own.
    const std::shared_ptr<Screen> covered = placeholderScreen;
    detail->replaceAll({std::move(screen)}, transition.value_or(NavigationTransition::instant()));
    if (placeholderScreen == covered) {
        placeholderScreen.reset();
    }
}

void NavigationSplit::clearDetail(const std::optional<NavigationTransition>& transition) {
    checkOpen();
    if (collapsed) {
        primary->settle();
        if (!detailStart) {
            return;
        }

        const std::vector<std::shared_ptr<Screen>>& list = primary->getScreens();
        primary->replaceAll({list.begin(), std::next(list.begin(), static_cast<std::ptrdiff_t>(*detailStart))}, transition.value_or(NavigationTransition{}));
        return;
    }

    if (!hasDetail()) {
        return;
    }

    detail->replaceAll({}, transition.value_or(NavigationTransition::instant()));
    showPlaceholder();
}

bool NavigationSplit::hasDetail() const noexcept {
    if (collapsed) {
        return detailStart.has_value();
    }

    return !detail->empty() && detail->getTop() != placeholderScreen;
}

std::vector<std::shared_ptr<Screen>> NavigationSplit::getDetailScreens() const {
    if (!hasDetail()) {
        return {};
    }

    const std::vector<std::shared_ptr<Screen>>& screens = (collapsed ? primary : detail)->getScreens();
    const auto first = static_cast<std::ptrdiff_t>(std::min(detailStart.value_or(0), screens.size()));
    return {std::next(screens.begin(), first), screens.end()};
}

// Collapsing moves the detail screens on top of the list, and expanding moves them back, with their GUIs and their state. The placeholder only shows in the detail area.
void NavigationSplit::setCollapsed(bool value) {
    checkOpen();
    if (collapsed == value) {
        return;
    }

    collapsed = value;
    if (value) {
        dropPlaceholder();
        std::vector<std::shared_ptr<Screen>> moved = detail->detach(0);
        if (moved.empty()) {
            return;
        }

        primary->settle();
        detailStart = primary->size();
        primary->attach(std::move(moved));
        return;
    }

    if (!detailStart) {
        showPlaceholder();
        return;
    }

    const std::size_t start = *detailStart;
    detailStart.reset();
    detail->attach(primary->detach(start));
}

void NavigationSplit::showPlaceholder() {
    if (!placeholder || !detail->empty()) {
        return;
    }

    std::shared_ptr<Screen> screen = placeholder();
    if (!screen) {
        throw std::invalid_argument("The placeholder of a navigation split made no screen.");
    }

    placeholderScreen = screen;
    detail->push(std::move(screen), NavigationTransition::instant());
}

void NavigationSplit::dropPlaceholder() {
    if (!placeholderScreen || detail->getTop() != placeholderScreen) {
        placeholderScreen.reset();
        return;
    }

    placeholderScreen.reset();
    detail->replaceAll({}, NavigationTransition::instant());
}

void NavigationSplit::close() {
    if (closed) {
        return;
    }

    closed = true;
    placeholder = nullptr;
    primaryChanged.disconnect();
    primary->close();
    detail->close();
    navigation.forget(*this);
}

} // namespace haylen::ui
