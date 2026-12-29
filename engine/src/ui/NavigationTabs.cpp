#include "haylen/ui/NavigationTabs.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/Screen.hpp"

namespace haylen::ui {

NavigationTabs::NavigationTabs(Navigation& owner, Region value, std::vector<Tab> list, std::string_view initial) : navigation(owner), region(std::move(value)) {
    if (list.empty()) {
        throw std::invalid_argument("Navigation tabs need at least one tab.");
    }

    for (Tab& tab : list) {
        if (tab.id.empty()) {
            throw std::invalid_argument("Every navigation tab needs an id.");
        }

        if (!tab.root) {
            throw std::invalid_argument(std::format("The navigation tab \"{}\" needs a root.", tab.id));
        }

        if (std::ranges::any_of(entries, [&](const Entry& entry) { return entry.tab.id == tab.id; })) {
            throw std::invalid_argument(std::format("The navigation tab \"{}\" is given more than once.", tab.id));
        }

        entries.push_back({.tab = std::move(tab), .stack = nullptr});
    }

    selected = initial.empty() ? entries.front().tab.id : std::string(initial);
    static_cast<void>(find(selected));
}

NavigationTabs::~NavigationTabs() = default;

void NavigationTabs::checkOpen() const {
    if (closed) {
        throw std::logic_error("The navigation tabs are closed.");
    }
}

NavigationTabs::Entry& NavigationTabs::find(std::string_view id) {
    const auto found = std::ranges::find(entries, id, [](const Entry& entry) -> const std::string& { return entry.tab.id; });
    if (found == entries.end()) {
        throw std::invalid_argument(std::format("There is no navigation tab with the id \"{}\".", id));
    }

    return *found;
}

// The stack of a tab that does not show is hidden before its root joins, so the root builds its GUI only once its tab shows. A tab whose root fails keeps no stack.
const std::shared_ptr<NavigationStack>& NavigationTabs::open(Entry& entry) {
    if (entry.stack) {
        return entry.stack;
    }

    // The function that makes the root may close the tabs, which let go of it, and then no stack opens.
    const Factory make = entry.tab.root;
    std::shared_ptr<Screen> root = make();
    if (closed) {
        return entry.stack;
    }

    if (!root) {
        throw std::invalid_argument(std::format("The root of the navigation tab \"{}\" made no screen.", entry.tab.id));
    }

    std::shared_ptr<NavigationStack> stack = navigation.createStack({.region = region});
    stack->setShown(entry.tab.id == selected);
    try {
        stack->push(std::move(root), NavigationTransition::instant());
    } catch (...) {
        stack->close();
        throw;
    }

    entry.stack = std::move(stack);
    return entry.stack;
}

void NavigationTabs::select(std::string_view id) {
    checkOpen();
    Entry& entry = find(id);
    if (entry.tab.id == selected) {
        open(entry)->popToRoot();
        return;
    }

    // The function that makes the root of the tab and the hooks of the screens may select another tab, such as one that needs a login first, and then that selection stands and told its handlers already.
    const std::string previous = selected;
    const std::shared_ptr<NavigationStack>& next = open(entry);
    if (closed || selected != previous) {
        return;
    }

    selected = entry.tab.id;
    find(previous).stack->setShown(false);
    if (closed || selected != entry.tab.id) {
        return;
    }

    next->setShown(true);
    if (closed || selected != entry.tab.id) {
        return;
    }

    selectionChanged.emit(selected, previous);
}

const std::shared_ptr<NavigationStack>& NavigationTabs::getStack(std::string_view id) {
    checkOpen();
    const std::shared_ptr<NavigationStack>& stack = open(find(id));
    checkOpen();
    return stack;
}

const std::shared_ptr<NavigationStack>& NavigationTabs::getCurrent() {
    return getStack(selected);
}

bool NavigationTabs::goBackToFirst() {
    if (closed || entries.front().tab.id == selected) {
        return false;
    }

    select(entries.front().tab.id);
    return true;
}

std::vector<std::string> NavigationTabs::getTabIds() const {
    std::vector<std::string> ids;
    for (const Entry& entry : entries) {
        ids.push_back(entry.tab.id);
    }

    return ids;
}

bool NavigationTabs::hasTab(std::string_view id) const noexcept {
    return std::ranges::any_of(entries, [id](const Entry& entry) { return entry.tab.id == id; });
}

std::shared_ptr<NavigationStack> NavigationTabs::findStack(std::string_view id) const noexcept {
    const auto found = std::ranges::find_if(entries, [id](const Entry& entry) { return entry.tab.id == id; });
    return found != entries.end() ? found->stack : nullptr;
}

// The roots and the handlers go with the tabs, since a function of the app that they keep may keep its owner alive.
void NavigationTabs::close() {
    if (closed) {
        return;
    }

    closed = true;
    selectionChanged.clear();
    for (Entry& entry : entries) {
        entry.tab.root = nullptr;
        if (entry.stack) {
            entry.stack->close();
        }
    }

    navigation.forget(*this);
}

} // namespace haylen::ui
