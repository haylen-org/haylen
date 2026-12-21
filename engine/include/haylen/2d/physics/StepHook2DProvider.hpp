// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `e8e8f3db3d572921856d89755de3a4e0423ea888f7f3ac6db17c926a815a5563`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/StepHook2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.StepHook2D`, whose object fills the table of the contract with the functions of the class.
class StepHook2DProvider {
  public:
    virtual ~StepHook2DProvider() = default;

    StepHook2DProvider(const StepHook2DProvider&) = delete;
    StepHook2DProvider& operator=(const StepHook2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StepHook2DClient getClient() noexcept {
        return StepHook2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StepHook2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StepHook2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void run(HaylenHandle world, float deltaSeconds) = 0;

  protected:
    StepHook2DProvider() = default;

  private:
    static HaylenResult runEntry(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StepHook2DClient::kName, "run", {}}, [&] { static_cast<StepHook2DProvider*>(self)->run(world, deltaSeconds); });
    }

    [[nodiscard]] static const HaylenPhysics2DStepHook2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DStepHook2DTable table{.run = &StepHook2DProvider::runEntry};
        return table;
    }
};

} // namespace haylen::physics2d
