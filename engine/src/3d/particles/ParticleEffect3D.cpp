#include "haylen/3d/particles/ParticleEffect3D.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/SimilarName.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/io/Path.hpp"
#include "particles/ModuleOptions.hpp"

namespace haylen::particles3d {

void ParticleEffect3D::describe(core::TypeBuilder<ParticleEffect3D>& type) {
    type.name("ParticleEffect3D");
}

EmitterConfig3D::CountRange ParticleEffect3D::readCountRange(const core::JsonReader& value) {
    const auto [least, most] = value.readCountRange();
    return {least, most};
}

void ParticleEffect3D::readTurbulence(const core::JsonReader& value, EmitterConfig3D::Turbulence& turbulence) {
    value.requireObject({"strength", "frequency", "speed"});
    value.readInto("strength", turbulence.strength);
    value.readInto("frequency", turbulence.frequency);
    value.readInto("speed", turbulence.speed);
}

std::vector<math::Color> ParticleEffect3D::readColors(const core::JsonReader& value) {
    return value.readList<math::Color>([](const core::JsonReader& item) { return item.readColor(); });
}

math::Rect2D ParticleEffect3D::readRect(const core::JsonReader& value) {
    if (!value.isList() || value.size() != 4) {
        value.fail("a list of the x, the y, the width and the height of a rectangle");
    }

    return {value.item(0).readFloat(), value.item(1).readFloat(), value.item(2).readFloat(), value.item(3).readFloat()};
}

math::Box3D ParticleEffect3D::readBox(const core::JsonReader& value) {
    value.requireObject({"min", "max"});
    return {.min = value.at("min").readVec3(), .max = value.at("max").readVec3()};
}

std::string ParticleEffect3D::joinPath(std::string_view path, const core::JsonReader& value) {
    return io::Path::join(io::Path::folder(path), value.readText());
}

std::span<const std::string_view> ParticleEffect3D::getEmitterKeys() noexcept {
    static constexpr std::array<std::string_view, 71> kKeys{
        "texture", "filter", "wrap", "frames", "frameGrid", "frameMode", "frameRate", "rate", "rateOverDistance", "bursts", "delay", "cycle", "duration", "prewarm", "maxParticles", "simulation", "lifetime", "speed", "speedCurve", "direction", "directionMode", "spread", "inheritVelocity", "gravity", "radialAcceleration", "tangentialAcceleration", "damping", "turbulence", "attractors", "collision", "bounds", "boundsMode", "startSize", "endSize", "endSizeScale", "sizeCurve", "aspect", "stretch", "rotation", "rotationStep", "spin", "spinCurve", "rotationAxis", "colors", "colorTimes", "colorBlend", "tints", "tintMode", "shape", "shapeSize", "shapeRotation", "shapeThickness", "shapeSurface", "shapeMesh", "localSpace", "particleOrder", "subEmitters", "modules", "observers", "trail", "light", "particleLights", "facing", "mesh", "blend", "lit", "softDistance", "renderOrder", "layers", "castsShadows", "receivesShadows",
    };
    return kKeys;
}

ParticleEffect3D ParticleEffect3D::parse(std::string_view text, std::string_view path, const Reader& read, const ShapeReader& readShape) {
    Context context{.read = read, .readShape = readShape, .reading = {std::string(path)}};
    ParticleEffect3D effect;

    const core::Json document = core::JsonReader::parse(text, path);
    const core::JsonReader file(document, path);
    file.requireObject();
    if (!file.find("emitters")) {
        readEmitter(file, path, {}, effect.config, effect.files, context);
        return effect;
    }

    file.requireObject({"emitters"});
    const core::JsonReader emitters = file.at("emitters").requireList();
    if (emitters.size() == 0) {
        emitters.fail("a list of at least one emitter");
    }

    effect.parts = emitters.readList<Part>([path, &context](const core::JsonReader& entry) { return readPart(entry, path, context); });
    return effect;
}

// A part is another effect file with its overrides, or the emitter options themselves, next to the keys that place it in the system.
ParticleEffect3D::Part ParticleEffect3D::readPart(const core::JsonReader& entry, std::string_view path, Context& context) {
    entry.requireObject();
    Part part;
    entry.readInto("name", part.name);
    entry.readInto("offset", part.offset);
    entry.readInto("scale", part.scale);
    if (entry.find("effect")) {
        entry.requireObject(kPartFields);
        readReference(entry, path, part.config, part.files, context);
        part.config.delay += entry.readFloat("delay", 0.0F);
        return part;
    }

    readEmitter(entry, path, kPlaceFields, part.config, part.files, context);
    return part;
}

void ParticleEffect3D::readReference(const core::JsonReader& entry, std::string_view path, EmitterConfig3D& config, Files& files, Context& context) {
    const std::string target = joinPath(path, entry.at("effect"));
    if (std::ranges::find(context.reading, target) != context.reading.end()) {
        throw std::invalid_argument(std::format("The particle effect \"{}\" refers to itself through \"{}\".", path, target));
    }

    if (context.reading.size() > kMaxNesting) {
        throw std::invalid_argument(std::format("The particle effect \"{}\" nests effects inside effects more than {} levels deep.", path, kMaxNesting));
    }

    if (++context.joined > kMaxEffects) {
        throw std::invalid_argument(std::format("The particle effect \"{}\" joins more than {} other effects. Name fewer effects in its emitters, sub-emitters and observers.", context.reading.front(), kMaxEffects));
    }

    const std::vector<std::uint8_t> bytes = context.read(target);
    const core::Json document = core::JsonReader::parse(std::string(bytes.begin(), bytes.end()), target);
    const core::JsonReader file(document, target);
    if (file.requireObject().find("emitters")) {
        throw std::invalid_argument(std::format("The particle effect \"{}\" refers to the composite effect \"{}\", where it needs an effect of one emitter.", path, target));
    }

    context.reading.push_back(target);
    readEmitter(file, target, {}, config, files, context);
    if (const std::optional<core::JsonReader> overrides = entry.find("overrides")) {
        readEmitter(*overrides, path, {}, config, files, context);
    }

    context.reading.pop_back();
}

// Reads every emitter key of the object onto the configuration, which keeps the values of the keys the object leaves out, so overrides apply on top of an effect.
void ParticleEffect3D::readEmitter(const core::JsonReader& options, std::string_view path, std::span<const std::string_view> ignored, EmitterConfig3D& config, Files& files, Context& context) {
    options.requireObject();
    for (const auto& [key, value] : options.getValue().items()) {
        const bool known = std::ranges::find(getEmitterKeys(), key) != getEmitterKeys().end() || std::ranges::find(ignored, key) != ignored.end();
        if (!known) {
            options.failUnknownKey(key, core::SimilarName(key, getEmitterKeys()));
        }
    }

    readEmission(options, config);
    readMotion(options, config);
    readCollision(options, config);
    readLook(options, config);
    readLights(options, config);
    readSurface(options, path, config, files);
    readTrail(options, path, config, files);
    readShape(options, path, config, context);
    readChildren(options, path, config, files, context);
}

void ParticleEffect3D::readEmission(const core::JsonReader& options, EmitterConfig3D& config) {
    options.readInto("rate", config.rate);
    options.readInto("rateOverDistance", config.rateOverDistance);
    options.readInto("delay", config.delay);
    options.readInto("cycle", config.cycle);
    options.readInto("duration", config.duration);
    options.readInto("prewarm", config.prewarm);
    options.readInto("maxParticles", config.maxParticles);
    options.readInto("simulation", config.simulation);
    options.readInto("lifetime", config.lifetime);
    options.readInto("localSpace", config.localSpace);
    options.readInto("particleOrder", config.particleOrder);
    if (const std::optional<core::JsonReader> modules = options.find("modules")) {
        config.modules = modules->readList<EmitterConfig3D::Module>(&particles::ModuleOptions::read<EmitterConfig3D::Module>);
    }

    const std::optional<core::JsonReader> bursts = options.find("bursts");
    if (!bursts) {
        return;
    }

    // clang-format off
    config.bursts = bursts->readList<EmitterConfig3D::Burst>([](const core::JsonReader& burst) {
        burst.requireObject({"time", "count", "cycles", "interval", "probability"});
        EmitterConfig3D::Burst planned{.count = readCountRange(burst.at("count"))};
        burst.readInto("time", planned.time);
        burst.readInto("cycles", planned.cycles);
        burst.readInto("interval", planned.interval);
        burst.readInto("probability", planned.probability);
        return planned;
    });
    // clang-format on
}

void ParticleEffect3D::readMotion(const core::JsonReader& options, EmitterConfig3D& config) {
    options.readInto("speed", config.speed);
    options.readInto("speedCurve", config.speedCurve);
    options.readInto("direction", config.direction);
    options.readInto("directionMode", config.directionMode);
    options.readInto("spread", config.spread);
    options.readInto("inheritVelocity", config.inheritVelocity);
    options.readInto("gravity", config.gravity);
    options.readInto("radialAcceleration", config.radialAcceleration);
    options.readInto("tangentialAcceleration", config.tangentialAcceleration);
    options.readInto("damping", config.damping);
    options.readInto("boundsMode", config.boundsMode);
    if (const std::optional<core::JsonReader> bounds = options.find("bounds")) {
        config.bounds = readBox(*bounds);
    }

    if (const std::optional<core::JsonReader> turbulence = options.find("turbulence")) {
        readTurbulence(*turbulence, config.turbulence);
    }

    const std::optional<core::JsonReader> attractors = options.find("attractors");
    if (!attractors) {
        return;
    }

    // clang-format off
    config.attractors = attractors->readList<EmitterConfig3D::Attractor>([](const core::JsonReader& attractor) {
        attractor.requireObject({"position", "strength", "radius", "killRadius", "space"});
        EmitterConfig3D::Attractor made;
        attractor.readInto("position", made.position);
        attractor.readInto("strength", made.strength);
        attractor.readInto("radius", made.radius);
        attractor.readInto("killRadius", made.killRadius);
        attractor.readInto("space", made.space);
        return made;
    });
    // clang-format on
}

void ParticleEffect3D::readCollision(const core::JsonReader& options, EmitterConfig3D& config) {
    const std::optional<core::JsonReader> collision = options.find("collision");
    if (!collision) {
        return;
    }

    collision->requireObject({"type", "y", "area", "bounce", "friction", "result", "lifeLoss", "sizeScale", "thickness"});
    EmitterConfig3D::Collision& made = config.collision;
    collision->readInto("type", made.type);
    collision->readInto("y", made.y);
    collision->readInto("bounce", made.bounce);
    collision->readInto("friction", made.friction);
    collision->readInto("result", made.result);
    collision->readInto("lifeLoss", made.lifeLoss);
    collision->readInto("sizeScale", made.sizeScale);
    collision->readInto("thickness", made.thickness);
    if (const std::optional<core::JsonReader> area = collision->find("area")) {
        made.area = readBox(*area);
    }
}

void ParticleEffect3D::readLook(const core::JsonReader& options, EmitterConfig3D& config) {
    options.readInto("frameMode", config.frameMode);
    options.readInto("frameRate", config.frameRate);
    options.readInto("startSize", config.startSize);
    options.readInto("endSize", config.endSize);
    options.readInto("endSizeScale", config.endSizeScale);
    options.readInto("sizeCurve", config.sizeCurve);
    options.readInto("aspect", config.aspect);
    options.readInto("stretch", config.stretch);
    options.readInto("rotation", config.rotation);
    options.readInto("rotationStep", config.rotationStep);
    options.readInto("spin", config.spin);
    options.readInto("spinCurve", config.spinCurve);
    options.readInto("rotationAxis", config.rotationAxis);
    options.readInto("colorBlend", config.colorBlend);
    options.readInto("tintMode", config.tintMode);
    if (const std::optional<core::JsonReader> frames = options.find("frames")) {
        config.frames = frames->readList<math::Rect2D>([](const core::JsonReader& frame) { return readRect(frame); });
    }

    if (const std::optional<core::JsonReader> grid = options.find("frameGrid")) {
        grid->requireObject({"columns", "rows", "count"});
        config.frameGrid = {.columns = grid->readWhole("columns", 1), .rows = grid->readWhole("rows", 1), .count = grid->readWhole("count", 0)};
    }

    if (const std::optional<core::JsonReader> colors = options.find("colors")) {
        config.colors = readColors(*colors);
    }

    if (const std::optional<core::JsonReader> times = options.find("colorTimes")) {
        config.colorTimes = times->readList<float>([](const core::JsonReader& time) { return time.readFloat(); });
    }

    if (const std::optional<core::JsonReader> tints = options.find("tints")) {
        config.tints = readColors(*tints);
    }
}

void ParticleEffect3D::readLights(const core::JsonReader& options, EmitterConfig3D& config) {
    if (const std::optional<core::JsonReader> light = options.find("light")) {
        light->requireObject({"offset", "radius", "color", "intensity", "flicker", "fade"});
        EmitterConfig3D::Light made = config.light.value_or(EmitterConfig3D::Light{});
        light->readInto("offset", made.offset);
        light->readInto("radius", made.radius);
        light->readInto("color", made.color);
        light->readInto("intensity", made.intensity);
        light->readInto("fade", made.fade);
        if (const std::optional<core::JsonReader> flicker = light->find("flicker")) {
            flicker->requireObject({"speed", "amount"});
            flicker->readInto("speed", made.flicker.speed);
            flicker->readInto("amount", made.flicker.amount);
        }

        config.light = made;
    }

    if (const std::optional<core::JsonReader> lights = options.find("particleLights")) {
        lights->requireObject({"radius", "intensity", "max"});
        EmitterConfig3D::ParticleLights made = config.particleLights.value_or(EmitterConfig3D::ParticleLights{});
        lights->readInto("radius", made.radius);
        lights->readInto("intensity", made.intensity);
        lights->readInto("max", made.max);
        config.particleLights = made;
    }
}

void ParticleEffect3D::readSurface(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Files& files) {
    options.readInto("facing", config.facing);
    options.readInto("blend", config.blend);
    options.readInto("lit", config.lit);
    options.readInto("softDistance", config.softDistance);
    options.readInto("renderOrder", config.renderOrder);
    options.readInto("layers", config.layers);
    options.readInto("castsShadows", config.castsShadows);
    options.readInto("receivesShadows", config.receivesShadows);
    if (const std::optional<core::JsonReader> texture = options.find("texture")) {
        files.texture = joinPath(path, *texture);
    }

    if (const std::optional<core::JsonReader> filter = options.find("filter")) {
        files.textureOptions["filter"] = core::EnumNames<graphics::Texture::Filter>::name(filter->readName<graphics::Texture::Filter>());
    }

    if (const std::optional<core::JsonReader> wrap = options.find("wrap")) {
        files.textureOptions["wrap"] = core::EnumNames<graphics::Texture::Wrap>::name(wrap->readName<graphics::Texture::Wrap>());
    }

    const std::optional<core::JsonReader> mesh = options.find("mesh");
    if (!mesh) {
        return;
    }

    if (mesh->isObject()) {
        mesh->requireObject({"path", "mesh"});
        files.mesh = {.path = joinPath(path, mesh->at("path")), .mesh = mesh->readWhole<std::size_t>("mesh", 0)};
    } else {
        files.mesh = {.path = joinPath(path, *mesh)};
    }
}

void ParticleEffect3D::readTrail(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Files& files) {
    const std::optional<core::JsonReader> trail = options.find("trail");
    if (!trail) {
        return;
    }

    trail->requireObject({"length", "lifetime", "widthStart", "widthEnd", "colors", "texture"});
    trail->readInto("length", config.trail.length);
    trail->readInto("lifetime", config.trail.lifetime);
    trail->readInto("widthStart", config.trail.widthStart);
    trail->readInto("widthEnd", config.trail.widthEnd);
    if (const std::optional<core::JsonReader> colors = trail->find("colors")) {
        config.trail.colors = readColors(*colors);
    }

    if (const std::optional<core::JsonReader> texture = trail->find("texture")) {
        files.trailTexture = joinPath(path, *texture);
    }
}

void ParticleEffect3D::readShape(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Context& context) {
    options.readInto("shape", config.shape);
    options.readInto("shapeSize", config.shapeSize);
    options.readInto("shapeRotation", config.shapeRotation);
    options.readInto("shapeThickness", config.shapeThickness);
    options.readInto("shapeSurface", config.shapeSurface);
    const std::optional<core::JsonReader> shape = options.find("shapeMesh");
    if (!shape) {
        return;
    }

    MeshFile file;
    MeshShape3D::Options shapeOptions;
    if (shape->isObject()) {
        shape->requireObject({"path", "mesh", "volumeSegments", "edgeAngle"});
        file.path = joinPath(path, shape->at("path"));
        shape->readInto("mesh", file.mesh);
        shape->readInto("volumeSegments", shapeOptions.volumeSegments);
        shape->readInto("edgeAngle", shapeOptions.edgeAngle);
    } else {
        file.path = joinPath(path, *shape);
    }

    config.shapeMesh = context.readShape(file, shapeOptions);
}

void ParticleEffect3D::readChildren(const core::JsonReader& options, std::string_view path, EmitterConfig3D& config, Files& files, Context& context) {
    if (const std::optional<core::JsonReader> subs = options.find("subEmitters")) {
        files.subEmitters.clear();
        // clang-format off
        config.subEmitters = subs->readList<EmitterConfig3D::SubEmitter>([path, &files, &context](const core::JsonReader& entry) {
            return readSubEmitter(entry, path, files.subEmitters.emplace_back(), context);
        });
        // clang-format on
    }

    if (const std::optional<core::JsonReader> observers = options.find("observers")) {
        files.observers.clear();
        // clang-format off
        config.observers = observers->readList<EmitterConfig3D::Observer>([path, &files, &context](const core::JsonReader& entry) {
            return readObserver(entry, path, files.observers.emplace_back(), context);
        });
        // clang-format on
    }
}

EmitterConfig3D::SubEmitter ParticleEffect3D::readSubEmitter(const core::JsonReader& entry, std::string_view path, Files& files, Context& context) {
    entry.requireObject({"effect", "trigger", "count", "rate", "probability", "inheritVelocity", "inheritColor", "overrides"});
    EmitterConfig3D::SubEmitter sub{.config = std::make_shared<EmitterConfig3D>()};
    readReference(entry, path, *sub.config, files, context);
    entry.readInto("trigger", sub.trigger);
    entry.readInto("rate", sub.rate);
    entry.readInto("probability", sub.probability);
    entry.readInto("inheritVelocity", sub.inheritVelocity);
    entry.readInto("inheritColor", sub.inheritColor);
    if (const std::optional<core::JsonReader> count = entry.find("count")) {
        sub.count = readCountRange(*count);
    }

    return sub;
}

EmitterConfig3D::Observer::Change ParticleEffect3D::readChange(const core::JsonReader& entry) {
    entry.requireObject({"rate", "gravity", "damping", "turbulence", "emitting"});
    EmitterConfig3D::Observer::Change change;
    entry.readInto("rate", change.rate);
    entry.readInto("gravity", change.gravity);
    entry.readInto("damping", change.damping);
    entry.readInto("emitting", change.emitting);
    if (const std::optional<core::JsonReader> turbulence = entry.find("turbulence")) {
        readTurbulence(*turbulence, change.turbulence.emplace(EmitterConfig3D::Turbulence{}));
    }

    return change;
}

// Every observer takes its name, its condition and its bound, and each action the keys of what it does alone, so a key that would do nothing is a mistake.
EmitterConfig3D::Observer ParticleEffect3D::readObserver(const core::JsonReader& entry, std::string_view path, Files& files, Context& context) {
    using Action = EmitterConfig3D::Observer::Action;
    entry.requireObject();
    EmitterConfig3D::Observer observer;
    observer.condition = entry.at("condition").readName<EmitterConfig3D::Observer::Condition>();
    observer.action = entry.at("action").readName<Action>();
    entry.readInto("name", observer.name);
    entry.readInto("above", observer.above);
    entry.readInto("below", observer.below);
    switch (observer.action) {
    case Action::Emit:
        entry.requireObject({"name", "condition", "above", "below", "action", "effect", "count", "inheritVelocity", "inheritColor", "overrides"});
        observer.emission.config = std::make_shared<EmitterConfig3D>();
        readReference(entry, path, *observer.emission.config, files, context);
        entry.readInto("inheritVelocity", observer.emission.inheritVelocity);
        entry.readInto("inheritColor", observer.emission.inheritColor);
        if (const std::optional<core::JsonReader> count = entry.find("count")) {
            observer.emission.count = readCountRange(*count);
        }

        break;
    case Action::Change:
        entry.requireObject({"name", "condition", "above", "below", "action", "change"});
        observer.change = readChange(entry.at("change"));
        break;
    case Action::Sound:
        entry.requireObject({"name", "condition", "above", "below", "action", "sound", "bus", "volume", "pitch", "pitchVariation", "voices"});
        files.sound = joinPath(path, entry.at("sound"));
        entry.readInto("bus", observer.sound.bus);
        entry.readInto("volume", observer.sound.volume);
        entry.readInto("pitch", observer.sound.pitch);
        entry.readInto("pitchVariation", observer.sound.pitchVariation);
        entry.readInto("voices", observer.sound.voices);
        break;
    case Action::Event:
        entry.requireObject({"name", "condition", "above", "below", "action"});
        break;
    }

    return observer;
}

void ParticleEffect3D::applyAssets(EmitterConfig3D& config, const Files& files, const Loader& loader) {
    if (!files.texture.empty()) {
        config.texture = loader.texture(files.texture, files.textureOptions);
    }

    if (!files.trailTexture.empty()) {
        config.trail.texture = loader.texture(files.trailTexture, files.textureOptions);
    }

    if (!files.mesh.path.empty()) {
        const graphics3d::Model3D model = loader.model(files.mesh.path);
        const std::size_t mesh = files.mesh.mesh;
        if (mesh >= model.getMeshes().size() || !model.getMeshes()[mesh].isValid()) {
            throw std::invalid_argument(std::format("The model \"{}\" of a particle effect has no mesh of triangles at the place {}, counted from 0.", files.mesh.path, mesh));
        }

        const std::span<const graphics3d::Material3D> materials = model.getMeshMaterials(mesh);
        config.mesh = model.getMeshes()[mesh];
        config.materials.assign(materials.begin(), materials.end());
    }

    for (std::size_t index = 0; index < files.subEmitters.size(); ++index) {
        applyAssets(*config.subEmitters[index].config, files.subEmitters[index], loader);
    }

    for (std::size_t index = 0; index < files.observers.size(); ++index) {
        EmitterConfig3D::Observer& observer = config.observers[index];
        const Files& named = files.observers[index];
        if (!named.sound.empty()) {
            observer.sound.sound = loader.sound(named.sound);
        } else if (observer.emission.config) {
            applyAssets(*observer.emission.config, named, loader);
        }
    }
}

void ParticleEffect3D::applyAssets(const Loader& loader) {
    applyAssets(config, files, loader);
    for (Part& part : parts) {
        applyAssets(part.config, part.files, loader);
    }
}

void ParticleEffect3D::resolveModules(EmitterConfig3D& config, const ModuleFinder& find) {
    for (EmitterConfig3D::Module& module : config.modules) {
        std::vector<particles::ModuleOption> options = std::move(module.options);
        module = find(module.name);
        module.options = std::move(options);
    }

    for (const EmitterConfig3D::SubEmitter& sub : config.subEmitters) {
        resolveModules(*sub.config, find);
    }

    for (const EmitterConfig3D::Observer& observer : config.observers) {
        if (observer.emission.config) {
            resolveModules(*observer.emission.config, find);
        }
    }
}

void ParticleEffect3D::resolveModules(const ModuleFinder& find) {
    resolveModules(config, find);
    for (Part& part : parts) {
        resolveModules(part.config, find);
    }
}

void ParticleEffect3D::collectFiles(const Files& files, std::vector<AssetFile>& found) {
    const std::array<AssetFile, 4> named{{
        {.type = "texture", .path = files.texture, .options = files.textureOptions},
        {.type = "texture", .path = files.trailTexture, .options = files.textureOptions},
        {.type = "model3d", .path = files.mesh.path},
        {.type = "sound", .path = files.sound},
    }};
    for (const AssetFile& file : named) {
        if (!file.path.empty() && std::ranges::find(found, file) == found.end()) {
            found.push_back(file);
        }
    }

    for (const Files& sub : files.subEmitters) {
        collectFiles(sub, found);
    }

    for (const Files& observer : files.observers) {
        collectFiles(observer, found);
    }
}

std::vector<ParticleEffect3D::AssetFile> ParticleEffect3D::getAssetFiles() const {
    std::vector<AssetFile> found;
    collectFiles(files, found);
    for (const Part& part : parts) {
        collectFiles(part.files, found);
    }

    return found;
}

} // namespace haylen::particles3d
