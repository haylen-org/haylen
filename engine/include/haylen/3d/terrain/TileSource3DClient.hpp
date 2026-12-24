// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `4d20be69788f8edfa342829bab72e1043ec58a5ecec2d2348437755e091035d8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/terrain/Terrains3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTerrain3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::terrain3d {

// The client of the interface `haylen.terrain3d.TileSource3D`, which calls the table of its provider. Where the ground of a large world comes from, such as the files of a survey, a format of a studio or a generator. The streams of an app ask it for the tiles around the viewer. The source stays valid while it is added.
class TileSource3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.terrain3d.TileSource3D";

    TileSource3DClient() = default;
    explicit TileSource3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenTerrain3DTileSource3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->fill == nullptr) {
            return "the function \"fill\"";
        }
        return {};
    }

    void fill(std::int32_t column, std::int32_t row, const Terrains3DClient::Options& tile, const Terrains3DClient::Samples& samples) const {
        const HaylenTerrain3DTerrains3DOptions tileValue = Terrains3DClient::Options::toC(tile);
        const HaylenTerrain3DTerrains3DSamples samplesValue = Terrains3DClient::Samples::toC(samples);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fill(self, column, row, &tileValue, &samplesValue, failure.getError());
        failure.check(code, kName, "fill");
    }

  private:
    const HaylenTerrain3DTileSource3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::terrain3d
