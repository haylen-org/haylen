// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `4aacf98cfab2591882c83b9aece6853fa2bf8cd02f37ba94e2e40807f97310e8`.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ProfilerClient getInner() const noexcept {
        return ProfilerClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void beginZone(std::string_view name) = 0;
    virtual void endZone() = 0;
    virtual void addSink(HaylenCallback sink, const ProfilerClient::SinkOptions& options) = 0;

  protected:
    ProfilerProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult beginZoneEntry(void* self, HaylenString name, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ProfilerClient::kName, "beginZone", {}}, [&] { static_cast<ProfilerProvider*>(self)->beginZone(core::ContractValues::fromC(name)); });
    }

    static HaylenResult endZoneEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ProfilerClient::kName, "endZone", {}}, [&] { static_cast<ProfilerProvider*>(self)->endZone(); });
    }

    static HaylenResult addSinkEntry(void* self, HaylenCallback sink, const HaylenCoreProfilerSinkOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ProfilerClient::kName, "addSink", {{options == nullptr ? nullptr : &options->header, HAYLEN_CORE_PROFILER_SINK_OPTIONS_TYPE, "haylen.core.Profiler.SinkOptions"}}}, [&]() noexcept {
            core::ContractArguments::release(sink);
            if (options != nullptr && options->header.type == HAYLEN_CORE_PROFILER_SINK_OPTIONS_TYPE) {
                static_cast<ProfilerProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            core::ContractChain::requireKnown(options->header.next, static_cast<ProfilerProvider*>(self)->getKnownChains(), ProfilerClient::kName, "addSink");
            core::ContractArguments::requireOwner(options->owner, ProfilerClient::kName, "addSink", "options.owner");
            const auto optionsValue = ProfilerClient::SinkOptions::fromC(*options);
            handed.pass();
            static_cast<ProfilerProvider*>(self)->addSink(sink, optionsValue);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenCoreProfilerTable& getTable() noexcept {
        static constexpr HaylenCoreProfilerTable table{.beginZone = &ProfilerProvider::beginZoneEntry, .endZone = &ProfilerProvider::endZoneEntry, .addSink = &ProfilerProvider::addSinkEntry};
        return table;
    }
};

} // namespace haylen::core
