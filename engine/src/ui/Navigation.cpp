#include "haylen/ui/Navigation.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/NavigationEffect.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/AlertScreen.hpp"
#include "ui/MessageContent.hpp"

namespace haylen::ui {

// clang-format off
Navigation::Navigation(core::Engine& owner, Ui& plugin) : engine(owner), ui(plugin) {
    linkConnection = core::ScopedConnection(engine.getEvents().on<core::Engine::LinkOpened>([this](const core::Engine::LinkOpened& link, core::EventBus::Event&) {
        launchLink = link.url;
    }));

    events = engine.getClient<core::EventsClient>();
    const auto types = engine.getClient<core::TypesClient>();
    appearedType = NavigationClient::ScreenAppeared::addType(types);
    disappearedType = NavigationClient::ScreenDisappeared::addType(types);
}
// clang-format on

Navigation::~Navigation() = default;

std::shared_ptr<NavigationStack> Navigation::createStack(StackOptions options) {
    checkRegion(options.region);
    auto stack = std::make_shared<NavigationStack>(*this, std::move(options.region));
    stacks.push_back(stack);
    if (!options.root) {
        return stack;
    }

    try {
        stack->push(std::move(options.root), NavigationTransition::instant());
    } catch (...) {
        stack->close();
        throw;
    }

    return stack;
}

std::shared_ptr<NavigationTabs> Navigation::createTabs(TabsOptions options) {
    checkRegion(options.region);
    auto created = std::make_shared<NavigationTabs>(*this, std::move(options.region), std::move(options.tabs), options.selected);
    tabs.push_back(created);
    try {
        static_cast<void>(created->getCurrent());
    } catch (...) {
        created->close();
        throw;
    }

    return created;
}

std::shared_ptr<NavigationSplit> Navigation::createSplit(SplitOptions options) {
    checkRegion(options.primary);
    checkRegion(options.detail);
    auto created = std::make_shared<NavigationSplit>(*this, std::move(options.primary), std::move(options.detail), std::move(options.root), std::move(options.placeholder), options.collapsed);
    splits.push_back(created);

    // Showing a restored detail runs the hooks of the app, which may create or close routers.
    const std::vector<std::shared_ptr<Router>> waiting = routers;
    for (const std::shared_ptr<Router>& router : waiting) {
        router->showWaitingDetails(*created);
    }

    return created;
}

// A modal presentation keeps the focus of the GUIs under it, which goes back where it was once the presentation left.
std::shared_ptr<Presentation> Navigation::present(std::shared_ptr<Screen> screen, Presentation::Options options) {
    auto created = std::make_shared<Presentation>(*this, std::move(screen), std::move(options));
    if (created->isModal()) {
        ui.getFocus().parkFocus();
    }

    presentations.push_back(created);
    created->open();
    return created;
}

const Navigation::Alert::Action* Navigation::Alert::findCancel() const noexcept {
    const auto found = std::ranges::find(actions, Role::Cancel, &Action::role);
    return found != actions.end() ? &*found : nullptr;
}

// A router that keeps the state of the navigation builds again what the run before it kept, and a router whose state fails to build closes, so the links keep waiting for a router that opens them.
std::shared_ptr<Router> Navigation::createRouter(Router::Options options) {
    const bool restores = options.restore;
    const bool links = options.links;
    auto created = std::make_shared<Router>(*this, engine, std::move(options));
    routers.push_back(created);

    try {
        if (restores) {
            restoreState(*created);
        }
    } catch (...) {
        created->close();
        throw;
    }

    if (links && !routed) {
        routed = true;
        linkConnection.disconnect();
    }

    return created;
}

void Navigation::restoreState(Router& router) {
    const auto store = engine.findClient<storage::ResumeStoreClient>();
    if (!store.isPresent()) {
        return;
    }

    const storage::ResumeStoreClient::Restored restored = store.getRestored(kResumeSection);
    if (!restored.value.empty()) {
        router.restore(storage::StoredJson::parse(restored.value, "The state of the navigation that the resume store restored"));
    }
}

std::shared_ptr<NavigationSplit> Navigation::findSplit(const Screen& host) const {
    const auto found = std::ranges::find_if(splits, [&host](const std::shared_ptr<NavigationSplit>& split) { return host.getGui() && split->getPrimary()->getRegion().gui == host.getGui(); });
    return found != splits.end() ? *found : nullptr;
}

// An alert fades in as a dialog, which the person leaves only through its cancel action. An action sheet points at its anchor as a popover on a wide screen, and rises as a sheet as tall as its actions on a compact one or without an anchor, and a tap outside it cancels it.
std::shared_ptr<Presentation> Navigation::presentAlert(Alert alert) {
    auto screen = std::make_shared<AlertScreen>(ui, std::move(alert));
    const Alert& shown = screen->getAlert();
    Presentation::Options options{.dismissible = shown.findCancel() != nullptr};
    if (shown.style == Alert::Style::Alert) {
        options.style = Presentation::kDialog;
        return present(std::move(screen), std::move(options));
    }

    options.style = shown.anchor ? Presentation::kPopover : Presentation::kSheet;
    options.dismissible = true;
    options.anchor = shown.anchor;
    options.detents = {{.kind = Presentation::Detent::Kind::Fit}};
    options.width = Alert::kActionSheetWidth;
    return present(std::move(screen), std::move(options));
}

// The message comes on screen as the UI draws, so it asks an app that redraws on change for the next frame.
std::shared_ptr<Message> Navigation::showMessage(const core::Json& properties) {
    auto created = std::make_shared<Message>(properties, messageStyles);
    messages.push_back(created);
    engine.requestRedraw();
    return created;
}

void Navigation::setMessageArea(std::optional<Region> value) {
    if (value) {
        checkRegion(*value);
    }

    messageArea = std::move(value);
}

void Navigation::checkRegion(const Region& region) const {
    ui.checkRegion(region);
}

bool Navigation::hasEdgeBack(const NavigationStack& stack) const {
    const std::optional<bool>& chosen = stack.getEdgeBack() ? stack.getEdgeBack() : edgeBack;
    return chosen ? *chosen : engine.getWindow().hasEdgeBack();
}

bool Navigation::isMotionReduced() const {
    return engine.getAccessibility().getSettings().reducedMotion;
}

// Hooks run in the lifecycle phase, so their failures restart the app in development like the failures of scene hooks.
template <typename Hook> void Navigation::notify(Screen& screen, Hook&& hook) {
    const core::Engine::PhaseScope scope(engine, core::Engine::Phase::Lifecycle);
    engine.runReporting([&] { hook(screen); });
}

void Navigation::tellShown(Screen& screen, bool shown) {
    // clang-format off
    notify(screen, [&](Screen& target) {
        std::string location;
        for (const std::shared_ptr<Router>& router : routers) {
            if (std::optional<std::string> found = router->getLocation(target)) {
                location = std::move(*found);
                break;
            }
        }

        if (shown) {
            static_cast<void>(NavigationClient::ScreenAppeared::emit(events, appearedType, {.name = target.getName(), .location = location}, ""));
        } else {
            static_cast<void>(NavigationClient::ScreenDisappeared::emit(events, disappearedType, {.name = target.getName(), .location = location}, ""));
        }
    });
    // clang-format on
}

bool Navigation::askBack(Screen& screen) {
    bool kept = false;
    notify(screen, [&](Screen& target) { kept = target.back(engine); });
    return kept;
}

bool Navigation::isReady(const Screen& screen) const {
    return !screen.gui || ui.isComplete(*screen.gui);
}

void Navigation::place(Screen& screen, const std::shared_ptr<NavigationStack>& stack) {
    screen.stack = stack;
    screen.presentation.reset();
    if (screen.state == Screen::State::Removed) {
        screen.state = Screen::State::Created;
    }

    if (screen.gui) {
        ui.moveScreen(*screen.gui, stack->getRegion());
    }

    notify(screen, [&](Screen& target) { target.placed(engine); });
}

void Navigation::place(Screen& screen, const std::shared_ptr<Presentation>& presentation) {
    screen.presentation = presentation;
    screen.stack.reset();
    if (screen.state == Screen::State::Removed) {
        screen.state = Screen::State::Created;
    }

    notify(screen, [&](Screen& target) { target.placed(engine); });
}

// The screen of a stack lays out in the area of its stack, and the screen of a presentation in the area that the presentation gives it.
void Navigation::mountScreen(Screen& screen) {
    if (screen.gui) {
        return;
    }

    const std::shared_ptr<NavigationStack> stack = screen.stack.lock();
    const Placement placement = stack ? Placement::Region : Placement::Screen;
    // clang-format off
    notify(screen, [&](Screen& target) {
        std::shared_ptr<Gui> built = target.build(engine, placement);
        if (!built || built->getPlacement() != placement) {
            throw std::logic_error("A screen builds a GUI with the placement that the navigation gives it.");
        }

        target.gui = std::move(built);
        ui.mountScreen(target, stack ? &stack->getRegion() : nullptr);
    });
    // clang-format on
}

void Navigation::unmountScreen(Screen& screen) {
    const std::shared_ptr<Gui> gui = std::exchange(screen.gui, nullptr);
    if (gui) {
        ui.unmount(*gui);
    }
}

// The screen that comes takes the focus of a player who navigates, while a sheet that is not modal leaves the input to what lies under it. The tweens that the hooks of a screen start as it builds play from their start in the next frame.
void Navigation::beginAppear(Screen& screen) {
    const bool builds = !screen.gui;
    mountScreen(screen);
    const std::shared_ptr<Presentation> presentation = screen.presentation.lock();
    if (screen.gui && (!presentation || presentation->isModal())) {
        ui.getFocus().seekFocus(*screen.gui);
    }

    screen.state = Screen::State::Appearing;
    notify(screen, [&](Screen& target) { target.appear(engine); });
    core::TweenManager* tweens = builds ? engine.findService<core::TweenManager>() : nullptr;
    if (tweens != nullptr) {
        tweens->holdNew();
    }

    // The hook may have hidden the screen again, such as one that selects another tab.
    if (screen.state == Screen::State::Appearing) {
        showHosted(screen, true);
    }
}

void Navigation::endAppear(Screen& screen) {
    screen.state = Screen::State::Shown;
    tellShown(screen, true);
    notify(screen, [&](Screen& target) { target.appeared(engine); });
}

void Navigation::beginDisappear(Screen& screen) {
    screen.state = Screen::State::Disappearing;
    notify(screen, [&](Screen& target) { target.disappear(engine); });
}

void Navigation::endDisappear(Screen& screen) {
    screen.state = Screen::State::Hidden;
    tellShown(screen, false);
    notify(screen, [&](Screen& target) { target.disappeared(engine); });
    showHosted(screen, false);
}

void Navigation::showAtOnce(Screen& screen) {
    if (screen.state == Screen::State::Disappearing) {
        endDisappear(screen);
    }

    if (screen.state == Screen::State::Created || screen.state == Screen::State::Hidden) {
        beginAppear(screen);
    }

    if (screen.state == Screen::State::Appearing) {
        endAppear(screen);
    }
}

void Navigation::hideAtOnce(Screen& screen) {
    if (screen.state == Screen::State::Appearing) {
        endAppear(screen);
    }

    if (screen.state == Screen::State::Shown) {
        beginDisappear(screen);
    }

    if (screen.state == Screen::State::Disappearing) {
        endDisappear(screen);
    }
}

void Navigation::removeScreen(Screen& screen) {
    screen.state = Screen::State::Removed;
    screen.stack.reset();
    screen.presentation.reset();
    notify(screen, [&](Screen& target) { target.remove(engine); });
    unmountScreen(screen);
}

// The stacks in the GUI of a screen show their top screens while that screen shows, and hide them once it no longer shows.
void Navigation::showHosted(const Screen& screen, bool value) {
    if (!screen.gui) {
        return;
    }

    std::vector<std::shared_ptr<NavigationStack>> hosted;
    for (const std::shared_ptr<NavigationStack>& stack : stacks) {
        if (stack->getRegion().gui == screen.gui && stack->isShown() && !stack->empty()) {
            hosted.push_back(stack);
        }
    }

    for (const std::shared_ptr<NavigationStack>& stack : hosted) {
        const std::shared_ptr<Screen> top = stack->getTop();
        if (!top) {
            continue;
        }

        if (value) {
            showAtOnce(*top);
        } else {
            hideAtOnce(*top);
        }
    }
}

const Screen* Navigation::findHostScreen(const NavigationStack& stack) const {
    const Gui* gui = stack.getRegion().gui.get();
    for (const std::shared_ptr<NavigationStack>& candidate : stacks) {
        for (const std::shared_ptr<Screen>& screen : candidate->getScreens()) {
            if (screen->gui.get() == gui) {
                return screen.get();
            }
        }
    }

    for (const std::shared_ptr<Presentation>& presentation : presentations) {
        if (presentation->getScreen()->gui.get() == gui) {
            return presentation->getScreen().get();
        }
    }

    return nullptr;
}

bool Navigation::isHostShowing(const NavigationStack& stack) const {
    const Screen* host = findHostScreen(stack);
    if (host == nullptr) {
        return true;
    }

    const Screen::State state = host->getState();
    return state == Screen::State::Appearing || state == Screen::State::Shown || state == Screen::State::Disappearing;
}

bool Navigation::isDrawn(const NavigationStack& stack) const {
    if (!stack.isActive()) {
        return false;
    }

    if (const Screen* host = findHostScreen(stack)) {
        return isDrawn(*host);
    }

    const std::shared_ptr<Gui>& gui = stack.getRegion().gui;
    return gui->isVisible() && ui.isMounted(*gui);
}

bool Navigation::isDrawn(const Screen& screen) const {
    const Screen::State state = screen.getState();
    if (state != Screen::State::Appearing && state != Screen::State::Shown && state != Screen::State::Disappearing) {
        return false;
    }

    if (screen.presentation.lock()) {
        return true;
    }

    const std::shared_ptr<NavigationStack> stack = screen.stack.lock();
    return stack && isDrawn(*stack);
}

std::size_t Navigation::getDepth(const NavigationStack& stack) const {
    std::size_t depth = 0;
    const Screen* host = findHostScreen(stack);
    while (host != nullptr) {
        ++depth;
        const std::shared_ptr<NavigationStack> outer = host->stack.lock();
        host = outer ? findHostScreen(*outer) : nullptr;
    }

    return depth;
}

const Presentation* Navigation::findPresentation(const NavigationStack& stack) const {
    const Screen* host = findHostScreen(stack);
    while (host != nullptr) {
        if (const std::shared_ptr<Presentation> presentation = host->presentation.lock()) {
            return presentation.get();
        }

        const std::shared_ptr<NavigationStack> outer = host->stack.lock();
        host = outer ? findHostScreen(*outer) : nullptr;
    }

    return nullptr;
}

const Presentation* Navigation::getTopModal() const {
    for (auto presentation = presentations.rbegin(); presentation != presentations.rend(); ++presentation) {
        if (!(*presentation)->isDismissed() && (*presentation)->isModal()) {
            return presentation->get();
        }
    }

    return nullptr;
}

// The innermost stacks come first, and among stacks as deep, the ones created last, such as the detail of a split before its list. Each stack goes in its place as the walk finds it, so the list that the caller keeps between frames allocates nothing.
void Navigation::collectActive(const Presentation* layer, std::vector<NavigationStack*>& found) const {
    found.clear();
    for (auto stack = stacks.rbegin(); stack != stacks.rend(); ++stack) {
        if (!isDrawn(**stack) || findPresentation(**stack) != layer) {
            continue;
        }

        const std::size_t depth = getDepth(**stack);
        const auto shallower = std::ranges::find_if(found, [this, depth](const NavigationStack* other) { return getDepth(*other) < depth; });
        found.insert(shallower, stack->get());
    }
}

bool Navigation::canGoBackIn(const Presentation* layer) const {
    collectActive(layer, activeStacks);
    const bool pops = std::ranges::any_of(activeStacks, &NavigationStack::canGoBack);
    activeStacks.clear();
    if (pops) {
        return true;
    }

    // clang-format off
    return std::ranges::any_of(tabs, [this, layer](const std::shared_ptr<NavigationTabs>& candidate) {
        const NavigationTabs::Entry& current = candidate->find(candidate->selected);
        return current.stack && isDrawn(*current.stack) && findPresentation(*current.stack) == layer && candidate->entries.front().tab.id != candidate->selected;
    });
    // clang-format on
}

bool Navigation::goBackIn(const Presentation* layer) {
    collectActive(layer, activeStacks);
    std::shared_ptr<NavigationStack> popping;
    for (NavigationStack* stack : activeStacks) {
        if (stack->canGoBack()) {
            popping = stack->shared_from_this();
            break;
        }
    }

    activeStacks.clear();
    if (popping) {
        // A hook that changed the stack itself took the back as well, such as one that pops with a transition of its own.
        const std::shared_ptr<Screen> top = popping->getTop();
        const bool kept = askBack(*top);
        if (!kept && !popping->isClosed() && popping->getTop() == top) {
            popping->pop();
        }

        return true;
    }

    for (auto candidate = tabs.rbegin(); candidate != tabs.rend(); ++candidate) {
        const std::shared_ptr<NavigationTabs> held = *candidate;
        const NavigationTabs::Entry& current = held->find(held->selected);
        if (current.stack && isDrawn(*current.stack) && findPresentation(*current.stack) == layer && held->goBackToFirst()) {
            return true;
        }
    }

    return false;
}

// A modal presentation keeps the back from the layers under it, even while the person cannot dismiss it.
bool Navigation::canGoBack() const {
    for (auto presentation = presentations.rbegin(); presentation != presentations.rend(); ++presentation) {
        const Presentation& layer = **presentation;
        if (layer.isDismissed()) {
            continue;
        }

        if (layer.isModal() || layer.canLowerDetent() || canGoBackIn(&layer)) {
            return true;
        }
    }

    return canGoBackIn(nullptr);
}

// The layers are a copy, since the hooks that the back asks may present or dismiss.
bool Navigation::goBack() {
    const std::vector<std::shared_ptr<Presentation>> layers(presentations.rbegin(), presentations.rend());
    for (const std::shared_ptr<Presentation>& layer : layers) {
        if (layer->isDismissed()) {
            continue;
        }

        if (goBackIn(layer.get())) {
            return true;
        }

        if (layer->isModal()) {
            static_cast<void>(layer->dismissByPerson());
            return true;
        }

        if (layer->canLowerDetent()) {
            layer->setDetent(0);
            return true;
        }
    }

    return goBackIn(nullptr);
}

void Navigation::goBackByPress() {
    if (goBack()) {
        backShown = -1.0F;
    }
}

// A change waits for the GUI of the screen that comes, so its time counts only once it moves. The frame that starts it draws the first of it, so the time counts from the next one.
void Navigation::followBack(float deltaSeconds) {
    if (!backShown) {
        return;
    }

    const bool waiting = std::ranges::any_of(stacks, [](const std::shared_ptr<NavigationStack>& stack) { return stack->change && !stack->change->moving; });
    const bool arriving = std::ranges::any_of(presentations, [](const std::shared_ptr<Presentation>& presentation) { return presentation->phase == Presentation::Phase::Arriving && !presentation->moving; });
    if (waiting || arriving) {
        return;
    }

    backShown = *backShown < 0.0F ? 0.0F : *backShown + deltaSeconds;
    if (*backShown >= kBackShownTime) {
        backShown.reset();
    }
}

Navigation::Look Navigation::getLook(const Screen& screen) const {
    Look look;
    const Screen::State state = screen.getState();
    if (state != Screen::State::Appearing && state != Screen::State::Shown && state != Screen::State::Disappearing) {
        return look;
    }

    // A presentation that slides comes in from the start of the reading direction, the way a drawer opens.
    look.reducedMotion = isMotionReduced();
    if (const std::shared_ptr<Presentation> presentation = screen.presentation.lock()) {
        look.shown = true;
        look.inert = presentation->phase != Presentation::Phase::Shown;
        look.effect = presentation->effect.get();
        look.distance = presentation->getDistance();
        look.side = -1.0F;
        return look;
    }

    const std::shared_ptr<NavigationStack> stack = screen.stack.lock();
    if (!stack || !stack->isActive()) {
        return look;
    }

    const bool incoming = stack->change && stack->change->incoming.get() == &screen;
    const bool outgoing = stack->change && stack->change->outgoing.get() == &screen;
    if (!incoming && !outgoing) {
        look.shown = stack->getTop().get() == &screen;
        return look;
    }

    const NavigationStack::Change& change = *stack->change;
    const float progress = stack->getProgress();
    look.shown = true;
    look.inert = true;
    look.distance = incoming ? 1.0F - progress : progress;
    look.effect = change.effect.get();
    look.side = incoming == change.backward ? -1.0F : 1.0F;
    look.above = incoming != change.backward;
    return look;
}

Transform Navigation::Look::pose(float width, float below, bool rightToLeft) const {
    if (effect == nullptr) {
        return {};
    }

    const float mirror = rightToLeft ? -1.0F : 1.0F;
    const NavigationEffect::Frame frame{.distance = distance, .across = {side * mirror * width, 0.0F}, .below = below, .above = above, .reducedMotion = reducedMotion};
    return effect->pose(frame);
}

void Navigation::update(float deltaSeconds) {
    followLaunchLink();
    followWaitingLinks();

    walkedStacks.assign(stacks.begin(), stacks.end());
    for (const std::shared_ptr<NavigationStack>& stack : walkedStacks) {
        stack->advance(deltaSeconds);
    }

    walkedStacks.clear();
    walkedPresentations.assign(presentations.begin(), presentations.end());
    for (const std::shared_ptr<Presentation>& presentation : walkedPresentations) {
        presentation->advance(deltaSeconds);
    }

    walkedPresentations.clear();
    followBack(deltaSeconds);
    collectDrawn(walkedScreens);
    for (const std::shared_ptr<Screen>& screen : walkedScreens) {
        if (isDrawn(*screen)) {
            engine.runReporting([&] { screen->update(engine, deltaSeconds); });
        }
    }

    walkedScreens.clear();
    updateMessages();
}

// The link that launched the app reaches the first router that opens links and still shows once the app registered its handlers, after the router built the state it restored.
void Navigation::followLaunchLink() {
    if (!launchLink || !routed) {
        return;
    }

    const auto found = std::ranges::find_if(routers, [](const std::shared_ptr<Router>& router) { return router->options.links && !router->isClosed() && router->isShowing(); });
    const std::string link = *std::exchange(launchLink, std::nullopt);
    if (found == routers.end()) {
        return;
    }

    const std::shared_ptr<Router> router = *found;
    router->follow(link);
}

// Opening a link runs the code of the app, which may create and close routers, so each search starts again.
void Navigation::followWaitingLinks() {
    while (true) {
        const auto ready = std::ranges::find_if(routers, [](const std::shared_ptr<Router>& router) { return router->isLinkReady(); });
        if (ready == routers.end()) {
            return;
        }

        const std::shared_ptr<Router> router = *ready;
        router->followWaitingLink();
    }
}

void Navigation::collectLeaving(const std::shared_ptr<Screen>& screen, std::vector<std::shared_ptr<Screen>>& found) const {
    for (auto stack = stacks.rbegin(); screen->getGui() && stack != stacks.rend(); ++stack) {
        if ((*stack)->getRegion().gui != screen->getGui()) {
            continue;
        }

        const std::vector<std::shared_ptr<Screen>>& screens = (*stack)->getScreens();
        for (auto inner = screens.rbegin(); inner != screens.rend(); ++inner) {
            collectLeaving(*inner, found);
        }
    }

    found.push_back(screen);
}

bool Navigation::isAnimating() const {
    if (isShowingBack()) {
        return true;
    }

    if (std::ranges::any_of(stacks, [](const std::shared_ptr<NavigationStack>& stack) { return stack->isTransitioning(); })) {
        return true;
    }

    if (std::ranges::any_of(presentations, [](const std::shared_ptr<Presentation>& presentation) { return presentation->isMoving(); })) {
        return true;
    }

    // clang-format off
    return std::ranges::any_of(messages, [](const std::shared_ptr<Message>& message) {
        return (message->shownOnce && !message->appearReported) || (message->reason && !message->leaveReported) || message->phase == Message::Phase::Gone;
    });
    // clang-format on
}

// The handlers of the app may show and dismiss messages, so the pass walks a copy.
void Navigation::updateMessages() {
    replaceMessages();
    walkedMessages.assign(messages.begin(), messages.end());
    for (const std::shared_ptr<Message>& message : walkedMessages) {
        if (message->shownOnce && !message->appearReported) {
            message->appearReported = true;
            message->appeared.emit(*message);
        }

        if (message->reason && !message->leaveReported) {
            message->leaveReported = true;
            if (*message->reason == Message::Reason::Action) {
                message->actionPressed.emit(*message);
            }

            if (*message->reason == Message::Reason::Tapped) {
                message->tapped.emit(*message);
            }
        }

        if (message->phase == Message::Phase::Gone) {
            forget(*message);
            message->dismissed.emit(*message);
        }
    }

    walkedMessages.clear();
}

// A message of a style that replaces makes the one of its style and position that shows with a lower priority leave first, and comes on screen once the stack has room for it.
void Navigation::replaceMessages() {
    for (const std::shared_ptr<Message>& waiting : messages) {
        if (waiting->phase != Message::Phase::Waiting || !waiting->content->style.replaces) {
            continue;
        }

        for (const std::shared_ptr<Message>& shown : messages) {
            const bool rival = shown->phase == Message::Phase::Shown && shown->styleKey == waiting->styleKey && shown->content->position == waiting->content->position;
            if (rival && shown->priority < waiting->priority) {
                shown->leave(Message::Reason::Replaced);
            }
        }
    }
}

void Navigation::render() {
    collectDrawn(walkedScreens);
    for (const std::shared_ptr<Screen>& screen : walkedScreens) {
        if (isDrawn(*screen)) {
            engine.runReporting([&] { screen->render(engine); });
        }
    }

    walkedScreens.clear();
}

// The screens that draw are the top screens of the stacks that draw, with both screens of a change that plays, and the screens of the presentations.
void Navigation::collectDrawn(std::vector<std::shared_ptr<Screen>>& found) const {
    found.clear();
    for (const std::shared_ptr<NavigationStack>& stack : stacks) {
        if (!isDrawn(*stack)) {
            continue;
        }

        if (stack->change && stack->change->outgoing) {
            found.push_back(stack->change->outgoing);
        }

        if (stack->change && stack->change->incoming) {
            found.push_back(stack->change->incoming);
        } else if (!stack->empty()) {
            found.push_back(stack->getTop());
        }
    }

    for (const std::shared_ptr<Presentation>& presentation : presentations) {
        found.push_back(presentation->getScreen());
    }
}

void Navigation::closeHostedBy(const Gui& gui) {
    if (messageArea && messageArea->gui.get() == &gui) {
        messageArea.reset();
    }

    std::vector<std::shared_ptr<NavigationTabs>> closingTabs;
    std::vector<std::shared_ptr<NavigationSplit>> closingSplits;
    std::vector<std::shared_ptr<NavigationStack>> closingStacks;
    for (const std::shared_ptr<NavigationTabs>& candidate : tabs) {
        if (candidate->getRegion().gui.get() == &gui) {
            closingTabs.push_back(candidate);
        }
    }

    for (const std::shared_ptr<NavigationSplit>& candidate : splits) {
        if (candidate->getPrimary()->getRegion().gui.get() == &gui || candidate->getDetail()->getRegion().gui.get() == &gui) {
            closingSplits.push_back(candidate);
        }
    }

    for (const std::shared_ptr<NavigationStack>& candidate : stacks) {
        if (candidate->getRegion().gui.get() == &gui) {
            closingStacks.push_back(candidate);
        }
    }

    for (const std::shared_ptr<NavigationTabs>& closing : closingTabs) {
        closing->close();
    }

    for (const std::shared_ptr<NavigationSplit>& closing : closingSplits) {
        closing->close();
    }

    for (const std::shared_ptr<NavigationStack>& closing : closingStacks) {
        closing->close();
    }
}

// The UI stops without running hooks, since the app ends with it, and a router that keeps the state of the navigation keeps it first.
void Navigation::closeAll() {
    const std::vector<std::shared_ptr<Router>> closing = std::exchange(routers, {});
    for (const std::shared_ptr<Router>& router : closing) {
        router->stop();
    }

    for (const std::shared_ptr<NavigationTabs>& candidate : tabs) {
        candidate->closed = true;
        candidate->selectionChanged.clear();
    }

    for (const std::shared_ptr<NavigationSplit>& candidate : splits) {
        candidate->closed = true;
        candidate->primaryChanged.disconnect();
    }

    for (const std::shared_ptr<NavigationStack>& stack : stacks) {
        stack->closed = true;
        stack->change.reset();
        stack->screens.clear();
        stack->changed.clear();
    }

    for (const std::shared_ptr<Presentation>& presentation : presentations) {
        presentation->phase = Presentation::Phase::Gone;
        presentation->dismissed.clear();
    }

    for (const std::shared_ptr<Message>& message : messages) {
        message->phase = Message::Phase::Gone;
        message->appeared.clear();
        message->actionPressed.clear();
        message->tapped.clear();
        message->dismissed.clear();
    }

    tabs.clear();
    splits.clear();
    stacks.clear();
    presentations.clear();
    messages.clear();
    messageArea.reset();
}

void Navigation::forget(const NavigationStack& stack) {
    std::erase_if(stacks, [&](const std::shared_ptr<NavigationStack>& entry) { return entry.get() == &stack; });
}

void Navigation::forget(const NavigationTabs& closed) {
    std::erase_if(tabs, [&](const std::shared_ptr<NavigationTabs>& entry) { return entry.get() == &closed; });
}

void Navigation::forget(const NavigationSplit& split) {
    std::erase_if(splits, [&](const std::shared_ptr<NavigationSplit>& entry) { return entry.get() == &split; });
}

void Navigation::forget(const Router& router) {
    std::erase_if(routers, [&](const std::shared_ptr<Router>& entry) { return entry.get() == &router; });
}

void Navigation::forget(const Presentation& presentation) {
    std::erase_if(presentations, [&](const std::shared_ptr<Presentation>& entry) { return entry.get() == &presentation; });
}

void Navigation::forget(const Message& message) {
    std::erase_if(messages, [&](const std::shared_ptr<Message>& entry) { return entry.get() == &message; });
}

} // namespace haylen::ui
