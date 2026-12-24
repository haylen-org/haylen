// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `2eb713c8bbe66fa9d024dbf0a60fc8c4882abebafc18d3af7320f4eca11b0d98`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The client of the interface `haylen.physics2d.StepHook2D`, which calls the table of its provider. Runs at a phase of every step of a world, such as a plugin that pushes the bodies of a world before it advances. The hook may call every function of `Worlds2D`, `Bodies2D`, `Joints2D`, `Characters2D`, `Vehicles2D` and `Ragdolls2D` on the world: it casts rays, moves and pushes bodies, drives joints and vehicles and changes the gravity. Hooks run in the order in which they were added, so the same steps reach the same state on every device.
class StepHook2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics2d.StepHook2D";

    StepHook2DClient() = default;
    explicit StepHook2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DStepHook2DTable*>(object.table)), self(object.self) {}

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
    const HaylenPhysics2DStepHook2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
