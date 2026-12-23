#include "3d/terrain/TerrainFile3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::terrain3d {

std::shared_ptr<Terrain3D> TerrainFile3D::read(std::span<const std::uint8_t> bytes, std::string_view path, const io::Package& package) {
    const std::string text(bytes.begin(), bytes.end());
    const core::Json document = core::JsonReader::parse(text, path);
    const core::JsonReader reader(document, path);
    reader.requireObject(kKeys);

    Terrain3D::Options options;
    options.size = reader.readFloat("size", options.size);
    options.height = reader.readFloat("height", options.height);
    for (const auto& [key, value] : {std::pair("resolution", &options.resolution), std::pair("chunkCells", &options.chunkCells), std::pair("layers", &options.layers), std::pair("densityMaps", &options.densityMaps)}) {
        if (const std::optional<core::JsonReader> number = reader.find(key)) {
            *value = number->readWhole<int>();
        }
    }

    Terrain3D::HeightFormat format = Terrain3D::HeightFormat::Uint16;
    if (const std::optional<core::JsonReader> named = reader.find("format")) {
        format = named->readName<Terrain3D::HeightFormat>();
    }

    try {
        auto terrain = std::make_shared<Terrain3D>(options);
        if (const std::optional<core::JsonReader> heights = reader.find("heights")) {
            terrain->setHeights(readFile(*heights, path, package), format);
        }
        if (const std::optional<core::JsonReader> holes = reader.find("holes")) {
            terrain->setHoles(readFile(*holes, path, package));
        }
        if (const std::optional<core::JsonReader> weights = reader.find("weights")) {
            terrain->setWeights(readFile(*weights, path, package));
        }
        if (const std::optional<core::JsonReader> density = reader.find("densityValues")) {
            terrain->setDensityValues(readFile(*density, path, package));
        }

        return terrain;
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument(std::format("The terrain \"{}\" does not load. {}", path, error.what()));
    }
}

std::vector<std::uint8_t> TerrainFile3D::readFile(const core::JsonReader& name, std::string_view path, const io::Package& package) {
    return package.readAsset(io::Path::join(io::Path::directory(path), name.readText()));
}

} // namespace haylen::terrain3d
