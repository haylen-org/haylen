// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `8bba7235d681162edb44bd351ac1525003b8ef7a8f58f2dc85c0460517b9c42e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProfilerClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Profiler`, whose object fills the table of the contract with the functions of the class.
class ProfilerProvider {
  public:
    virtual ~ProfilerProvider() = default;

    ProfilerProvider(const ProfilerProvider&) = delete;
    ProfilerProvider& operator=(const ProfilerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ProfilerClient getClient() noexcept {
        return ProfilerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ProfilerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ProfilerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void beginZone(std::string_view name) = 0;
    virtual void endZone() = 0;
    virtual void addSink(HaylenCallback sink, const ProfilerClient::SinkOptions& options) = 0;

  protected:
    ProfilerProvider() = default;

  private:
    static HaylenResult beginZoneEntry(void* self, HaylenString name, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ProfilerClient::kName, "beginZone", {}}, [&] { static_cast<ProfilerProvider*>(self)->beginZone(core::ContractValues::fromC(name)); });
    }

    static HaylenResult endZoneEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ProfilerClient::kName, "endZone", {}}, [&] { static_cast<ProfilerProvider*>(self)->endZone(); });
    }

    static HaylenResult addSinkEntry(void* self, HaylenCallback sink, const HaylenCoreProfilerSinkOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ProfilerClient::kName, "addSink", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_PROFILER_SINK_OPTIONS_TYPE, "haylen.core.Profiler.SinkOptions"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<ProfilerProvider*>(self)->getKnownChains(), ProfilerClient::kName, "addSink");
            static_cast<ProfilerProvider*>(self)->addSink(sink, ProfilerClient::SinkOptions::fromC(*options));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenCoreProfilerTable& getTable() noexcept {
        static constexpr HaylenCoreProfilerTable table{.beginZone = &ProfilerProvider::beginZoneEntry, .endZone = &ProfilerProvider::endZoneEntry, .addSink = &ProfilerProvider::addSinkEntry};
        return table;
    }
};

} // namespace haylen::core
