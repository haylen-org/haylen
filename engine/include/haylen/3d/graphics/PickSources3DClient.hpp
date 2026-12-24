// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `14b4c02131a7f6c0e556fc927be337c9ec049bd5724ddb705028d2527e0d5879`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.PickSources3D`, which calls the table of its provider. The sources of picks of plugins, which tell the inspector where the instances of render worlds stand and move them. While a person picks on the screen in development, the inspector selects the instance under the press and shows a gizmo at its place. An instance that a plugin places itself, such as a car that its simulation drives, stands where its source says, and a drag of the gizmo reaches the source, which moves what it keeps, so the next frame does not take the edit back. An instance that no source places stands at its place in the world, and the gizmo moves it there.
class PickSources3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics3d.PickSources3D";

    PickSources3DClient() = default;
    explicit PickSources3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DPickSources3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, PickSource3DClient source, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), source.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle source) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, source, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphics3DPickSources3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
