#include "haylen/ui/NavigationStack.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Screen.hpp"

namespace haylen::ui {

NavigationStack::NavigationStack(Navigation& owner, Region value) : navigation(owner), region(std::move(value)) {}

NavigationStack::~NavigationStack() = default;

void NavigationStack::push(std::shared_ptr<Screen> screen, const NavigationTransition& transition) {
    checkOpen();
    settle();
    std::vector<std::shared_ptr<Screen>> next = screens;
    next.push_back(std::move(screen));
    apply(std::move(next), transition);
}

// A stack with one screen or none stays as it is, since nothing lies under its top screen.
void NavigationStack::pop(const NavigationTransition& transition) {
    checkOpen();
    if (screens.size() < 2) {
        return;
    }

    settle();
    if (screens.size() < 2) {
        return;
    }

    apply({screens.begin(), std::prev(screens.end())}, transition);
}

void NavigationStack::popTo(const Screen& screen, const NavigationTransition& transition) {
    checkOpen();
    settle();
    const auto found = std::ranges::find(screens, &screen, [](const std::shared_ptr<Screen>& entry) { return entry.get(); });
    if (found == screens.end()) {
        throw std::invalid_argument("The navigation stack does not hold the screen to pop to.");
    }

    apply({screens.begin(), std::next(found)}, transition);
}

void NavigationStack::popToRoot(const NavigationTransition& transition) {
    checkOpen();
    if (screens.size() < 2) {
        return;
    }

    settle();
    if (screens.size() < 2) {
        return;
    }

    apply({screens.front()}, transition);
}

void NavigationStack::replace(std::shared_ptr<Screen> screen, const NavigationTransition& transition) {
    checkOpen();
    settle();
    std::vector<std::shared_ptr<Screen>> next = screens;
    if (!next.empty()) {
        next.pop_back();
    }

    next.push_back(std::move(screen));
    apply(std::move(next), transition);
}

void NavigationStack::replaceAll(std::vector<std::shared_ptr<Screen>> next, const NavigationTransition& transition) {
    checkOpen();
    apply(std::move(next), transition);
}

// The screens leave from the top down, each one as it would leave through a pop.
void NavigationStack::close() {
    if (closed) {
        return;
    }

    // A hook of the change that ends here may close the stack itself.
    settle();
    if (closed) {
        return;
    }

    closed = true;
    std::vector<std::shared_ptr<Screen>> leaving = std::exchange(screens, {});
    for (auto screen = leaving.rbegin(); screen != leaving.rend(); ++screen) {
        release(*screen);
    }

    changed.clear();
    navigation.forget(*this);
}

void NavigationStack::checkOpen() const {
    if (closed) {
        throw std::logic_error("The navigation stack is closed.");
    }
}

void NavigationStack::checkJoining(const std::vector<std::shared_ptr<Screen>>& next) const {
    for (const std::shared_ptr<Screen>& screen : next) {
        if (!screen) {
            throw std::invalid_argument("A navigation stack holds screens, and one of them is missing.");
        }

        if (std::ranges::count(next, screen) > 1) {
            throw std::invalid_argument("A navigation stack holds each screen once.");
        }

        const std::shared_ptr<NavigationStack> holder = screen->getStack();
        if ((holder && holder.get() != this) || screen->getPresentation()) {
            throw std::invalid_argument("The screen already shows in another navigation stack or in a presentation.");
        }
    }
}

bool NavigationStack::isActive() const {
    return shown && !closed && navigation.isHostShowing(*this);
}

void NavigationStack::setShown(bool value) {
    if (shown == value) {
        return;
    }

    settle();
    const bool before = isActive();
    shown = value;
    const std::shared_ptr<Screen> top = getTop();
    if (!top || before == isActive()) {
        return;
    }

    if (value) {
        navigation.showAtOnce(*top);
        return;
    }

    navigation.hideAtOnce(*top);
}

// The screens that join take their place first, and the hooks and then the handlers of the change run once the list is whole, so one that changes the stack finds it in order and finishes this change before its own.
void NavigationStack::apply(std::vector<std::shared_ptr<Screen>> next, const NavigationTransition& transition) {
    checkJoining(next);
    NavigationEffects::Played effect = navigation.getEffects().get(transition.effect);

    // The hooks of the change that ends here may close the stack, which then takes no screens.
    settle();
    checkOpen();

    const std::shared_ptr<Screen> outgoing = getTop();
    const std::shared_ptr<Screen> incoming = next.empty() ? nullptr : next.back();
    std::vector<std::shared_ptr<Screen>> removed;
    std::vector<std::shared_ptr<Screen>> joined;
    for (const std::shared_ptr<Screen>& screen : screens) {
        if (std::ranges::find(next, screen) == next.end()) {
            removed.push_back(screen);
        }
    }

    for (const std::shared_ptr<Screen>& screen : next) {
        if (std::ranges::find(screens, screen) == screens.end()) {
            joined.push_back(screen);
        }
    }

    const bool backward = incoming && incoming != outgoing && std::ranges::find(screens, incoming) != screens.end();
    screens = std::move(next);
    ++generation;
    const std::uint64_t started = generation;
    const std::shared_ptr<NavigationStack> self = shared_from_this();
    for (const std::shared_ptr<Screen>& screen : joined) {
        navigation.place(*screen, self);
    }

    const bool moves = outgoing != incoming;
    change = Change{.outgoing = moves ? outgoing : nullptr, .incoming = moves ? incoming : nullptr, .removed = std::move(removed), .transition = transition, .effect = std::move(effect), .backward = backward};
    if (isActive() && change->outgoing) {
        navigation.beginDisappear(*change->outgoing);
    }

    if (generation == started && change && isActive() && change->incoming) {
        navigation.beginAppear(*change->incoming);
    }

    // A hook that changed the stack told the handlers of its own change, while one that only showed or hid the stack finished this change, which the handlers still hear.
    if (generation != started) {
        return;
    }

    changed.emit(*this);

    // A handler of the change that changed the stack or showed or hid it finished this change already.
    if (generation != started || !change) {
        return;
    }

    if (!isActive() || change->transition.isInstant() || !change->incoming || !change->outgoing) {
        finish();
    }
}

void NavigationStack::finish() {
    if (!change) {
        return;
    }

    Change ended = std::move(*change);
    change.reset();
    endShared(ended);

    if (ended.outgoing && ended.outgoing->getState() == Screen::State::Disappearing) {
        navigation.endDisappear(*ended.outgoing);
    }

    if (ended.incoming && ended.incoming->getState() == Screen::State::Appearing) {
        navigation.endAppear(*ended.incoming);
    }

    for (const std::shared_ptr<Screen>& screen : ended.removed) {
        release(screen);
    }
}

void NavigationStack::settle() {
    while (change) {
        finish();
    }
}

// A screen that still shows hears that it leaves before it is removed.
void NavigationStack::release(const std::shared_ptr<Screen>& screen) {
    navigation.hideAtOnce(*screen);
    navigation.removeScreen(*screen);
}

// The first step only starts the move, since its time went to the frame that built the screen, so a heavy screen slides in from its start.
void NavigationStack::advance(float deltaSeconds) {
    if (!change) {
        return;
    }

    if (!change->moving) {
        change->moving = navigation.isReady(*change->incoming) || change->waited >= Navigation::kReadyWait;
        change->waited += deltaSeconds;
        if (!change->moving) {
            return;
        }

        pairShared();
    } else {
        change->elapsed += deltaSeconds;
    }

    // A change whose effect left ends at once, since nothing poses its screens any longer.
    if (change->elapsed >= change->transition.duration || change->effect.get() == nullptr) {
        finish();
        return;
    }

    flyShared();
}

// Reduced motion keeps every node in its screen, and a name that the screen that leaves holds more than once pairs its first node. Each flight keeps the place of its source as the change starts and the area of the stack at rest, so the screens move beneath it.
void NavigationStack::pairShared() {
    const std::shared_ptr<Gui>& from = change->outgoing->getGui();
    const std::shared_ptr<Gui>& to = change->incoming->getGui();
    const Component* host = region.gui != nullptr ? region.gui->find(region.node) : nullptr;
    if (from == nullptr || to == nullptr || host == nullptr || navigation.isMotionReduced()) {
        return;
    }

    const math::Rect2D area = host->getBounds();
    std::vector<Component*> leaving;
    std::vector<Component*> coming;
    from->collectShared(leaving);
    to->collectShared(coming);
    for (Component* node : coming) {
        const auto source = std::ranges::find(leaving, node->getCommon().transitionId, [](const Component* entry) { return entry->getCommon().transitionId; });
        if (source == leaving.end() || (*source)->getDrawnFrame() == 0) {
            continue;
        }

        const SharedElement& element = change->shared.emplace_back(SharedElement{.outgoing = (*source)->getHandle(), .incoming = node->getHandle(), .source = (*source)->getBounds(), .area = area});
        from->setSharedHidden(**source, true);
        to->shareFrom(*node, element.source, element.area, 0.0F);
    }
}

void NavigationStack::flyShared() {
    const float progress = getProgress();
    const std::shared_ptr<Gui>& to = change->incoming->getGui();
    for (const SharedElement& element : change->shared) {
        if (Component* node = to != nullptr ? to->findNode(element.incoming) : nullptr) {
            to->shareFrom(*node, element.source, element.area, progress);
        }
    }
}

void NavigationStack::endShared(const Change& ended) {
    if (ended.shared.empty()) {
        return;
    }

    const std::shared_ptr<Gui>& from = ended.outgoing->getGui();
    const std::shared_ptr<Gui>& to = ended.incoming->getGui();
    for (const SharedElement& element : ended.shared) {
        if (Component* source = from != nullptr ? from->findNode(element.outgoing) : nullptr) {
            from->setSharedHidden(*source, false);
        }

        if (Component* node = to != nullptr ? to->findNode(element.incoming) : nullptr) {
            to->setSharedHidden(*node, false);
        }
    }
}

float NavigationStack::getProgress() const {
    if (!change || change->transition.duration <= 0.0F) {
        return 1.0F;
    }

    const float linear = std::clamp(change->elapsed / change->transition.duration, 0.0F, 1.0F);
    return change->transition.ease.apply(linear);
}

// The new top of the stack shows at once, without a transition.
std::vector<std::shared_ptr<Screen>> NavigationStack::detach(std::size_t index) {
    settle();
    const auto first = std::next(screens.begin(), static_cast<std::ptrdiff_t>(std::min(index, screens.size())));
    std::vector<std::shared_ptr<Screen>> moved(first, screens.end());
    screens.erase(first, screens.end());

    const std::shared_ptr<Screen> top = getTop();
    if (top && isActive()) {
        navigation.showAtOnce(*top);
    }

    changed.emit(*this);
    return moved;
}

// The top screen that the moved screens cover disappears at once, and the moved top shows when the stack does.
void NavigationStack::attach(std::vector<std::shared_ptr<Screen>> moved) {
    settle();
    if (moved.empty()) {
        return;
    }

    const std::shared_ptr<Screen> covered = getTop();
    if (covered) {
        navigation.hideAtOnce(*covered);
    }

    const std::shared_ptr<NavigationStack> self = shared_from_this();
    for (std::shared_ptr<Screen>& screen : moved) {
        screens.push_back(std::move(screen));
        navigation.place(*screens.back(), self);
    }

    const std::shared_ptr<Screen> top = getTop();
    if (isActive()) {
        navigation.showAtOnce(*top);
    } else {
        navigation.hideAtOnce(*top);
    }

    changed.emit(*this);
}

} // namespace haylen::ui
