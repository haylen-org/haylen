#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/procedural/TileRuleSet3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Noise3D.hpp"

namespace haylen::procedural3d {

// Copies what a plugin hands `haylen.procedural3d.Generators3D` into values that a job owns. Every function throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for lists that do not have the size they name and with `HAYLEN_RESULT_UNSUPPORTED` for an unknown value of an enum, while the generators check every other value.
class GeneratorInputs3D final {
  public:
    struct Ground {
        Erosion3D::Grid grid{};
        std::vector<float> heights{};
    };

    // A box of blocks with what fills it: its lowest corner in the world, its layers and its veins, whose voxels lie in the box.
    struct BlockBox {
        spatial3d::Cell3D first{};
        int height = 0;
        std::vector<VoxelVolume3D::Layer> layers{};
        std::vector<VoxelVolume3D::Veins> veins{};
    };

    GeneratorInputs3D() = delete;

    [[nodiscard]] static Ground toGround(const Generators3DClient::Heights& heights);
    [[nodiscard]] static Erosion3D::Options toErosion(const Generators3DClient::ErosionOptions& options);
    [[nodiscard]] static TileRuleSet3D toRules(const Generators3DClient::TileRules& rules);
    [[nodiscard]] static WaveFunctionCollapse3D::Options toOptions(const Generators3DClient::CollapseOptions& options);
    [[nodiscard]] static BlockBox toBox(const Generators3DClient::BlockOptions& options, const Ground& ground);
    [[nodiscard]] static VoxelVolume3D::Block toBlock(std::int32_t block);
    [[nodiscard]] static math::Noise3D::FractalOptions toFractal(const Generators3DClient::Noise& noise);

  private:
    // Returns the grid, or nothing for one without cells.
    [[nodiscard]] static std::optional<TileGrid3D> toGrid(const Generators3DClient::TileGrid& grid);
    [[nodiscard]] static TileGrid3D::Tile toTile(std::int32_t tile, std::int32_t turns) noexcept;
    [[nodiscard]] static std::array<std::string, WaveFunctionCollapse3D::kSides> toSides(const Generators3DClient::Sides& sides);
    [[nodiscard]] static std::array<bool, 3> toAxes(const Generators3DClient::Axes& axes) noexcept;
    [[nodiscard]] static std::vector<std::string> toNames(std::span<const HaylenString> names);
};

} // namespace haylen::procedural3d
