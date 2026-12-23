#include "3d/terrain/TilesetFile3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::terrain3d {

core::Json TilesetFile3D::getModelOptions() {
    return core::Json{{"keepData", true}};
}

void TilesetFile3D::readValues(const core::JsonReader& reader, std::string_view path, Item& item) {
    if (const std::optional<core::JsonReader> model = reader.find("model")) {
        item.model = io::Path::join(io::Path::directory(path), model->readText());
    }

    reader.readInto("collider", item.values.collider);
    reader.readInto("friction", item.values.friction);
    reader.readInto("restitution", item.values.restitution);
    reader.readInto("navigable", item.values.navigable);
    reader.readInto("area", item.values.area);
    reader.readInto("castsShadows", item.values.castsShadows);
}

TilesetFile3D::Item TilesetFile3D::readItem(const core::JsonReader& reader, std::string_view path, const Item& shared) {
    reader.requireObject(kTileKeys);
    Item item = shared;
    readValues(reader, path, item);
    item.values.name = reader.at("name").readText();
    item.node = reader.readText("node", item.values.name);
    reader.readInto("colliderNode", item.colliderNode);
    reader.readInto("navigationNode", item.navigationNode);
    if (item.model.empty()) {
        reader.failBecause("names no model. Add the key \"model\" to the file or to the tile.");
    }

    if (reader.find("position") || reader.find("rotation") || reader.find("scale")) {
        math::Vec3 position;
        math::Quat rotation = math::Quat::identity();
        math::Vec3 scale{1.0F, 1.0F, 1.0F};
        reader.readInto("position", position);
        reader.readInto("rotation", rotation);
        reader.readInto("scale", scale);
        if (!(rotation.getLengthSquared() > 0.0F)) {
            reader.at("rotation").fail("a rotation with a length above 0");
        }

        item.transform = math::Mat4::compose(position, rotation.getNormalized(), scale);
    }

    return item;
}

TilesetFile3D TilesetFile3D::read(std::span<const std::uint8_t> bytes, std::string_view path) {
    const std::string text(bytes.begin(), bytes.end());
    const core::Json document = core::JsonReader::parse(text, path);
    const core::JsonReader reader(document, path);
    reader.requireObject(kKeys);

    TilesetFile3D file;
    readValues(reader, path, file.shared);
    if (const std::optional<core::JsonReader> tiles = reader.find("tiles")) {
        file.items = tiles->readList<Item>([&](const core::JsonReader& tile) { return readItem(tile, path, file.shared); });
    } else {
        static_cast<void>(reader.at("model"));
    }

    return file;
}

std::vector<assets::Manager::Dependency> TilesetFile3D::getDependencies() const {
    std::vector<std::string> models;
    if (!items) {
        models.push_back(shared.model);
    } else {
        for (const Item& item : *items) {
            if (std::ranges::find(models, item.model) == models.end()) {
                models.push_back(item.model);
            }
        }
    }

    std::vector<assets::Manager::Dependency> needed;
    for (std::string& model : models) {
        needed.push_back({.type = "model3d", .path = std::move(model), .options = getModelOptions()});
    }

    return needed;
}

std::shared_ptr<Tileset3D> TilesetFile3D::create(assets::Manager& assets, std::string_view path) const {
    auto tileset = std::make_shared<Tileset3D>();
    try {
        if (!items) {
            tileset->addModel(assets.load<graphics3d::Model3D>("model3d", shared.model, getModelOptions()), shared.values);
            return tileset;
        }

        for (const Item& item : *items) {
            const auto model = assets.load<graphics3d::Model3D>("model3d", item.model, getModelOptions());
            Tileset3D::Tile tile = Tileset3D::makeTile(model, Tileset3D::findNode(model, item.node), item.values);
            tile.name = item.values.name;
            tile.transform = item.transform ? *item.transform * tile.transform : tile.transform;
            if (!item.colliderNode.empty()) {
                tile.colliderMesh = Tileset3D::makeMesh(model, Tileset3D::findNode(model, item.colliderNode));
            }
            if (!item.navigationNode.empty()) {
                tile.navigationMesh = Tileset3D::makeMesh(model, Tileset3D::findNode(model, item.navigationNode));
            }

            static_cast<void>(tileset->addTile(std::move(tile)));
        }
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument(std::format("The tileset \"{}\" does not load. {}", path, error.what()));
    }

    return tileset;
}

} // namespace haylen::terrain3d
