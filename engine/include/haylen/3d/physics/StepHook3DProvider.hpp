// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `f9fba3b3b53c77538c4b12745c2e165849b26542f7070b126ed6a7e460e1af14`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/StepHook3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.StepHook3D`, whose object fills the table of the contract with the functions of the class.
class StepHook3DProvider {
  public:
    virtual ~StepHook3DProvider() = default;

    StepHook3DProvider(const StepHook3DProvider&) = delete;
    StepHook3DProvider& operator=(const StepHook3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StepHook3DClient getClient() noexcept {
        return StepHook3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StepHook3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StepHook3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void run(HaylenHandle world, float deltaSeconds) = 0;

  protected:
    StepHook3DProvider() = default;

  private:
    static HaylenResult runEntry(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StepHook3DClient::kName, "run", {}}, [&] { static_cast<StepHook3DProvider*>(self)->run(world, deltaSeconds); });
    }

    [[nodiscard]] static const HaylenPhysics3DStepHook3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DStepHook3DTable table{.run = &StepHook3DProvider::runEntry};
        return table;
    }
};

} // namespace haylen::physics3d
