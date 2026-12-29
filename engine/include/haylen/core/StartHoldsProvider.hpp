// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `08ee65a377b715a6ee5cb12b4a5a7cc2aa9029889710772b3509c9a2e659742d`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StartHoldsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StartHoldsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StartHoldsClient getInner() const noexcept {
        return StartHoldsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void hold(const StartHoldsClient::Options& options) = 0;

  protected:
    StartHoldsProvider() = default;

  private:
    HaylenObject inner{};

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
