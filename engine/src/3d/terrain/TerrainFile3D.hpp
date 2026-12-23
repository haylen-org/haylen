#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/Terrain3D.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::io {
class Package;
}

namespace haylen::terrain3d {

// Reads a `.terrain3d` file: a JSON document with the options of a terrain and the files beside it that hold its heights, holes, weights and density maps as bytes, in the order that the setters of `Terrain3D` take them.
class TerrainFile3D final {
  public:
    // Reads the terrain of a file at the asset path with its files from the package. Throws `std::invalid_argument` with a sentence that names the file for what it does not take, and as `io::Package::readAsset` does for a file that is not there.
    [[nodiscard]] static std::shared_ptr<Terrain3D> read(std::span<const std::uint8_t> bytes, std::string_view path, const io::Package& package);

  private:
    static constexpr std::array<std::string_view, 11> kKeys{"resolution", "size", "height", "chunkCells", "layers", "densityMaps", "heights", "format", "holes", "weights", "densityValues"};

    // The bytes of the file that a key names, whose path starts at the folder of the document.
    [[nodiscard]] static std::vector<std::uint8_t> readFile(const core::JsonReader& name, std::string_view path, const io::Package& package);
};

} // namespace haylen::terrain3d
