// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `9939df072a65445515a34e6a039c66e6164ec502f4989f5696a20ce479ae1e0b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Navigation`, whose object fills the table of the contract with the functions of the class.
class NavigationProvider {
  public:
    virtual ~NavigationProvider() = default;

    NavigationProvider(const NavigationProvider&) = delete;
    NavigationProvider& operator=(const NavigationProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NavigationClient getClient() noexcept {
        return NavigationClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NavigationProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NavigationProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NavigationClient getInner() const noexcept {
        return NavigationClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool canGoBack() = 0;
    [[nodiscard]] virtual bool goBack() = 0;
    [[nodiscard]] virtual HaylenHandle showMessage(const haylen::core::Variant& properties, HaylenOwner owner) = 0;
    virtual void updateMessage(HaylenHandle message, const haylen::core::Variant& properties) = 0;
    virtual void dismissMessage(HaylenHandle message) = 0;
    virtual void listenMessage(HaylenHandle message, NavigationClient::MessageEvent event, HaylenCallback heard, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle createStack(const NavigationClient::Stack& options) = 0;
    virtual void push(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) = 0;
    virtual void pop(HaylenHandle stack, const NavigationClient::Transition& transition) = 0;
    virtual void popToRoot(HaylenHandle stack, const NavigationClient::Transition& transition) = 0;
    virtual void replace(HaylenHandle stack, ScreenClient screen, const NavigationClient::Transition& transition) = 0;
    virtual void setEdgeBack(NavigationClient::EdgeBack value) = 0;
    virtual void closeStack(HaylenHandle stack) = 0;
    [[nodiscard]] virtual HaylenHandle createTabs(const NavigationClient::Tabs& options) = 0;
    virtual void selectTab(HaylenHandle tabs, std::string_view id) = 0;
    [[nodiscard]] virtual HaylenHandle getTabStack(HaylenHandle tabs, std::string_view id) = 0;
    virtual void closeTabs(HaylenHandle tabs) = 0;
    [[nodiscard]] virtual HaylenHandle createSplit(const NavigationClient::Split& options) = 0;
    virtual void showDetail(HaylenHandle split, ScreenClient screen, const NavigationClient::Transition& transition) = 0;
    virtual void clearDetail(HaylenHandle split, const NavigationClient::Transition& transition) = 0;
    virtual void setSplitLayout(HaylenHandle split, NavigationClient::SplitLayout layout) = 0;
    [[nodiscard]] virtual HaylenHandle getSplitStack(HaylenHandle split) = 0;
    virtual void closeSplit(HaylenHandle split) = 0;
    [[nodiscard]] virtual HaylenHandle present(const NavigationClient::Presentation& options) = 0;
    virtual void dismiss(HaylenHandle presentation) = 0;

  protected:
    NavigationProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult canGoBackEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "canGoBack", {}}, [&] { *result = static_cast<NavigationProvider*>(self)->canGoBack(); });
    }

    static HaylenResult goBackEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "goBack", {}}, [&] { *result = static_cast<NavigationProvider*>(self)->goBack(); });
    }

    static HaylenResult showMessageEntry(void* self, HaylenVariant properties, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "showMessage", {}}, [&] { *result = static_cast<NavigationProvider*>(self)->showMessage(haylen::core::ContractValues::fromC(properties), owner); });
    }

    static HaylenResult updateMessageEntry(void* self, HaylenHandle message, HaylenVariant properties, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "updateMessage", {}}, [&] { static_cast<NavigationProvider*>(self)->updateMessage(message, haylen::core::ContractValues::fromC(properties)); });
    }

    static HaylenResult dismissMessageEntry(void* self, HaylenHandle message, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "dismissMessage", {}}, [&] { static_cast<NavigationProvider*>(self)->dismissMessage(message); });
    }

    static HaylenResult listenMessageEntry(void* self, HaylenHandle message, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "listenMessage", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<NavigationProvider*>(self)->listenMessage(message, static_cast<NavigationClient::MessageEvent>(event), heard, owner);
        });
        // clang-format on
    }

    static HaylenResult createStackEntry(void* self, const HaylenUiNavigationStack* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "createStack", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_NAVIGATION_STACK_TYPE, "haylen.ui.Navigation.Stack"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "createStack");
            *result = static_cast<NavigationProvider*>(self)->createStack(NavigationClient::Stack::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult pushEntry(void* self, HaylenHandle stack, HaylenObject screen, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "push", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "push");
            haylen::core::ContractArguments::require(screen, NavigationClient::kName, "push", "screen");
            static_cast<NavigationProvider*>(self)->push(stack, ScreenClient(screen), NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult popEntry(void* self, HaylenHandle stack, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "pop", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "pop");
            static_cast<NavigationProvider*>(self)->pop(stack, NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult popToRootEntry(void* self, HaylenHandle stack, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "popToRoot", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "popToRoot");
            static_cast<NavigationProvider*>(self)->popToRoot(stack, NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult replaceEntry(void* self, HaylenHandle stack, HaylenObject screen, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "replace", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "replace");
            haylen::core::ContractArguments::require(screen, NavigationClient::kName, "replace", "screen");
            static_cast<NavigationProvider*>(self)->replace(stack, ScreenClient(screen), NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult setEdgeBackEntry(void* self, uint32_t value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "setEdgeBack", {}}, [&] { static_cast<NavigationProvider*>(self)->setEdgeBack(static_cast<NavigationClient::EdgeBack>(value)); });
    }

    static HaylenResult closeStackEntry(void* self, HaylenHandle stack, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "closeStack", {}}, [&] { static_cast<NavigationProvider*>(self)->closeStack(stack); });
    }

    static HaylenResult createTabsEntry(void* self, const HaylenUiNavigationTabs* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "createTabs", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_NAVIGATION_TABS_TYPE, "haylen.ui.Navigation.Tabs"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "createTabs");
            for (const HaylenUiNavigationTab& item : std::span(options->tabs, options->tabsCount)) {
                haylen::core::ContractArguments::require(item.root, NavigationClient::kName, "createTabs", "options.tabs.root");
            }
            *result = static_cast<NavigationProvider*>(self)->createTabs(NavigationClient::Tabs::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult selectTabEntry(void* self, HaylenHandle tabs, HaylenString id, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "selectTab", {}}, [&] { static_cast<NavigationProvider*>(self)->selectTab(tabs, haylen::core::ContractValues::fromC(id)); });
    }

    static HaylenResult getTabStackEntry(void* self, HaylenHandle tabs, HaylenString id, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "getTabStack", {}}, [&] { *result = static_cast<NavigationProvider*>(self)->getTabStack(tabs, haylen::core::ContractValues::fromC(id)); });
    }

    static HaylenResult closeTabsEntry(void* self, HaylenHandle tabs, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "closeTabs", {}}, [&] { static_cast<NavigationProvider*>(self)->closeTabs(tabs); });
    }

    static HaylenResult createSplitEntry(void* self, const HaylenUiNavigationSplit* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "createSplit", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_NAVIGATION_SPLIT_TYPE, "haylen.ui.Navigation.Split"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "createSplit");
            haylen::core::ContractArguments::require(options->root, NavigationClient::kName, "createSplit", "options.root");
            *result = static_cast<NavigationProvider*>(self)->createSplit(NavigationClient::Split::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult showDetailEntry(void* self, HaylenHandle split, HaylenObject screen, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "showDetail", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "showDetail");
            haylen::core::ContractArguments::require(screen, NavigationClient::kName, "showDetail", "screen");
            static_cast<NavigationProvider*>(self)->showDetail(split, ScreenClient(screen), NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult clearDetailEntry(void* self, HaylenHandle split, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "clearDetail", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "clearDetail");
            static_cast<NavigationProvider*>(self)->clearDetail(split, NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult setSplitLayoutEntry(void* self, HaylenHandle split, uint32_t layout, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "setSplitLayout", {}}, [&] { static_cast<NavigationProvider*>(self)->setSplitLayout(split, static_cast<NavigationClient::SplitLayout>(layout)); });
    }

    static HaylenResult getSplitStackEntry(void* self, HaylenHandle split, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "getSplitStack", {}}, [&] { *result = static_cast<NavigationProvider*>(self)->getSplitStack(split); });
    }

    static HaylenResult closeSplitEntry(void* self, HaylenHandle split, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "closeSplit", {}}, [&] { static_cast<NavigationProvider*>(self)->closeSplit(split); });
    }

    static HaylenResult presentEntry(void* self, const HaylenUiNavigationPresentation* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "present", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_NAVIGATION_PRESENTATION_TYPE, "haylen.ui.Navigation.Presentation"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NavigationProvider*>(self)->getKnownChains(), NavigationClient::kName, "present");
            haylen::core::ContractArguments::require(options->screen, NavigationClient::kName, "present", "options.screen");
            *result = static_cast<NavigationProvider*>(self)->present(NavigationClient::Presentation::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult dismissEntry(void* self, HaylenHandle presentation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NavigationClient::kName, "dismiss", {}}, [&] { static_cast<NavigationProvider*>(self)->dismiss(presentation); });
    }

    [[nodiscard]] static const HaylenUiNavigationTable& getTable() noexcept {
        static constexpr HaylenUiNavigationTable table{.canGoBack = &NavigationProvider::canGoBackEntry, .goBack = &NavigationProvider::goBackEntry, .showMessage = &NavigationProvider::showMessageEntry, .updateMessage = &NavigationProvider::updateMessageEntry, .dismissMessage = &NavigationProvider::dismissMessageEntry, .listenMessage = &NavigationProvider::listenMessageEntry, .createStack = &NavigationProvider::createStackEntry, .push = &NavigationProvider::pushEntry, .pop = &NavigationProvider::popEntry, .popToRoot = &NavigationProvider::popToRootEntry, .replace = &NavigationProvider::replaceEntry, .setEdgeBack = &NavigationProvider::setEdgeBackEntry, .closeStack = &NavigationProvider::closeStackEntry, .createTabs = &NavigationProvider::createTabsEntry, .selectTab = &NavigationProvider::selectTabEntry, .getTabStack = &NavigationProvider::getTabStackEntry, .closeTabs = &NavigationProvider::closeTabsEntry, .createSplit = &NavigationProvider::createSplitEntry, .showDetail = &NavigationProvider::showDetailEntry, .clearDetail = &NavigationProvider::clearDetailEntry, .setSplitLayout = &NavigationProvider::setSplitLayoutEntry, .getSplitStack = &NavigationProvider::getSplitStackEntry, .closeSplit = &NavigationProvider::closeSplitEntry, .present = &NavigationProvider::presentEntry, .dismiss = &NavigationProvider::dismissEntry};
        return table;
    }
};

} // namespace haylen::ui
