// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `f47b12f07218ae26e1b32a2b0f1c80db1aae3cdef05bfe67b6c908ad9f73754e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/ViewEffect3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.ViewEffects3D`, which calls the table of its provider. The effects of the screen of plugins, which the 3D views whose cameras name them run on their surfaces before they light themselves, in the order that the camera names them with the built-in ones, until they are removed or their owners end.
class ViewEffects3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics3d.ViewEffects3D";

    ViewEffects3DClient() = default;
    explicit ViewEffects3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DViewEffects3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, ViewEffect3DClient effect, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), effect.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, effect, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphics3DViewEffects3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
