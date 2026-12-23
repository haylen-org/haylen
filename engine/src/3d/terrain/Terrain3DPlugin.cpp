#include "haylen/3d/terrain/Terrain3DPlugin.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "3d/terrain/TerrainComponent3D.hpp"
#include "3d/terrain/TerrainFile3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::terrain3d {

Terrain3DPlugin::Terrain3DPlugin() = default;

Terrain3DPlugin::~Terrain3DPlugin() = default;

void Terrain3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.terrain3d");
    definition.setName("3D terrain");
    definition.provide(*this);
    definition.require(graphics3d::Graphics3DPlugin::kService, graphicsObject);
    definition.require(physics3d::Physics3DPlugin::kService, physicsObject, core::PluginDefinition::Need::Optional);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
}

void Terrain3DPlugin::start(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<Terrain3D>, std::shared_ptr<Terrain3D>, Terrain3D>({
        .name = std::string(kType),
        .extensions = {".terrain3d"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return TerrainFile3D::read(request.bytes, request.path, *request.package); },
        .finalize = [](std::shared_ptr<Terrain3D> terrain, const assets::Manager::Request&) { return terrain; },
    }, getLifetime());
    // clang-format on

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types.
    const TerrainChunks3D::Services drawing{.device = engine.getGraphics(), .jobs = engine.getJobs(), .frames = engine.getFrames(), .assets = engine.getAssets()};
    terrains = std::make_shared<TerrainComponent3D>(engine.getTypes(), TerrainComponent3D::Services{.drawing = drawing, .assets = engine.getAssets(), .graphics = engine.getService<graphics3d::Graphics3DPlugin>(), .physics = engine.findService<physics3d::Physics3DPlugin>()});
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(terrains);
    }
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

std::vector<physics3d::Body> Terrain3DPlugin::getBodies(const nodes::Component& component) const {
    requireType(component);
    const std::unique_ptr<TerrainGround3D>& ground = TerrainComponent3D::getEntry(component).ground;
    return ground ? ground->getBodies() : std::vector<physics3d::Body>();
}

void Terrain3DPlugin::requireType(const nodes::Component& component) const {
    if (component.getType() != terrains) {
        throw std::invalid_argument("This call needs a component of the type \"terrain3d\".");
    }
}

} // namespace haylen::terrain3d
