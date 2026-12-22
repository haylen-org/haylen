// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `e377b1a60b5f11cdd243add4fce82ce36c636dbbeee472c2df0700b595517328`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.StepHook3D`, which calls the table of its provider. A function that runs at one phase of every step of a world, such as a plugin that pushes the bodies of a world before it advances or reads where they went after it.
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
