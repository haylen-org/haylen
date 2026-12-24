#include "3d/terrain/ContractTileSource3D.hpp"

#include <cstdint>

#include "haylen/3d/terrain/Terrains3DClient.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::terrain3d {

void ContractTileSource3D::fill(TerrainTiles3D::Key key, Terrain3D& tile) {
    const Terrain3D::Options& options = tile.getOptions();
    const Terrains3DClient::Options asked{
        .resolution = static_cast<std::uint32_t>(options.resolution),
        .size = options.size,
        .height = options.height,
        .position = options.position,
        .chunkCells = static_cast<std::uint32_t>(options.chunkCells),
        .layers = static_cast<std::uint32_t>(options.layers),
        .densityMaps = static_cast<std::uint32_t>(options.densityMaps),
    };

    // The views show the samples of the tile as it is, so what the source leaves alone stays that way.
    Terrain3D::Edit samples = tile.readRegion({.columns = options.resolution, .rows = options.resolution});
    const varn::dataview::DataView heights = varn::dataview::DataView::wrap(samples.heights.data(), samples.heights.size() * sizeof(float), {});
    const varn::dataview::DataView holes = varn::dataview::DataView::wrap(samples.holes.data(), samples.holes.size(), {});
    const varn::dataview::DataView weights = varn::dataview::DataView::wrap(samples.weights.data(), samples.weights.size(), {});
    const varn::dataview::DataView density = samples.density.empty() ? varn::dataview::DataView() : varn::dataview::DataView::wrap(samples.density.data(), samples.density.size(), {});
    const Terrains3DClient::Samples written{.heights = heights.handle(), .holes = holes.handle(), .weights = weights.handle(), .density = density.handle()};
    calls->run([&] { client.fill(key.column, key.row, asked, written); });
    tile.writeRegion(samples);
}

} // namespace haylen::terrain3d
