// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `e075208f431cb98f5638e52d6b2233560aee1ea61557accac6b0dd14da0bae5d`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.SoftBodyShape3D`, which calls the table of its provider. A template of soft bodies that a backend made, which many soft bodies share and which belongs to no world.
class SoftBodyShape3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics3d.SoftBodyShape3D";

    SoftBodyShape3DClient() = default;
    explicit SoftBodyShape3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DSoftBodyShape3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPhysics3DSoftBodyShape3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
