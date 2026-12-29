#include "ui/NavigationService.hpp"

#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/HeldCallback.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/ui/Message.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationSplit.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractScreen.hpp"
#include "ui/GuisService.hpp"

namespace haylen::ui {

// The navigation refuses what breaks its rules, such as a tab without an id, with a sentence that the call fails with as invalid.
template <typename Action> auto NavigationService::refuseInvalid(Action&& action) {
    try {
        return action();
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

// A value of an enum of the contract takes the value of the navigation of the same name, and a number that names no value is refused.
template <typename To, typename From> To NavigationService::convert(From value, std::string_view what) {
    if (!core::EnumNames<From>::indexOf(value)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} {} is not one that the navigation knows.", what, static_cast<std::uint32_t>(value)));
    }

    return core::EnumNames<To>::fromName(core::EnumNames<From>::name(value)).value();
}

template <typename T> std::shared_ptr<T> NavigationService::find(HaylenHandle handle, std::string_view what) const {
    const Entry* entry = made.find(handle);
    if (entry != nullptr && entry->link->isConnected()) {
        if (const auto* weak = std::get_if<std::weak_ptr<T>>(&entry->link->getTarget())) {
            if (std::shared_ptr<T> held = weak->lock()) {
                return held;
            }
        }
    }

    throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} {} is closed or names no {}.", what, handle, what));
}

void NavigationService::clear() {
    // clang-format off
    made.removeAll([](Entry entry) {
        entry.ending.disconnect();
    });
    // clang-format on
}

bool NavigationService::canGoBack() {
    return ui.getNavigation().canGoBack();
}

bool NavigationService::goBack() {
    return ui.getNavigation().goBack();
}

// A message whose properties the navigation refuses, such as one without a text, fails as invalid with the sentence of the navigation.
HaylenHandle NavigationService::showMessage(const core::Variant& properties, HaylenOwner owner) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
    const std::shared_ptr<Message> message = refuseInvalid([&] { return ui.getNavigation().showMessage(core::VariantJson::toJson(properties)); });
    return add(std::weak_ptr<Message>(message), lifetime);
}

void NavigationService::updateMessage(HaylenHandle message, const core::Variant& properties) {
    const std::shared_ptr<Message> found = find<Message>(message, "message");
    refuseInvalid([&] { found->update(core::VariantJson::toJson(properties)); });
}

void NavigationService::dismissMessage(HaylenHandle message) {
    find<Message>(message, "message")->dismiss();
}

void NavigationService::listenMessage(HaylenHandle message, NavigationClient::MessageEvent event, HaylenCallback heard, HaylenOwner owner) {
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of a message needs a callback.");
    }

    const std::shared_ptr<Message> found = find<Message>(message, "message");
    core::Signal<Message&>& signal = getSignal(*found, event);
    const core::Lifetime lifetime = owners->toLifetime(owner);
    const auto held = std::make_shared<core::HeldCallback>(lifetime, std::move(callback));
    // clang-format off
    static_cast<void>(signal.connect([held, message, event](Message& told) {
        const auto reason = convert<NavigationClient::MessageReason>(told.getReason().value_or(Message::Reason::Timeout), "reason of a message");
        const HaylenUiNavigationMessageReport report = NavigationClient::MessageReport::toC({.message = message, .event = event, .reason = reason, .next = nullptr});
        held->invoke(report.header);
    }, {.owner = lifetime}));
    // clang-format on
}

core::Signal<Message&>& NavigationService::getSignal(Message& message, NavigationClient::MessageEvent event) {
    switch (event) {
    case NavigationClient::MessageEvent::Appeared:
        return message.appeared;
    case NavigationClient::MessageEvent::ActionPressed:
        return message.actionPressed;
    case NavigationClient::MessageEvent::Tapped:
        return message.tapped;
    case NavigationClient::MessageEvent::Dismissed:
        return message.dismissed;
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The event {} is not one that a message tells.", static_cast<std::uint32_t>(event)));
}

HaylenHandle NavigationService::createStack(const NavigationClient::Stack& options) {
    const core::Lifetime owner = owners->toLifetime(options.owner);
    Region region = toRegion(options.gui, options.node);
    std::shared_ptr<Screen> root = toOptionalScreen(options.root);
    const std::optional<bool> edgeBack = toEdgeBack(options.edgeBack);
    const std::shared_ptr<NavigationStack> stack = refuseInvalid([&] { return ui.getNavigation().createStack({.region = std::move(region), .root = std::move(root)}); });
    stack->setEdgeBack(edgeBack);
    return add(std::weak_ptr<NavigationStack>(stack), owner);
}

std::optional<bool> NavigationService::toEdgeBack(NavigationClient::EdgeBack value) {
    const NavigationClient::EdgeBack read = convert<NavigationClient::EdgeBack>(value, "edge back");
    return read == NavigationClient::EdgeBack::Auto ? std::nullopt : std::optional(read == NavigationClient::EdgeBack::On);
}

void NavigationService::setEdgeBack(NavigationClient::EdgeBack value) {
    ui.getNavigation().setEdgeBack(toEdgeBack(value));
}

void NavigationService::push(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) {
    const std::shared_ptr<NavigationStack> found = find<NavigationStack>(stack, "stack");
    const NavigationTransition change = toTransition(transition).value_or(NavigationTransition{});
    refuseInvalid([&] { found->push(toScreen(screen), change); });
}

void NavigationService::pop(HaylenHandle stack, const NavigationClient::Transition& transition) {
    const std::shared_ptr<NavigationStack> found = find<NavigationStack>(stack, "stack");
    const NavigationTransition change = toTransition(transition).value_or(NavigationTransition{});
    refuseInvalid([&] { found->pop(change); });
}

void NavigationService::popToRoot(HaylenHandle stack, const NavigationClient::Transition& transition) {
    const std::shared_ptr<NavigationStack> found = find<NavigationStack>(stack, "stack");
    const NavigationTransition change = toTransition(transition).value_or(NavigationTransition{});
    refuseInvalid([&] { found->popToRoot(change); });
}

void NavigationService::replace(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) {
    const std::shared_ptr<NavigationStack> found = find<NavigationStack>(stack, "stack");
    const NavigationTransition change = toTransition(transition).value_or(NavigationTransition{});
    refuseInvalid([&] { found->replace(toScreen(screen), change); });
}

void NavigationService::closeStack(HaylenHandle stack) {
    static_cast<void>(find<NavigationStack>(stack, "stack"));
    close(stack, "stack");
}

// The root of each tab is the screen object of the plugin, whose GUI builds the first time the tab shows.
HaylenHandle NavigationService::createTabs(const NavigationClient::Tabs& options) {
    const core::Lifetime owner = owners->toLifetime(options.owner);
    Region region = toRegion(options.gui, options.node);
    std::vector<NavigationTabs::Tab> list;
    list.reserve(options.tabs.size());
    for (const HaylenUiNavigationTab& described : options.tabs) {
        const NavigationClient::Tab tab = NavigationClient::Tab::fromC(described);
        std::shared_ptr<Screen> root = toScreen(tab.root);
        list.push_back({.id = std::string(tab.id), .root = [root] { return root; }});
    }

    const std::shared_ptr<NavigationTabs> tabs = refuseInvalid([&] { return ui.getNavigation().createTabs({.region = std::move(region), .tabs = std::move(list), .selected = std::string(options.selected)}); });
    return add(std::weak_ptr<NavigationTabs>(tabs), owner);
}

void NavigationService::selectTab(HaylenHandle tabs, std::string_view id) {
    const std::shared_ptr<NavigationTabs> found = find<NavigationTabs>(tabs, "tabs");
    if (!found->hasTab(id)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The tabs {} have no tab \"{}\".", tabs, id));
    }

    found->select(id);
}

HaylenHandle NavigationService::getTabStack(HaylenHandle tabs, std::string_view id) {
    const std::shared_ptr<NavigationTabs> found = find<NavigationTabs>(tabs, "tabs");
    if (!found->hasTab(id)) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The tabs {} have no tab \"{}\".", tabs, id));
    }

    return adopt(found->getStack(id));
}

void NavigationService::closeTabs(HaylenHandle tabs) {
    static_cast<void>(find<NavigationTabs>(tabs, "tabs"));
    close(tabs, "tabs");
}

// The split shows the same placeholder object each time nothing is picked, as the plugin keeps one screen for it.
HaylenHandle NavigationService::createSplit(const NavigationClient::Split& options) {
    const core::Lifetime owner = owners->toLifetime(options.owner);
    Region primary = toRegion(options.primaryGui, options.primaryNode);
    Region detail = toRegion(options.detailGui, options.detailNode);
    std::shared_ptr<Screen> root = toScreen(options.root);
    NavigationSplit::Factory placeholder;
    if (options.placeholder.isPresent()) {
        placeholder = [&owner = ui, screen = options.placeholder] { return std::make_shared<ContractScreen>(owner, screen); };
    }

    static_cast<void>(convert<NavigationClient::SplitLayout>(options.layout, "split layout"));
    const bool collapsed = options.layout == NavigationClient::SplitLayout::Collapsed;
    const std::shared_ptr<NavigationSplit> split = refuseInvalid([&] { return ui.getNavigation().createSplit({.primary = std::move(primary), .detail = std::move(detail), .root = std::move(root), .placeholder = std::move(placeholder), .collapsed = collapsed}); });
    return add(std::weak_ptr<NavigationSplit>(split), owner);
}

void NavigationService::showDetail(HaylenHandle split, ScreenClient screen, const NavigationClient::Transition& transition) {
    const std::shared_ptr<NavigationSplit> found = find<NavigationSplit>(split, "split");
    const std::optional<NavigationTransition> change = toTransition(transition);
    refuseInvalid([&] { found->showDetail(toScreen(screen), change); });
}

void NavigationService::clearDetail(HaylenHandle split, const NavigationClient::Transition& transition) {
    const std::shared_ptr<NavigationSplit> found = find<NavigationSplit>(split, "split");
    const std::optional<NavigationTransition> change = toTransition(transition);
    refuseInvalid([&] { found->clearDetail(change); });
}

void NavigationService::setSplitLayout(HaylenHandle split, NavigationClient::SplitLayout layout) {
    static_cast<void>(convert<NavigationClient::SplitLayout>(layout, "split layout"));
    find<NavigationSplit>(split, "split")->setCollapsed(layout == NavigationClient::SplitLayout::Collapsed);
}

HaylenHandle NavigationService::getSplitStack(HaylenHandle split) {
    return adopt(find<NavigationSplit>(split, "split")->getPrimary());
}

void NavigationService::closeSplit(HaylenHandle split) {
    static_cast<void>(find<NavigationSplit>(split, "split"));
    close(split, "split");
}

HaylenHandle NavigationService::present(const NavigationClient::Presentation& options) {
    const core::Lifetime owner = owners->toLifetime(options.owner);
    Presentation::Options presented = toPresentation(options.options);
    std::shared_ptr<Screen> screen = toScreen(options.screen);
    const std::shared_ptr<Presentation> presentation = refuseInvalid([&] { return ui.getNavigation().present(std::move(screen), std::move(presented)); });
    return add(std::weak_ptr<Presentation>(presentation), owner);
}

void NavigationService::dismiss(HaylenHandle presentation) {
    find<Presentation>(presentation, "presentation")->dismiss();
}

std::shared_ptr<NavigationTabs> NavigationService::getTabs(HaylenHandle tabs) const {
    return find<NavigationTabs>(tabs, "tabs");
}

std::shared_ptr<NavigationStack> NavigationService::getStack(HaylenHandle stack) const {
    return find<NavigationStack>(stack, "stack");
}

Presentation::Options NavigationService::toPresentation(const NavigationClient::PresentationOptions& options) const {
    Presentation::Options presented{
        .style = options.style.empty() ? std::string(Presentation::kSheet) : std::string(options.style),
        .transition = toTransition(options.transition),
        .dismissible = options.dismissible,
        .modal = options.modal,
        .size = convert<Presentation::Size>(options.size, "sheet size"),
    };
    if (options.color.a > 0.0F) {
        presented.color = options.color;
    }

    if (options.blur != 0.0F) {
        presented.blur = options.blur;
    }

    if (options.opacity != 0.0F) {
        presented.opacity = options.opacity;
    }

    if (options.maxWidth > 0.0F) {
        presented.maxWidth = options.maxWidth;
    }

    if (options.maxHeight > 0.0F) {
        presented.maxHeight = options.maxHeight;
    }

    if (options.width > 0.0F) {
        presented.width = options.width;
    }

    if (!options.detents.empty()) {
        presented.detents.clear();
        for (const HaylenUiNavigationDetent& described : options.detents) {
            const NavigationClient::Detent detent = NavigationClient::Detent::fromC(described);
            const Presentation::Detent::Kind kind = convert<Presentation::Detent::Kind>(detent.kind, "detent kind");
            presented.detents.push_back({.kind = kind, .height = detent.height});
        }
    }

    presented.detent = options.detent;
    presented.contentDrags = options.contentDrags;
    static_cast<void>(convert<NavigationClient::Grabber>(options.grabber, "grabber"));
    if (options.grabber != NavigationClient::Grabber::Auto) {
        presented.grabber = options.grabber == NavigationClient::Grabber::Shown;
    }

    if (options.anchorGui != 0) {
        presented.anchor = toRegion(options.anchorGui, options.anchorNode);
    }

    return presented;
}

// The handles of what closed in other ways leave with the next one that a plugin makes.
HaylenHandle NavigationService::add(NavigationLink::Target target, const core::Lifetime& owner) {
    // clang-format off
    made.removeIf([](const Entry& entry) {
        return !entry.link->isConnected();
    });
    // clang-format on

    auto link = std::make_shared<NavigationLink>(std::move(target));
    core::Connection ending = owner.onEnd([link] { link->disconnect(); });
    return made.add({.link = std::move(link), .ending = std::move(ending)});
}

// The stack of a tab or a split keeps one handle, which closes with the tabs or the split that hold it.
HaylenHandle NavigationService::adopt(const std::shared_ptr<NavigationStack>& stack) {
    HaylenHandle known = 0;
    // clang-format off
    made.forEach([&](HaylenHandle handle, const Entry& entry) {
        const auto* weak = std::get_if<std::weak_ptr<NavigationStack>>(&entry.link->getTarget());
        if (weak != nullptr && weak->lock() == stack) {
            known = handle;
        }
    });
    // clang-format on
    return known != 0 ? known : add(std::weak_ptr<NavigationStack>(stack), {});
}

void NavigationService::close(HaylenHandle handle, std::string_view what) {
    std::optional<Entry> entry = made.remove(handle);
    if (!entry) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} {} is closed.", what, handle));
    }

    entry->ending.disconnect();
    entry->link->disconnect();
}

Region NavigationService::toRegion(HaylenHandle gui, std::string_view node) const {
    if (node.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An area of the navigation names the id of its node.");
    }

    return {.gui = guis.find(gui), .node = std::string(node)};
}

std::shared_ptr<Screen> NavigationService::toScreen(ScreenClient screen) const {
    return std::make_shared<ContractScreen>(ui, screen);
}

std::shared_ptr<Screen> NavigationService::toOptionalScreen(ScreenClient screen) const {
    return screen.isPresent() ? toScreen(screen) : nullptr;
}

// An empty effect leaves the transition to the change, a duration of 0 takes the duration of the engine, and the change refuses an effect that no one added.
std::optional<NavigationTransition> NavigationService::toTransition(const NavigationClient::Transition& value) {
    if (value.effect.empty()) {
        return std::nullopt;
    }

    if (!(value.duration >= 0.0F) || !std::isfinite(value.duration)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A transition takes a finite number of seconds, 0 or more, not {}.", value.duration));
    }

    return NavigationTransition{.effect = std::string(value.effect), .duration = value.duration > 0.0F ? value.duration : NavigationTransition::kDuration};
}

} // namespace haylen::ui
