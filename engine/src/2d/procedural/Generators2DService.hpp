#pragma once

#include <optional>
#include <string_view>

#include "haylen/2d/procedural/Generators2DProvider.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::procedural2d {

// The provider of `haylen.procedural2d.Generators2D`, which makes the grids of 2D maps for plugins. The grid that a call answers stays valid until the next call.
class Generators2DService final : public Generators2DProvider {
  public:
    [[nodiscard]] Generators2DClient::Grid generateCave(const Generators2DClient::CaveOptions& options) override;
    [[nodiscard]] Generators2DClient::Grid generateWalk(const Generators2DClient::WalkOptions& options) override;
    [[nodiscard]] Generators2DClient::Grid generateDungeon(HaylenSink rooms, const Generators2DClient::DungeonOptions& options) override;
    [[nodiscard]] Generators2DClient::Grid generateMaze(const Generators2DClient::MazeOptions& options) override;
    [[nodiscard]] Generators2DClient::Grid collapse(const Generators2DClient::Grid& sample, const Generators2DClient::CollapseOptions& options) override;
    [[nodiscard]] Generators2DClient::Grid autotile(const Generators2DClient::Grid& terrain, const Generators2DClient::AutotileOptions& options) override;

  private:
    // Keeps the grid of the last call and answers it.
    [[nodiscard]] Generators2DClient::Grid keep(spatial2d::CellGrid2D grid);

    // Makes the grid of a plugin, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for one whose cells do not match its size.
    [[nodiscard]] static spatial2d::CellGrid2D read(const Generators2DClient::Grid& grid, std::string_view subject);

    std::optional<spatial2d::CellGrid2D> last;
};

} // namespace haylen::procedural2d
