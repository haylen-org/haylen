#pragma once

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainTiles3D.hpp"

namespace haylen::terrain3d {

// Where the ground of a large world comes from, such as the files of a survey, a format of a studio or a generator, which a `TerrainStream3D` asks for the tiles around the viewer.
class TileSource3D {
  public:
    virtual ~TileSource3D() = default;

    // Gives the tile at a column and row its samples. The terrain is flat, has the options of the tiles and belongs to the call. Workers call it, several at once for tiles of their own, so a source guards what its calls share, and it may read files and take its time. An exception leaves the tile out, whose sentence the stream tells.
    virtual void fill(TerrainTiles3D::Key key, Terrain3D& tile) = 0;
};

} // namespace haylen::terrain3d
