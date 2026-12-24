// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `81df68ac2a14e811ee151d6d9cf80e098136f296fe52b15b3ca8a3c1ffffe6bf`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/RouteScreensClient.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.RouteScreens`, whose object fills the table of the contract with the functions of the class.
class RouteScreensProvider {
  public:
    virtual ~RouteScreensProvider() = default;

    RouteScreensProvider(const RouteScreensProvider&) = delete;
    RouteScreensProvider& operator=(const RouteScreensProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RouteScreensClient getClient() noexcept {
        return RouteScreensClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RouteScreensProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RouteScreensProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ScreenClient makeScreen(std::string_view route, const haylen::core::Variant& parameters) = 0;
    virtual void unmatched(std::string_view link) noexcept = 0;

  protected:
    RouteScreensProvider() = default;

  private:
    static HaylenResult makeScreenEntry(void* self, HaylenString route, HaylenVariant parameters, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RouteScreensClient::kName, "makeScreen", {}}, [&] { *result = static_cast<RouteScreensProvider*>(self)->makeScreen(haylen::core::ContractValues::fromC(route), haylen::core::ContractValues::fromC(parameters)).getObject(); });
    }

    static void unmatchedEntry(void* self, HaylenString link) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RouteScreensClient::kName, "unmatched", {}}, [&]() noexcept { static_cast<RouteScreensProvider*>(self)->unmatched(haylen::core::ContractValues::fromC(link)); });
    }

    [[nodiscard]] static const HaylenUiRouteScreensTable& getTable() noexcept {
        static constexpr HaylenUiRouteScreensTable table{.makeScreen = &RouteScreensProvider::makeScreenEntry, .unmatched = &RouteScreensProvider::unmatchedEntry};
        return table;
    }
};

} // namespace haylen::ui
