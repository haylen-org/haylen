#include "haylen/3d/terrain/Terrain3DPlugin.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "3d/terrain/TerrainComponent3D.hpp"
#include "3d/terrain/TerrainFile3D.hpp"
#include "3d/terrain/Terrains3DService.hpp"
#include "3d/terrain/TileMapComponent3D.hpp"
#include "3d/terrain/TileMapFile3D.hpp"
#include "3d/terrain/TileMaps3DService.hpp"
#include "3d/terrain/TileSources3DService.hpp"
#include "3d/terrain/TilesetFile3D.hpp"
#include "3d/terrain/Tilesets3DService.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Materials3DClient.hpp"
#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/3d/graphics/Models3DClient.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/terrain/Terrains3DClient.hpp"
#include "haylen/3d/terrain/TileMaps3DClient.hpp"
#include "haylen/3d/terrain/TileSources3DClient.hpp"
#include "haylen/3d/terrain/Tilesets3DClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::terrain3d {

Terrain3DPlugin::Terrain3DPlugin() : terrainsService(std::make_unique<Terrains3DService>(*this)), tileSourcesService(std::make_unique<TileSources3DService>(tileSources)), tilesetsService(std::make_unique<Tilesets3DService>()), tileMapsService(std::make_unique<TileMaps3DService>(*this, *tilesetsService)) {}

Terrain3DPlugin::~Terrain3DPlugin() = default;

void Terrain3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.terrain3d");
    definition.setName("3D terrain");
    definition.provide(*this);
    definition.provide(Terrains3DClient::kName, terrainsService->getObject());
    definition.provide(TileSources3DClient::kName, tileSourcesService->getObject());
    definition.provide(Tilesets3DClient::kName, tilesetsService->getObject());
    definition.provide(TileMaps3DClient::kName, tileMapsService->getObject());
    definition.require(graphics3d::Graphics3DPlugin::kService, graphicsObject);
    definition.require(graphics3d::Meshes3DClient::kName, meshesObject);
    definition.require(graphics3d::Materials3DClient::kName, materialsObject);
    definition.require(graphics3d::Models3DClient::kName, modelsObject);
    definition.require(physics3d::Physics3DPlugin::kService, physicsObject, core::PluginDefinition::Need::Optional);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
}

void Terrain3DPlugin::start(core::Engine& engine) {
    engine.getTypes().add<Terrain3D>();
    engine.getTypes().add<Tileset3D>();
    engine.getTypes().add<TileMap3D>();
    terrainsService->start(engine, materialsObject);
    tileSourcesService->start(core::Owners(engine.getKernel()));
    tilesetsService->start(engine, meshesObject, materialsObject, modelsObject);
    tileMapsService->start(engine);

    // clang-format off
    engine.getAssets().addType<std::shared_ptr<Terrain3D>, std::shared_ptr<Terrain3D>, Terrain3D>({
        .name = std::string(kType),
        .extensions = {".terrain3d"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return TerrainFile3D::read(request.bytes, request.path, *request.package); },
        .finalize = [](std::shared_ptr<Terrain3D> terrain, const assets::Manager::Request&) { return terrain; },
        .reload = [this](const std::shared_ptr<Terrain3D>& terrain, assets::Manager::Request& request) {
            terrain->assign(*TerrainFile3D::read(request.bytes, request.path, *request.package));
            terrains->tellReload(terrain);
        },
    }, getLifetime());
    engine.getAssets().addKind<std::shared_ptr<Terrain3D>, Terrain3D>(kType, engine.getTypes(), [](Terrain3D& terrain, const assets::Manager::Request&) {
        return terrain.shared_from_this();
    }, [this](const std::shared_ptr<Terrain3D>& terrain, const std::shared_ptr<Terrain3D>& made, const assets::Manager::Request&) {
        terrain->assign(*made);
        terrains->tellReload(terrain);
    });
    // clang-format on

    // Files change in development alone, so the components keep the assets they copied only there.
    const bool develops = engine.getDevelopmentSession() != nullptr;

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types.
    const TerrainChunks3D::Services drawing{.device = engine.getGraphics(), .jobs = engine.getJobs(), .frames = engine.getFrames(), .assets = engine.getAssets()};
    terrains = std::make_shared<TerrainComponent3D>(engine.getTypes(), TerrainComponent3D::Services{.drawing = drawing, .assets = engine.getAssets(), .graphics = engine.getService<graphics3d::Graphics3DPlugin>(), .physics = engine.findService<physics3d::Physics3DPlugin>(), .reloads = develops ? std::make_shared<TerrainComponent3D::Reloads>() : nullptr});
    maps = std::make_shared<TileMapComponent3D>(engine.getTypes(), TileMapComponent3D::Services{.assets = engine.getAssets(), .graphics = engine.getService<graphics3d::Graphics3DPlugin>(), .physics = engine.findService<physics3d::Physics3DPlugin>(), .reloads = develops ? std::make_shared<TileMapComponent3D::Reloads>() : nullptr});
    addTileTypes(engine);
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(terrains);
        plugin->getComponentTypes().add(maps);
    }
}

void Terrain3DPlugin::stop(core::Engine&) {
    tileSourcesService->stop();
    tileMapsService->stop();
    tilesetsService->stop();
    terrainsService->stop();
}

// A tileset that hot reload reads again changes in place, so every map shows it.
void Terrain3DPlugin::addTileTypes(core::Engine& engine) {
    assets::Manager& manager = engine.getAssets();
    // clang-format off
    manager.addType<std::shared_ptr<Tileset3D>, TilesetFile3D, Tileset3D>({
        .name = std::string(kTilesetType),
        .extensions = {".tileset3d"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return TilesetFile3D::read(request.bytes, request.path); },
        .finalize = [&manager](TilesetFile3D file, const assets::Manager::Request& request) { return file.create(manager, request.path); },
        .reload = [&manager](const std::shared_ptr<Tileset3D>& tileset, assets::Manager::Request& request) { tileset->assign(*TilesetFile3D::read(request.bytes, request.path).create(manager, request.path)); },
        .dependencies = [](const TilesetFile3D& file, const assets::Manager::Request&) { return file.getDependencies(); },
    }, getLifetime());
    manager.addType<std::shared_ptr<TileMap3D>, TileMapFile3D, TileMap3D>({
        .name = std::string(kTileMapType),
        .extensions = {".tilemap3d"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return TileMapFile3D::read(request.bytes, request.path); },
        .finalize = [&manager](TileMapFile3D file, const assets::Manager::Request& request) { return file.create(manager, request.path); },
        .reload = [this, &manager](const std::shared_ptr<TileMap3D>& map, assets::Manager::Request& request) {
            map->assign(*TileMapFile3D::read(request.bytes, request.path).create(manager, request.path));
            maps->tellReload(map);
        },
        .dependencies = [](const TileMapFile3D& file, const assets::Manager::Request&) { return file.getDependencies(); },
    }, getLifetime());
    manager.addKind<std::shared_ptr<Tileset3D>, Tileset3D>(kTilesetType, engine.getTypes(), [](Tileset3D& tileset, const assets::Manager::Request&) {
        return tileset.shared_from_this();
    }, [](const std::shared_ptr<Tileset3D>& tileset, const std::shared_ptr<Tileset3D>& made, const assets::Manager::Request&) {
        tileset->assign(*made);
    });
    manager.addKind<std::shared_ptr<TileMap3D>, TileMap3D>(kTileMapType, engine.getTypes(), [](TileMap3D& map, const assets::Manager::Request&) {
        return map.shared_from_this();
    }, [this](const std::shared_ptr<TileMap3D>& map, const std::shared_ptr<TileMap3D>& made, const assets::Manager::Request&) {
        map->assign(*made);
        maps->tellReload(map);
    });
    // clang-format on
}

std::shared_ptr<const nodes::ComponentType> Terrain3DPlugin::getTerrainType() const noexcept {
    return terrains;
}

void Terrain3DPlugin::setTerrain(const nodes::Component& component, std::shared_ptr<Terrain3D> terrain) const {
    requireType(component);
    TerrainComponent3D::setSource(component, terrain ? TerrainSource3D(std::move(terrain)) : TerrainSource3D());
}

void Terrain3DPlugin::setTiles(const nodes::Component& component, std::shared_ptr<TerrainTiles3D> tiles) const {
    requireType(component);
    TerrainComponent3D::setSource(component, tiles ? TerrainSource3D(std::move(tiles)) : TerrainSource3D());
}

std::shared_ptr<Terrain3D> Terrain3DPlugin::getTerrain(const nodes::Component& component) const {
    requireType(component);
    return TerrainComponent3D::getEntry(component).source.getTerrain();
}

std::shared_ptr<TerrainTiles3D> Terrain3DPlugin::getTiles(const nodes::Component& component) const {
    requireType(component);
    return TerrainComponent3D::getEntry(component).source.getGrid();
}

void Terrain3DPlugin::setMaterial(const nodes::Component& component, graphics3d::Material3D material) const {
    requireType(component);
    if (!material.isValid()) {
        throw std::invalid_argument("A terrain component needs a valid material.");
    }

    TerrainComponent3D::setMaterial(component, std::move(material));
}

graphics3d::Material3D Terrain3DPlugin::getMaterial(const nodes::Component& component) const {
    requireType(component);
    return TerrainComponent3D::getEntry(component).material;
}

std::shared_ptr<const nodes::ComponentType> Terrain3DPlugin::getTileMapType() const noexcept {
    return maps;
}

void Terrain3DPlugin::setTileMap(const nodes::Component& component, std::shared_ptr<TileMap3D> map) const {
    requireTileMapType(component);
    TileMapComponent3D::setMap(component, std::move(map));
}

std::shared_ptr<TileMap3D> Terrain3DPlugin::getTileMap(const nodes::Component& component) const {
    requireTileMapType(component);
    return TileMapComponent3D::getEntry(component).map;
}

std::vector<physics3d::Body3D> Terrain3DPlugin::getBodies(const nodes::Component& component) const {
    if (component.getType() == maps) {
        return TileMapComponent3D::getEntry(component).colliders->getBodies();
    }
    if (component.getType() != terrains) {
        throw std::invalid_argument("The bodies of colliders belong to components of the types \"terrain3d\" and \"tileMap3d\".");
    }

    const std::unique_ptr<TerrainGround3D>& ground = TerrainComponent3D::getEntry(component).ground;
    return ground ? ground->getBodies() : std::vector<physics3d::Body3D>();
}

void Terrain3DPlugin::requireType(const nodes::Component& component) const {
    if (component.getType() != terrains) {
        throw std::invalid_argument("This call needs a component of the type \"terrain3d\".");
    }
}

void Terrain3DPlugin::requireTileMapType(const nodes::Component& component) const {
    if (component.getType() != maps) {
        throw std::invalid_argument("This call needs a component of the type \"tileMap3d\".");
    }
}

} // namespace haylen::terrain3d
