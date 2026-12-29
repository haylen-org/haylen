#include "haylen/2d/particles/Particles2DPlugin.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/particles/Emitters2DService.hpp"
#include "2d/particles/ParticlesComponent2D.hpp"
#include "haylen/2d/particles/Emitters2DClient.hpp"
#include "haylen/2d/particles/ImageShape2D.hpp"
#include "haylen/2d/particles/Modules2DClient.hpp"
#include "haylen/2d/particles/ParticleEffect2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::particles2d {

Particles2DPlugin::Particles2DPlugin() : modules(std::make_unique<core::NamedRegistry<Modules2DProvider, Module2DClient>>("particle module", "weather.wind", Modules2DClient::kName)), emittersService(std::make_unique<Emitters2DService>(*this)) {}

Particles2DPlugin::~Particles2DPlugin() = default;

void Particles2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.particles2d");
    definition.setName("2D particles");
    definition.provide(*this);
    definition.provide(Modules2DClient::kName, modules->getObject());
    definition.provide(Emitters2DClient::kName, emittersService->getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(graphics::ImageDecoders::kService, imageDecodersObject);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Particles2DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Particles2DPlugin::endFrame>(core::Stages::kEndFrame);
}

// The texture options a caller passes stay as given, so they win over the options of the effect file only where they name a key.
core::Json Particles2DPlugin::normalizeEffectOptions(const core::Json& options) {
    static_cast<void>(graphics::TextureAssetOptions::read(options));
    return options;
}

// The options of the texture of an image of an effect: those the file gives, with the options of the load on top.
core::Json Particles2DPlugin::textureOptions(const core::Json& fileOptions, const core::Json& loadOptions) {
    core::Json options = fileOptions;
    options.update(loadOptions);
    return options;
}

// Image shapes read `source` as `[x, y, width, height]` and `alphaThreshold` as a number.
ImageShape2D::Options Particles2DPlugin::shapeOptionsFromJson(const core::Json& options) {
    ImageShape2D::Options result;
    if (options.contains("source")) {
        const core::Json& source = options.at("source");
        if (!source.is_array() || source.size() != 4) {
            throw std::invalid_argument("The source of an image shape needs four numbers: x, y, width and height.");
        }

        result.source = {core::JsonNumber::toFloat(source[0]), core::JsonNumber::toFloat(source[1]), core::JsonNumber::toFloat(source[2]), core::JsonNumber::toFloat(source[3])};
    }

    if (options.contains("alphaThreshold")) {
        result.alphaThreshold = core::JsonNumber::toFloat(options.at("alphaThreshold"));
    }

    return result;
}

void Particles2DPlugin::start(core::Engine& engine) {
    modules->start(core::LifetimesClient(lifetimesObject));
    const graphics::ImageDecoders& decoders = engine.getService<graphics::ImageDecoders>();
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<ParticleEffect2D>, std::shared_ptr<ParticleEffect2D>, ParticleEffect2D>({
        .name = "particles2d",
        .extensions = {".particles2d"},
        .options = {graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end()},
        .normalize = [](const core::Json& options) { return normalizeEffectOptions(options); },
        .decode = [&decoders](assets::Manager::Request& request) {
            const io::Package& package = *request.package;
            const std::string text(request.bytes.begin(), request.bytes.end());
            return std::make_shared<ParticleEffect2D>(ParticleEffect2D::parse(text, request.path, [&package](const std::string& path) {
                return package.readAsset(path);
            }, decoders));
        },
        .finalize = [this, &manager = engine.getAssets()](std::shared_ptr<ParticleEffect2D> effect, const assets::Manager::Request& request) {
            effect->resolveModules([this](std::string_view name) { return findModule(name); });
            effect->applyTextures([&](const std::string& path, const core::Json& fileOptions) {
                return manager.load<graphics::Texture>("texture", path, textureOptions(fileOptions, request.options));
            });
            return effect;
        },
        .dependencies = [](const std::shared_ptr<ParticleEffect2D>& effect, const assets::Manager::Request& request) {
            std::vector<assets::Manager::Dependency> needed;
            for (const ParticleEffect2D::TextureFile& file : effect->getTextureFiles()) {
                needed.push_back({.type = "texture", .path = file.path, .options = textureOptions(file.options, request.options)});
            }

            return needed;
        },
    }, getLifetime());
    engine.getAssets().addType<std::shared_ptr<ImageShape2D>, std::shared_ptr<ImageShape2D>, ImageShape2D>({
        .name = "imageShape2d",
        .options = {"source", "alphaThreshold"},
        .normalize = [](const core::Json& options) {
            static_cast<void>(shapeOptionsFromJson(options));
            return options;
        },
        .decode = [&decoders](assets::Manager::Request& request) {
            return std::make_shared<ImageShape2D>(decoders.decode(request.bytes, graphics::Image::kMaxSide, request.path), shapeOptionsFromJson(request.options));
        },
        .finalize = [](std::shared_ptr<ImageShape2D> shape, const assets::Manager::Request&) { return shape; },
    }, getLifetime());
    // clang-format on

    gpuSimulation = std::make_shared<GpuSimulation2D>(engine.getGraphics(), engine.getFrameComposer());
    particles = std::make_shared<ParticlesComponent2D>(engine.getTypes(), engine.getAssets(), engine.getJobs(), gpuSimulation);

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types.
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(particles);
    }

    emittersService->start(engine, particles);
    engine.getAssets().addKind<std::shared_ptr<ParticleEffect2D>, ParticleEffect2D>("particles2d", engine.getTypes(), [](ParticleEffect2D& effect, const assets::Manager::Request&) { return effect.shared_from_this(); });
}

void Particles2DPlugin::stop(core::Engine&) {
    emitters.clear();
    systems.clear();
    trails.clear();
    modules->stop();
}

// A frame whose emitters wait for their programs shows them without what they will draw.
void Particles2DPlugin::endFrame(core::Engine& engine, const core::Plugin::StageContext& stage) {
    if (stage.drawing && gpuSimulation->takeWaiting()) {
        engine.getFrames().markIncomplete();
    }
}

EmitterConfig2D::Module Particles2DPlugin::findModule(std::string_view name) const {
    const auto entry = modules->resolve(name);
    return {.name = std::string(name), .client = entry.client, .lifetime = entry.lifetime};
}

void Particles2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Particles2DPlugin::isMoving() const {
    return emitters.any([](const ParticleEmitter2D& emitter) { return emitter.isAlive(); }) || systems.any([](const ParticleSystem2D& system) { return system.isAlive(); }) || trails.any([](const Trail2D& trail) { return trail.isAlive(); });
}

void Particles2DPlugin::track(const std::shared_ptr<ParticleEmitter2D>& emitter) {
    emitters.add(emitter);
}

void Particles2DPlugin::track(const std::shared_ptr<ParticleSystem2D>& system) {
    systems.add(system);
}

void Particles2DPlugin::track(const std::shared_ptr<Trail2D>& trail) {
    trails.add(trail);
}

void Particles2DPlugin::setEffect(const nodes::Component& component, std::shared_ptr<const ParticleEffect2D> effect) const {
    requireType(component);
    ParticlesComponent2D::setEffect(component, std::move(effect));
}

void Particles2DPlugin::setEmitter(const nodes::Component& component, const EmitterConfig2D& config) const {
    requireType(component);
    ParticlesComponent2D::setEmitter(component, config);
}

std::shared_ptr<ParticleSystem2D> Particles2DPlugin::getSystem(const nodes::Component& component) const {
    requireType(component);
    return ParticlesComponent2D::getEntry(component).system;
}

std::shared_ptr<ParticleEmitter2D> Particles2DPlugin::getEmitter(const nodes::Component& component) const {
    requireType(component);
    return ParticlesComponent2D::getEntry(component).emitter;
}

void Particles2DPlugin::requireType(const nodes::Component& component) const {
    if (component.getType() != particles) {
        throw std::invalid_argument("This call needs a component of the type \"particles2d\".");
    }
}

} // namespace haylen::particles2d
