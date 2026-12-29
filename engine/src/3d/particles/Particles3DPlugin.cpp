#include "haylen/3d/particles/Particles3DPlugin.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/particles/Cloths3DService.hpp"
#include "3d/particles/Emitters3DService.hpp"
#include "3d/particles/Fluids3DService.hpp"
#include "3d/particles/GpuSimulation3D.hpp"
#include "3d/particles/ParticleKit3D.hpp"
#include "3d/particles/ParticlesComponent3D.hpp"
#include "haylen/3d/gltf/Gltf3DPlugin.hpp"
#include "haylen/3d/gltf/GltfExtensions3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/particles/Cloths3DClient.hpp"
#include "haylen/3d/particles/Emitters3DClient.hpp"
#include "haylen/3d/particles/Fluids3DClient.hpp"
#include "haylen/3d/particles/Modules3DClient.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::particles3d {

Particles3DPlugin::Particles3DPlugin() : modules(std::make_unique<core::NamedRegistry<Modules3DProvider, Module3DClient>>("particle module", "weather.wind", Modules3DClient::kName)), clothsService(std::make_unique<Cloths3DService>(*this)), fluidsService(std::make_unique<Fluids3DService>(*this)), emittersService(std::make_unique<Emitters3DService>(*this)) {}

Particles3DPlugin::~Particles3DPlugin() = default;

void Particles3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.particles3d");
    definition.setName("3D particles");
    definition.provide(*this);
    definition.provide(Modules3DClient::kName, modules->getObject());
    definition.provide(Cloths3DClient::kName, clothsService->getObject());
    definition.provide(Fluids3DClient::kName, fluidsService->getObject());
    definition.provide(Emitters3DClient::kName, emittersService->getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(gltf::Gltf3DPlugin::kService, gltfObject);
    definition.require(graphics3d::Graphics3DPlugin::kService, graphicsObject);
    definition.require(graphics3d::Meshes3DClient::kName, meshesObject);
    definition.require(physics3d::Physics3DPlugin::kService, physicsObject);
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Particles3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Particles3DPlugin::endFrame>(core::Stages::kEndFrame);
}

void Particles3DPlugin::start(core::Engine& engine) {
    modules->start(core::LifetimesClient(lifetimesObject));
    const graphics3d::Graphics3DPlugin& graphics = engine.getService<graphics3d::Graphics3DPlugin>();
    kit = std::make_shared<ParticleKit3D>(engine.getGraphics(), graphics.getShaders(), std::make_shared<GpuSimulation3D>(engine.getGraphics(), engine.getFrameComposer(), graphics.getShaders()), engine.findClient<audio::MixerClient>());
    jobs = &engine.getJobs();
    addEffectType(engine);
    clothsService->start(engine, meshesObject);
    fluidsService->start(engine, meshesObject);

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types.
    particles = std::make_shared<ParticlesComponent3D>(engine.getTypes(), ParticlesComponent3D::Services{.assets = engine.getAssets(), .jobs = engine.getJobs(), .graphics = graphics, .physics = engine.getService<physics3d::Physics3DPlugin>(), .kit = kit});
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(particles);
    }

    emittersService->start(engine, particles);
    engine.getAssets().addKind<std::shared_ptr<ParticleEffect3D>, ParticleEffect3D>(kType, engine.getTypes(), [](ParticleEffect3D& effect, const assets::Manager::Request&) { return effect.shared_from_this(); });
}

void Particles3DPlugin::stop(core::Engine&) {
    fluidsService->stop();
    clothsService->stop();
    emitters.clear();
    systems.clear();
    trails.clear();
    fluids.clear();
    cloths.clear();
    kit->stop();
    kit.reset();
    modules->stop();
}

void Particles3DPlugin::addEffectType(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<ParticleEffect3D>, std::shared_ptr<ParticleEffect3D>, ParticleEffect3D>({
        .name = std::string(kType),
        .extensions = {".particles3d"},
        .options = {graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end()},
        .normalize = [](const core::Json& options) {
            static_cast<void>(graphics::TextureAssetOptions::read(options));
            return options;
        },
        .decode = [&extensions = engine.getService<gltf::Gltf3DPlugin>().getExtensions()](assets::Manager::Request& request) {
            const io::Package& package = *request.package;
            const std::string text(request.bytes.begin(), request.bytes.end());
            const ParticleEffect3D::Reader read = [&package](const std::string& path) { return package.readAsset(path); };
            const ParticleEffect3D::ShapeReader readShapes = [&package, &extensions](const ParticleEffect3D::MeshFile& file, const MeshShape3D::Options& options) { return readShape(package, extensions, file, options); };
            return std::make_shared<ParticleEffect3D>(ParticleEffect3D::parse(text, request.path, read, readShapes));
        },
        .finalize = [this, &manager = engine.getAssets()](std::shared_ptr<ParticleEffect3D> effect, const assets::Manager::Request& request) {
            effect->resolveModules([this](std::string_view name) { return findModule(name); });
            effect->applyAssets({
                .texture = [&](const std::string& path, const core::Json& options) {
                    return manager.load<graphics::Texture>("texture", path, assetOptions({.type = "texture", .path = path, .options = options}, request.options));
                },
                .model = [&](const std::string& path) { return manager.load<graphics3d::Model3D>("model3d", path); },
                .sound = [&](const std::string& path) { return audio::Sound(manager.load<std::shared_ptr<audio::SoundData>>("sound", path)); },
            });
            return effect;
        },
        .dependencies = [](const std::shared_ptr<ParticleEffect3D>& effect, const assets::Manager::Request& request) {
            std::vector<assets::Manager::Dependency> needed;
            for (const ParticleEffect3D::AssetFile& file : effect->getAssetFiles()) {
                needed.push_back({.type = file.type, .path = file.path, .options = assetOptions(file, request.options)});
            }

            return needed;
        },
    }, getLifetime());
    // clang-format on
}

std::shared_ptr<MeshShape3D> Particles3DPlugin::readShape(const io::Package& package, const gltf::GltfExtensions3D& extensions, const ParticleEffect3D::MeshFile& file, const MeshShape3D::Options& options) {
    const std::vector<std::uint8_t> bytes = package.readAsset(file.path);
    const graphics3d::ModelData3D model = graphics3d::ModelData3D::fromGltfWithoutImages(gltf::GltfReader3D::read(package, file.path, bytes, {}, extensions.getSet()));
    if (file.mesh >= model.meshes.size()) {
        throw std::invalid_argument(std::format("The model \"{}\" has no mesh {}, because its meshes number {} and count from 0.", file.path, file.mesh, model.meshes.size()));
    }

    const graphics3d::ModelData3D::Mesh& mesh = model.meshes[file.mesh];
    return std::make_shared<MeshShape3D>(mesh.data, options, mesh.skinWeights ? &*mesh.skinWeights : nullptr);
}

core::Json Particles3DPlugin::assetOptions(const ParticleEffect3D::AssetFile& file, const core::Json& loadOptions) {
    core::Json options = file.options;
    if (file.type == "texture") {
        options.update(loadOptions);
    }

    return options;
}

EmitterConfig3D::Module Particles3DPlugin::findModule(std::string_view name) const {
    const auto entry = modules->resolve(name);
    return {.name = std::string(name), .client = entry.client, .lifetime = entry.lifetime};
}

void Particles3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

// A frame whose emitters wait for their programs shows them without what they will draw.
void Particles3DPlugin::endFrame(core::Engine& engine, const core::Plugin::StageContext& stage) {
    if (stage.drawing && kit->getGpuSimulation()->takeWaiting()) {
        engine.getFrames().markIncomplete();
    }
}

Particles3DPlugin::Support Particles3DPlugin::getSupport() const {
    const GpuSimulation3D& simulation = *requireKit()->getGpuSimulation();
    Support support{.maxParticles = simulation.getMaxParticles()};
    if (const std::optional<std::string>& refusal = simulation.getRefusal()) {
        support.state = graphics3d::ViewEffect3D::Support::State::Fallback;
        support.reason = std::format("The particles that ask for the GPU simulate on the CPU, since {}.", *refusal);
    }

    return support;
}

bool Particles3DPlugin::isMoving() const {
    return emitters.any([](const ParticleEmitter3D& emitter) { return emitter.isAlive(); }) || systems.any([](const ParticleSystem3D& system) { return system.isAlive(); }) || trails.any([](const Trail3D& trail) { return trail.isAlive(); }) || fluids.any([](const Fluid3D& fluid) { return fluid.getCount() > 0; }) || cloths.any([](const Cloth3D&) { return true; });
}

std::shared_ptr<ParticleEmitter3D> Particles3DPlugin::makeEmitter(EmitterConfig3D config, std::uint64_t seed) {
    auto emitter = std::make_shared<ParticleEmitter3D>(std::move(config), seed, requireKit());
    emitters.add(emitter);
    return emitter;
}

std::shared_ptr<ParticleSystem3D> Particles3DPlugin::makeSystem(const ParticleEffect3D& effect, std::uint64_t seed) {
    auto system = std::make_shared<ParticleSystem3D>(effect, seed, requireKit());
    systems.add(system);
    return system;
}

std::shared_ptr<Trail3D> Particles3DPlugin::makeTrail(Trail3D::Options options) {
    auto trail = std::make_shared<Trail3D>(std::move(options), requireKit());
    trails.add(trail);
    return trail;
}

std::shared_ptr<Fluid3D> Particles3DPlugin::makeFluid(const Fluid3D::Options& options) {
    const std::shared_ptr<ParticleKit3D>& running = requireKit();
    auto fluid = std::make_shared<Fluid3D>(options, *jobs, running);
    fluids.add(fluid);
    return fluid;
}

std::shared_ptr<Cloth3D> Particles3DPlugin::makeCloth(const graphics3d::MeshData3D& data, const Cloth3D::Options& options) {
    const std::shared_ptr<ParticleKit3D>& running = requireKit();
    auto cloth = std::make_shared<Cloth3D>(data, options, *jobs, running);
    cloths.add(cloth);
    return cloth;
}

void Particles3DPlugin::setEffect(const nodes::Component& component, std::shared_ptr<const ParticleEffect3D> effect) const {
    requireType(component);
    ParticlesComponent3D::setEffect(component, std::move(effect));
}

void Particles3DPlugin::setEmitter(const nodes::Component& component, const EmitterConfig3D& config) const {
    requireType(component);
    ParticlesComponent3D::setEmitter(component, config);
}

std::shared_ptr<ParticleSystem3D> Particles3DPlugin::getSystem(const nodes::Component& component) const {
    requireType(component);
    return ParticlesComponent3D::getEntry(component).system;
}

std::shared_ptr<ParticleEmitter3D> Particles3DPlugin::getEmitter(const nodes::Component& component) const {
    requireType(component);
    return ParticlesComponent3D::getEntry(component).emitter;
}

void Particles3DPlugin::requireType(const nodes::Component& component) const {
    if (component.getType() != particles) {
        throw std::invalid_argument("This call needs a component of the type \"particles3d\".");
    }
}

const std::shared_ptr<ParticleKit3D>& Particles3DPlugin::requireKit() const {
    if (!kit) {
        throw std::logic_error("The 3D particles do not run yet.");
    }

    return kit;
}

} // namespace haylen::particles3d
