// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `24cce59dcbc9abe0deba80a3242ce9f7ad24a0cf80e5877feae699c69356d194`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.BackgroundHolds`, whose object fills the table of the contract with the functions of the class.
class BackgroundHoldsProvider {
  public:
    virtual ~BackgroundHoldsProvider() = default;

    BackgroundHoldsProvider(const BackgroundHoldsProvider&) = delete;
    BackgroundHoldsProvider& operator=(const BackgroundHoldsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BackgroundHoldsClient getClient() noexcept {
        return BackgroundHoldsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual BackgroundHoldClient hold(std::string_view reason, HaylenCallback expired) = 0;

  protected:
    BackgroundHoldsProvider() = default;

  private:
    static HaylenResult holdEntry(void* self, HaylenString reason, HaylenCallback expired, HaylenObject* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, BackgroundHoldsClient::kName, "hold", {}}, [&] { *result = static_cast<BackgroundHoldsProvider*>(self)->hold(core::ContractValues::fromC(reason), expired).getObject(); });
    }

    [[nodiscard]] static const HaylenPlatformBackgroundHoldsTable& getTable() noexcept {
        static constexpr HaylenPlatformBackgroundHoldsTable table{.hold = &BackgroundHoldsProvider::holdEntry};
        return table;
    }
};

} // namespace haylen::platform
