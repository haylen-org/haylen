// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `cf8a89f44e1d44934068d3119c9400100bfc825566ed9d7ddfe2b86b1c3634de`.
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
#include "haylen/ui/RouteScreensClient.hpp"
#include "haylen/ui/RoutersClient.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Routers`, whose object fills the table of the contract with the functions of the class.
class RoutersProvider {
  public:
    virtual ~RoutersProvider() = default;

    RoutersProvider(const RoutersProvider&) = delete;
    RoutersProvider& operator=(const RoutersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RoutersClient getClient() noexcept {
        return RoutersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RoutersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RoutersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] RoutersClient getInner() const noexcept {
        return RoutersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, RouteScreensClient screens, const RoutersClient::Options& options) = 0;
    virtual void open(HaylenHandle router, std::string_view link, const NavigationClient::Transition& transition) = 0;
    virtual void push(HaylenHandle router, std::string_view location, const NavigationClient::Transition& transition) = 0;
    [[nodiscard]] virtual RoutersClient::Match match(HaylenHandle router, std::string_view link) = 0;
    [[nodiscard]] virtual std::string_view getLocation(HaylenHandle router, ScreenClient screen) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& save(HaylenHandle router) = 0;
    virtual void restore(HaylenHandle router, const haylen::core::Variant& state) = 0;
    [[nodiscard]] virtual std::string_view getWaitingLink(HaylenHandle router) = 0;
    virtual void dropWaitingLink(HaylenHandle router) = 0;
    virtual void release(HaylenHandle router) = 0;

  protected:
    RoutersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, HaylenObject screens, const HaylenUiRoutersOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_ROUTERS_OPTIONS_TYPE, "haylen.ui.Routers.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RoutersProvider*>(self)->getKnownChains(), RoutersClient::kName, "create");
            haylen::core::ContractArguments::require(screens, RoutersClient::kName, "create", "screens");
            *result = static_cast<RoutersProvider*>(self)->create(owner, RouteScreensClient(screens), RoutersClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult openEntry(void* self, HaylenHandle router, HaylenString link, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "open", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<RoutersProvider*>(self)->getKnownChains(), RoutersClient::kName, "open");
            static_cast<RoutersProvider*>(self)->open(router, haylen::core::ContractValues::fromC(link), NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult pushEntry(void* self, HaylenHandle router, HaylenString location, const HaylenUiNavigationTransition* transition, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "push", {{transition == nullptr ? nullptr : &transition->header, HAYLEN_UI_NAVIGATION_TRANSITION_TYPE, "haylen.ui.Navigation.Transition"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transition->header.next, static_cast<RoutersProvider*>(self)->getKnownChains(), RoutersClient::kName, "push");
            static_cast<RoutersProvider*>(self)->push(router, haylen::core::ContractValues::fromC(location), NavigationClient::Transition::fromC(*transition));
        });
        // clang-format on
    }

    static HaylenResult matchEntry(void* self, HaylenHandle router, HaylenString link, HaylenUiRoutersMatch* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "match", {}}, [&] { *result = RoutersClient::Match::toC(static_cast<RoutersProvider*>(self)->match(router, haylen::core::ContractValues::fromC(link))); });
    }

    static HaylenResult getLocationEntry(void* self, HaylenHandle router, HaylenObject screen, HaylenString* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "getLocation", {}}, [&] {
            haylen::core::ContractArguments::require(screen, RoutersClient::kName, "getLocation", "screen");
            *result = haylen::core::ContractValues::toC(static_cast<RoutersProvider*>(self)->getLocation(router, ScreenClient(screen)));
        });
        // clang-format on
    }

    static HaylenResult saveEntry(void* self, HaylenHandle router, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "save", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<RoutersProvider*>(self)->save(router)); });
    }

    static HaylenResult restoreEntry(void* self, HaylenHandle router, HaylenVariant state, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "restore", {}}, [&] { static_cast<RoutersProvider*>(self)->restore(router, haylen::core::ContractValues::fromC(state)); });
    }

    static HaylenResult getWaitingLinkEntry(void* self, HaylenHandle router, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "getWaitingLink", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<RoutersProvider*>(self)->getWaitingLink(router)); });
    }

    static HaylenResult dropWaitingLinkEntry(void* self, HaylenHandle router, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "dropWaitingLink", {}}, [&] { static_cast<RoutersProvider*>(self)->dropWaitingLink(router); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle router, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RoutersClient::kName, "release", {}}, [&] { static_cast<RoutersProvider*>(self)->release(router); });
    }

    [[nodiscard]] static const HaylenUiRoutersTable& getTable() noexcept {
        static constexpr HaylenUiRoutersTable table{.create = &RoutersProvider::createEntry, .open = &RoutersProvider::openEntry, .push = &RoutersProvider::pushEntry, .match = &RoutersProvider::matchEntry, .getLocation = &RoutersProvider::getLocationEntry, .save = &RoutersProvider::saveEntry, .restore = &RoutersProvider::restoreEntry, .getWaitingLink = &RoutersProvider::getWaitingLinkEntry, .dropWaitingLink = &RoutersProvider::dropWaitingLinkEntry, .release = &RoutersProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::ui
