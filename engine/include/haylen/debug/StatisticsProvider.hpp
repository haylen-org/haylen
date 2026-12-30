// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `d151b28e0405b5bea906ee1e50b0b277ec20d624ca2f55c99fad9c05700e2597`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/StatisticsClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Statistics`, whose object fills the table of the contract with the functions of the class.
class StatisticsProvider {
  public:
    virtual ~StatisticsProvider() = default;

    StatisticsProvider(const StatisticsProvider&) = delete;
    StatisticsProvider& operator=(const StatisticsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StatisticsClient getClient() noexcept {
        return StatisticsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StatisticsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StatisticsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] StatisticsClient getInner() const noexcept {
        return StatisticsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void read(HaylenSink values) = 0;

  protected:
    StatisticsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult readEntry(void* self, HaylenSink values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StatisticsClient::kName, "read", {}}, [&] { static_cast<StatisticsProvider*>(self)->read(values); });
    }

    [[nodiscard]] static const HaylenDebugStatisticsTable& getTable() noexcept {
        static constexpr HaylenDebugStatisticsTable table{.read = &StatisticsProvider::readEntry};
        return table;
    }
};

} // namespace haylen::debug
