// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `749efdfd6f504092e2c9efc11996b6105ccf563a0f4481b24165fac1447be4d6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/StartHoldsClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.StartHolds`, whose object fills the table of the contract with the functions of the class.
class StartHoldsProvider {
  public:
    virtual ~StartHoldsProvider() = default;

    StartHoldsProvider(const StartHoldsProvider&) = delete;
    StartHoldsProvider& operator=(const StartHoldsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StartHoldsClient getClient() noexcept {
        return StartHoldsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void hold(const StartHoldsClient::Options& options) = 0;

  protected:
    StartHoldsProvider() = default;

  private:
    static HaylenResult holdEntry(void* self, const HaylenCoreStartHoldsOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, StartHoldsClient::kName, "hold", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_START_HOLDS_OPTIONS_TYPE, "haylen.core.StartHolds.Options"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<StartHoldsProvider*>(self)->getKnownChains(), StartHoldsClient::kName, "hold");
            static_cast<StartHoldsProvider*>(self)->hold(StartHoldsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenCoreStartHoldsTable& getTable() noexcept {
        static constexpr HaylenCoreStartHoldsTable table{.hold = &StartHoldsProvider::holdEntry};
        return table;
    }
};

} // namespace haylen::core
