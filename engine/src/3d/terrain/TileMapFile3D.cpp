#include "3d/terrain/TileMapFile3D.hpp"

#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::terrain3d {

TileMapFile3D TileMapFile3D::read(std::span<const std::uint8_t> bytes, std::string_view path) {
    const std::string text(bytes.begin(), bytes.end());
    TileMapFile3D file;
    file.cells = core::JsonReader::parse(text, path);
    const core::JsonReader reader(file.cells, path);
    reader.requireObject({"tileset", TileMap3D::kKeys[0], TileMap3D::kKeys[1], TileMap3D::kKeys[2]});
    file.tileset = io::Path::join(io::Path::directory(path), reader.at("tileset").readText());
    file.cells.erase("tileset");
    return file;
}

std::vector<assets::Manager::Dependency> TileMapFile3D::getDependencies() const {
    return {{.type = "tileset3d", .path = tileset, .options = core::Json::object()}};
}

std::shared_ptr<TileMap3D> TileMapFile3D::create(assets::Manager& assets, std::string_view path) const {
    auto map = std::make_shared<TileMap3D>(assets.load<std::shared_ptr<Tileset3D>>("tileset3d", tileset));
    map->restore(core::JsonReader(cells, path));
    return map;
}

} // namespace haylen::terrain3d
