// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `73fa9444b02298bdd34129eaa1caa6ffbbfcbf7713119a6cff85fcdccc7d542c`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.StepHook3D`, which calls the table of its provider. Runs at a phase of every step of a world, such as a plugin that pushes the bodies of a world before it advances. The hook may call every function of `Worlds3D`, `Bodies3D`, `Joints3D`, `Characters3D`, `Vehicles3D` and `Ragdolls3D` on the world: it casts rays, moves and pushes bodies, drives joints and vehicles and changes the gravity. Hooks run in the order in which they were added, so the same steps reach the same state on every device.
class StepHook3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics3d.StepHook3D";

    StepHook3DClient() = default;
    explicit StepHook3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DStepHook3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->run == nullptr) {
            return "the function \"run\"";
        }
        return {};
    }

    void run(HaylenHandle world, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->run(self, world, deltaSeconds, failure.getError());
        failure.check(code, kName, "run");
    }

  private:
    const HaylenPhysics3DStepHook3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
