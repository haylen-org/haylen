// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `adb4367aac300023777d89f546065966701c9878dd6610e47a25a3ba509a6936`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/terrain/TileSource3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTerrain3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::terrain3d {

// The client of the service `haylen.terrain3d.TileSources3D`, which calls the table of its provider. The sources of terrain tiles that plugins add by name, such as `ocean-kit.sea-floor`. An app streams the tiles of a source around its viewer with `terrain3d.newStream`, or with `terrain3d::TerrainStream3D` in C++.
class TileSources3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.terrain3d.TileSources3D";

    TileSources3DClient() = default;
    explicit TileSources3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenTerrain3DTileSources3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, TileSource3DClient source, HaylenOwner owner) const {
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
    const HaylenTerrain3DTileSources3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::terrain3d
