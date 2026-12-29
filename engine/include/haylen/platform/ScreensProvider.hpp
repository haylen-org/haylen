// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fce29e4791b24d7641013efacc6d2bba4d188f9d92fc9d7bb8b21a845bcbe5cd`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/ScreensClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Screens`, whose object fills the table of the contract with the functions of the class.
class ScreensProvider {
  public:
    virtual ~ScreensProvider() = default;

    ScreensProvider(const ScreensProvider&) = delete;
    ScreensProvider& operator=(const ScreensProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ScreensClient getClient() noexcept {
        return ScreensClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ScreensProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ScreensProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ScreensClient getInner() const noexcept {
        return ScreensClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void open(const ScreensClient::Request& request) = 0;
    virtual void cancel(std::uint64_t id) = 0;

  protected:
    ScreensProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult openEntry(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreensClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_SCREENS_REQUEST_TYPE, "haylen.platform.Screens.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<ScreensProvider*>(self)->getKnownChains(), ScreensClient::kName, "open");
            static_cast<ScreensProvider*>(self)->open(ScreensClient::Request::fromC(*request));
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, uint64_t id, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreensClient::kName, "cancel", {}}, [&] { static_cast<ScreensProvider*>(self)->cancel(id); });
    }

    [[nodiscard]] static const HaylenPlatformScreensTable& getTable() noexcept {
        static constexpr HaylenPlatformScreensTable table{.open = &ScreensProvider::openEntry, .cancel = &ScreensProvider::cancelEntry};
        return table;
    }
};

} // namespace haylen::platform
