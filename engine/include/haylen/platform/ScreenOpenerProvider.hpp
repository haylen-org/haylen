// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `bc82cf8972a1bd7e183d3dadf1bf8ac479e9c171eb8b7fc6f20acf86f621c2a5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"
#include "haylen/platform/ScreensClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.ScreenOpener`, whose object fills the table of the contract with the functions of the class.
class ScreenOpenerProvider {
  public:
    virtual ~ScreenOpenerProvider() = default;

    ScreenOpenerProvider(const ScreenOpenerProvider&) = delete;
    ScreenOpenerProvider& operator=(const ScreenOpenerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ScreenOpenerClient getClient() noexcept {
        return ScreenOpenerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ScreenOpenerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ScreenOpenerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void open(const ScreensClient::Request& request) = 0;
    virtual void cancel(std::uint64_t id) noexcept = 0;

  protected:
    ScreenOpenerProvider() = default;

  private:
    static HaylenResult openEntry(void* self, const HaylenPlatformScreensRequest* request, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScreenOpenerClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_SCREENS_REQUEST_TYPE, "haylen.platform.Screens.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<ScreenOpenerProvider*>(self)->getKnownChains(), ScreenOpenerClient::kName, "open");
            static_cast<ScreenOpenerProvider*>(self)->open(ScreensClient::Request::fromC(*request));
        });
        // clang-format on
    }

    static void cancelEntry(void* self, uint64_t id) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScreenOpenerClient::kName, "cancel", {}}, [&]() noexcept { static_cast<ScreenOpenerProvider*>(self)->cancel(id); });
    }

    [[nodiscard]] static const HaylenPlatformScreenOpenerTable& getTable() noexcept {
        static constexpr HaylenPlatformScreenOpenerTable table{.open = &ScreenOpenerProvider::openEntry, .cancel = &ScreenOpenerProvider::cancelEntry};
        return table;
    }
};

} // namespace haylen::platform
