#include "ui/NavigationService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationSplit.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/Presentation.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractNavigationScreen.hpp"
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
void NavigationService::showMessage(const core::Variant& properties) {
    // clang-format off
    refuseInvalid([&] {
        const core::Json message = core::VariantJson::toJson(properties);
        static_cast<void>(ui.getNavigation().showMessage(message));
    });
    // clang-format on
}

HaylenHandle NavigationService::createStack(const NavigationClient::Stack& options) {
    const core::Lifetime owner = lifetimes->toLifetime(options.owner);
    Region region = toRegion(options.gui, options.node);
    std::shared_ptr<Screen> root = toOptionalScreen(options.root);
    const std::shared_ptr<NavigationStack> stack = refuseInvalid([&] { return ui.getNavigation().createStack(std::move(region), std::move(root)); });
    return add(std::weak_ptr<NavigationStack>(stack), owner);
}

void NavigationService::push(HaylenHandle stack, NavigationScreenClient screen, const NavigationClient::Transition& transition) {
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

void NavigationService::replace(HaylenHandle stack, NavigationScreenClient screen, const NavigationClient::Transition& transition) {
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
    const core::Lifetime owner = lifetimes->toLifetime(options.owner);
    Region region = toRegion(options.gui, options.node);
    std::vector<NavigationTabs::Tab> list;
    list.reserve(options.tabs.size());
    for (const HaylenUiNavigationTab& described : options.tabs) {
        const NavigationClient::Tab tab = NavigationClient::Tab::fromC(described);
        std::shared_ptr<Screen> root = toScreen(tab.root);
        list.push_back({.id = std::string(tab.id), .root = [root] { return root; }});
    }

    const std::shared_ptr<NavigationTabs> tabs = refuseInvalid([&] { return ui.getNavigation().createTabs(std::move(region), std::move(list), options.selected); });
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
    const core::Lifetime owner = lifetimes->toLifetime(options.owner);
    Region primary = toRegion(options.primaryGui, options.primaryNode);
    Region detail = toRegion(options.detailGui, options.detailNode);
    std::shared_ptr<Screen> root = toScreen(options.root);
    NavigationSplit::Factory placeholder;
    if (options.placeholder.isPresent()) {
        placeholder = [&owner = ui, screen = options.placeholder] { return std::make_shared<ContractNavigationScreen>(owner, screen); };
    }

    static_cast<void>(convert<NavigationClient::SplitLayout>(options.layout, "split layout"));
    const bool collapsed = options.layout == NavigationClient::SplitLayout::Collapsed;
    const std::shared_ptr<NavigationSplit> split = refuseInvalid([&] { return ui.getNavigation().createSplit(std::move(primary), std::move(detail), std::move(root), std::move(placeholder), collapsed); });
    return add(std::weak_ptr<NavigationSplit>(split), owner);
}

void NavigationService::showDetail(HaylenHandle split, NavigationScreenClient screen, const NavigationClient::Transition& transition) {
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

// The values that a plugin leaves at 0, a transparent color and no detents take what the engine gives every presentation.
HaylenHandle NavigationService::present(const NavigationClient::Presentation& options) {
    const core::Lifetime owner = lifetimes->toLifetime(options.owner);
    Presentation::Options presented{
        .style = convert<Presentation::Style>(options.style, "presentation style"),
        .transition = toTransition(options.transition),
        .dismissible = options.dismissible,
        .modal = options.modal,
        .size = convert<Presentation::Size>(options.size, "sheet size"),
    };
    if (options.color.a > 0.0F) {
        presented.color = options.color;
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
    static_cast<void>(convert<NavigationClient::Grabber>(options.grabber, "grabber"));
    if (options.grabber != NavigationClient::Grabber::Automatic) {
        presented.grabber = options.grabber == NavigationClient::Grabber::Shown;
    }
    if (options.anchorGui != 0) {
        presented.anchor = toRegion(options.anchorGui, options.anchorNode);
    }

    std::shared_ptr<Screen> screen = toScreen(options.screen);
    const std::shared_ptr<Presentation> presentation = refuseInvalid([&] { return ui.getNavigation().present(std::move(screen), std::move(presented)); });
    return add(std::weak_ptr<Presentation>(presentation), owner);
}

void NavigationService::dismiss(HaylenHandle presentation) {
    find<Presentation>(presentation, "presentation")->dismiss();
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

std::shared_ptr<Screen> NavigationService::toScreen(NavigationScreenClient screen) const {
    if (!screen.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The navigation needs the object of a screen.");
    }

    return std::make_shared<ContractNavigationScreen>(ui, screen);
}

std::shared_ptr<Screen> NavigationService::toOptionalScreen(NavigationScreenClient screen) const {
    return screen.isPresent() ? toScreen(screen) : nullptr;
}

// An empty effect leaves the transition to the change, and a duration of 0 takes the duration of the engine.
std::optional<NavigationTransition> NavigationService::toTransition(const NavigationClient::Transition& value) {
    if (value.effect.empty()) {
        return std::nullopt;
    }

    const std::optional<NavigationTransition::Effect> effect = core::EnumNames<NavigationTransition::Effect>::fromName(value.effect);
    if (!effect) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The navigation has no transition \"{}\". Use \"slide\", \"fade\", \"rise\" or \"none\".", value.effect));
    }
    if (value.duration < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A transition takes {} seconds, which is less than none.", value.duration));
    }

    return NavigationTransition{.effect = *effect, .duration = value.duration > 0.0F ? value.duration : NavigationTransition::kDuration};
}

} // namespace haylen::ui
