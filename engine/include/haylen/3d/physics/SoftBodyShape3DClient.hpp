// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `9911c9ed31fc8e803a49d3b086dc7290369056f1597eba75d30d9372f598e1f2`.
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPhysics3DSoftBodyShape3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
