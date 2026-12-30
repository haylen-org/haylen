#include "haylen/2d/particles/ParticleEffect2D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/2d/particles/ImageShape2D.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/Path.hpp"
#include "particles/ModuleOptions.hpp"

namespace haylen::particles2d {

void ParticleEffect2D::describe(core::TypeBuilder<ParticleEffect2D>& type) {
    type.name("ParticleEffect2D");
}

math::Rect2D ParticleEffect2D::readRect(const core::JsonReader& value) {
    if (!value.isList() || value.size() != 4) {
        value.fail("a list of the x, the y, the width and the height of a rectangle");
    }

    return {value.item(0).readFloat(), value.item(1).readFloat(), value.item(2).readFloat(), value.item(3).readFloat()};
}

EmitterConfig2D::CountRange ParticleEffect2D::readCountRange(const core::JsonReader& value) {
    const auto [least, most] = value.readCountRange();
    return {least, most};
}

std::vector<math::Color> ParticleEffect2D::readColors(const core::JsonReader& value) {
    return value.readList<math::Color>([](const core::JsonReader& item) { return item.readColor(); });
}

std::span<const std::string_view> ParticleEffect2D::getEmitterKeys() noexcept {
    static constexpr std::array<std::string_view, 74> kKeys{
        "texture", "filter", "wrap", "frames", "frameGrid", "frameMode", "frameRate", "rate", "rateOverDistance", "bursts", "delay", "cycle", "duration", "prewarm", "maxParticles", "simulation", "lifetime", "speed", "speedCurve", "direction", "directionMode", "spread", "inheritVelocity", "gravity", "radialAcceleration", "tangentialAcceleration", "damping", "turbulence", "attractors", "collision", "bounds", "boundsMode", "startSize", "endSize", "endSizeScale", "sizeCurve", "aspect", "stretch", "rotation", "rotationStep", "tilt", "alignToVelocity", "spin", "spinCurve", "colors", "colorTimes", "colorBlend", "tints", "tintMode", "shape", "shapeSize", "shapeAngle", "shapeArc", "shapePoints", "shapeThickness", "shapeImage", "colorFromImage", "localSpace", "pixelSnap", "particleOrder", "subEmitters", "modules", "trail", "light", "particleLights", "layer", "depth", "sortOffset", "visibility", "blend", "emission", "unshaded", "lightMask", "distortion",
    };
    return kKeys;
}

ParticleEffect2D ParticleEffect2D::parse(std::string_view text, std::string_view path, const Reader& read, const graphics::ImageDecoders& decoders) {
    Context context{.read = read, .decoders = decoders, .reading = {std::string(path)}};
    ParticleEffect2D effect;

    const core::Json document = core::JsonReader::parse(text, path);
    const core::JsonReader file(document, path);
    file.requireObject();
    if (!file.find("emitters")) {
        readEmitter(file, path, {}, effect.config, effect.files, context);

        if (effect.files.texture.empty()) {
            throw std::invalid_argument("The particle effect \"" + std::string(path) + "\" needs a texture.");
        }

        return effect;
    }

    file.requireObject({"emitters"});
    const core::JsonReader emitters = file.at("emitters").requireList();
    if (emitters.size() == 0) {
        emitters.fail("a list of at least one emitter");
    }

    for (std::size_t index = 0; index < emitters.size(); ++index) {
        effect.parts.push_back(readPart(emitters.item(index), path, context));
    }

    return effect;
}

// A part is another effect file with its overrides, or the emitter options themselves, next to the keys that place it in the system.
ParticleEffect2D::Part ParticleEffect2D::readPart(const core::JsonReader& entry, std::string_view path, Context& context) {
    entry.requireObject();

    Part part;
    part.name = entry.readText("name", "");
    if (const std::optional<core::JsonReader> offset = entry.find("offset")) {
        part.offset = offset->readVec2();
    }

    part.scale = entry.readFloat("scale", part.scale);

    if (entry.find("effect")) {
        entry.requireObject(kPartFields);
        readReference(entry, path, part.config, part.files, context);
    } else {
        readEmitter(entry, path, kPartFields, part.config, part.files, context);

        if (part.files.texture.empty()) {
            throw std::invalid_argument("The emitter \"" + part.name + "\" of the composite particle effect \"" + std::string(path) + "\" needs a texture or an effect file.");
        }
    }

    part.config.delay += entry.readFloat("delay", 0.0F);

    if (const std::optional<core::JsonReader> offset = entry.find("layerOffset")) {
        const std::int64_t layer = std::int64_t{part.config.order.layer} + offset->readWhole<int>();
        if (!std::in_range<int>(layer)) {
            throw std::invalid_argument("The emitter \"" + part.name + "\" of the composite particle effect \"" + std::string(path) + "\" lands on a layer outside -2147483648 to 2147483647.");
        }

        part.config.order.layer = static_cast<int>(layer);
    }

    return part;
}

void ParticleEffect2D::readReference(const core::JsonReader& entry, std::string_view path, EmitterConfig2D& config, Files& files, Context& context) {
    const std::string target = io::Path::join(io::Path::folder(path), entry.at("effect").readText());
    if (std::find(context.reading.begin(), context.reading.end(), target) != context.reading.end()) {
        throw std::invalid_argument("The particle effect \"" + std::string(path) + "\" refers to itself through \"" + target + "\".");
    }

    if (++context.joined > kMaxEffects) {
        throw std::invalid_argument(std::format("The particle effect \"{}\" joins more than {} other effects. Name fewer effects in its sub-emitters and its emitters.", context.reading.front(), kMaxEffects));
    }

    const std::vector<std::uint8_t> bytes = context.read(target);
    const core::Json document = core::JsonReader::parse(std::string(bytes.begin(), bytes.end()), target);
    const core::JsonReader file(document, target);
    if (file.requireObject().find("emitters")) {
        throw std::invalid_argument("The particle effect \"" + std::string(path) + "\" refers to the composite effect \"" + target + "\", where it needs an effect of one emitter.");
    }

    context.reading.push_back(target);
    readEmitter(file, target, {}, config, files, context);

    if (const std::optional<core::JsonReader> overrides = entry.find("overrides")) {
        readEmitter(*overrides, path, {}, config, files, context);
    }

    context.reading.pop_back();

    if (files.texture.empty()) {
        throw std::invalid_argument("The particle effect \"" + target + "\" needs a texture.");
    }
}

EmitterConfig2D::SubEmitter ParticleEffect2D::readSubEmitter(const core::JsonReader& entry, std::string_view path, Files& files, Context& context) {
    entry.requireObject(kSubEmitterFields);

    EmitterConfig2D::SubEmitter sub;
    sub.config = std::make_shared<EmitterConfig2D>();
    readReference(entry, path, *sub.config, files, context);

    if (const std::optional<core::JsonReader> trigger = entry.find("trigger")) {
        sub.trigger = trigger->readName<EmitterConfig2D::SubEmitter::Trigger>();
    }

    if (const std::optional<core::JsonReader> count = entry.find("count")) {
        sub.count = readCountRange(*count);
    }

    sub.rate = entry.readFloat("rate", sub.rate);
    sub.probability = entry.readFloat("probability", sub.probability);
    sub.inheritVelocity = entry.readFloat("inheritVelocity", sub.inheritVelocity);
    sub.inheritColor = entry.readBool("inheritColor", sub.inheritColor);
    return sub;
}

// Reads every emitter key of the object onto the configuration, which keeps the values of the keys the object leaves out, so overrides apply on top of an effect.
void ParticleEffect2D::readEmitter(const core::JsonReader& options, std::string_view path, std::span<const std::string_view> ignored, EmitterConfig2D& config, Files& files, Context& context) {
    options.requireObject();
    for (const auto& [key, value] : options.getValue().items()) {
        if (std::find(ignored.begin(), ignored.end(), key) != ignored.end()) {
            continue;
        }

        if (std::ranges::find(getEmitterKeys(), key) == getEmitterKeys().end()) {
            options.failUnknownKey(key, core::SimilarName(key, getEmitterKeys()));
        }

        readKey(key, options.at(key), path, config, files, context);
    }
}

void ParticleEffect2D::readKey(const std::string& key, const core::JsonReader& value, std::string_view path, EmitterConfig2D& config, Files& files, Context& context) {
    if (key == "texture") {
        files.texture = io::Path::join(io::Path::folder(path), value.readText());
    } else if (key == "filter") {
        files.textureOptions["filter"] = core::EnumNames<graphics::Texture::Filter>::name(value.readName<graphics::Texture::Filter>());
    } else if (key == "wrap") {
        files.textureOptions["wrap"] = core::EnumNames<graphics::Texture::Wrap>::name(value.readName<graphics::Texture::Wrap>());
    } else if (key == "modules") {
        config.modules = value.readList<EmitterConfig2D::Module>(&particles::ModuleOptions::read<EmitterConfig2D::Module>);
    } else if (key == "subEmitters") {
        value.requireList();
        config.subEmitters.clear();
        files.subEmitters.clear();

        for (std::size_t index = 0; index < value.size(); ++index) {
            files.subEmitters.emplace_back();
            config.subEmitters.push_back(readSubEmitter(value.item(index), path, files.subEmitters.back(), context));
        }
    } else if (key == "trail") {
        value.requireObject({"length", "lifetime", "widthStart", "widthEnd", "colors", "texture"});
        if (const std::optional<core::JsonReader> length = value.find("length")) {
            config.trail.length = length->readCount();
        }

        config.trail.lifetime = value.readFloat("lifetime", config.trail.lifetime);
        config.trail.widthStart = value.readFloat("widthStart", config.trail.widthStart);
        config.trail.widthEnd = value.readFloat("widthEnd", config.trail.widthEnd);
        if (const std::optional<core::JsonReader> colors = value.find("colors")) {
            config.trail.colors = readColors(*colors);
        }

        if (const std::optional<core::JsonReader> texture = value.find("texture")) {
            files.trailTexture = io::Path::join(io::Path::folder(path), texture->readText());
        }
    } else if (key.starts_with("shape") || key == "colorFromImage") {
        readShape(key, value, path, config, context);
    } else if (key == "layer" || key == "depth" || key == "sortOffset" || key == "visibility" || key == "blend" || key == "emission" || key == "unshaded" || key == "lightMask" || key == "distortion") {
        readOrder(key, value, config);
    } else {
        readMotion(key, value, config);
    }
}

void ParticleEffect2D::readMotion(const std::string& key, const core::JsonReader& value, EmitterConfig2D& config) {
    if (key == "rate") {
        config.rate = value.readFloat();
    } else if (key == "rateOverDistance") {
        config.rateOverDistance = value.readFloat();
    } else if (key == "bursts") {
        // clang-format off
        config.bursts = value.readList<EmitterConfig2D::Burst>([](const core::JsonReader& burst) {
            burst.requireObject({"time", "count", "cycles", "interval", "probability"});
            EmitterConfig2D::Burst planned;
            planned.time = burst.readFloat("time", 0.0F);
            planned.count = burst.find("count") ? readCountRange(burst.at("count")) : EmitterConfig2D::CountRange{};
            planned.cycles = burst.find("cycles") ? static_cast<int>(std::min<std::size_t>(burst.at("cycles").readCount(), std::numeric_limits<int>::max())) : 1;
            planned.interval = burst.readFloat("interval", 0.0F);
            planned.probability = burst.readFloat("probability", 1.0F);
            return planned;
        });
        // clang-format on
    } else if (key == "delay") {
        config.delay = value.readFloat();
    } else if (key == "cycle") {
        config.cycle = value.readName<EmitterConfig2D::Cycle>();
    } else if (key == "duration") {
        config.duration = value.readFloat();
    } else if (key == "prewarm") {
        config.prewarm = value.readFloat();
    } else if (key == "maxParticles") {
        config.maxParticles = value.readCount();
    } else if (key == "lifetime") {
        config.lifetime = value.readRange();
    } else if (key == "speed") {
        config.speed = value.readRange();
    } else if (key == "speedCurve") {
        config.speedCurve = value.readCurve();
    } else if (key == "direction") {
        config.direction = value.readFloat();
    } else if (key == "directionMode") {
        config.directionMode = value.readName<EmitterConfig2D::DirectionMode>();
    } else if (key == "spread") {
        config.spread = value.readFloat();
    } else if (key == "inheritVelocity") {
        config.inheritVelocity = value.readFloat();
    } else if (key == "gravity") {
        config.gravity = value.readVec2();
    } else if (key == "radialAcceleration") {
        config.radialAcceleration = value.readRange();
    } else if (key == "tangentialAcceleration") {
        config.tangentialAcceleration = value.readRange();
    } else if (key == "damping") {
        config.damping = value.readFloat();
    } else if (key == "turbulence") {
        value.requireObject({"strength", "frequency", "speed"});
        config.turbulence.strength = value.readFloat("strength", config.turbulence.strength);
        config.turbulence.frequency = value.readFloat("frequency", config.turbulence.frequency);
        config.turbulence.speed = value.readFloat("speed", config.turbulence.speed);
    } else if (key == "attractors") {
        // clang-format off
        config.attractors = value.readList<EmitterConfig2D::Attractor>([](const core::JsonReader& attractor) {
            attractor.requireObject({"x", "y", "strength", "radius", "killRadius", "space"});
            EmitterConfig2D::Attractor made;
            made.position = {attractor.readFloat("x", 0.0F), attractor.readFloat("y", 0.0F)};
            made.strength = attractor.readFloat("strength", 0.0F);
            made.radius = attractor.readFloat("radius", 100.0F);
            made.killRadius = attractor.readFloat("killRadius", 0.0F);
            if (const std::optional<core::JsonReader> space = attractor.find("space")) {
                made.space = space->readName<EmitterConfig2D::Attractor::Space>();
            }

            return made;
        });
        // clang-format on
    } else if (key == "collision") {
        value.requireObject({"type", "y", "area", "bounce", "friction", "result", "lifeLoss", "sizeScale"});
        EmitterConfig2D::Collision& made = config.collision;
        if (const std::optional<core::JsonReader> type = value.find("type")) {
            made.type = type->readName<EmitterConfig2D::Collision::Type>();
        }

        if (const std::optional<core::JsonReader> area = value.find("area")) {
            made.area = readRect(*area);
        }

        if (const std::optional<core::JsonReader> result = value.find("result")) {
            made.result = result->readName<EmitterConfig2D::Collision::Result>();
        }

        made.y = value.readFloat("y", made.y);
        made.bounce = value.readFloat("bounce", made.bounce);
        made.friction = value.readFloat("friction", made.friction);
        made.lifeLoss = value.readFloat("lifeLoss", made.lifeLoss);
        made.sizeScale = value.readFloat("sizeScale", made.sizeScale);
    } else if (key == "bounds") {
        config.bounds = readRect(value);
    } else if (key == "boundsMode") {
        config.boundsMode = value.readName<EmitterConfig2D::BoundsMode>();
    } else if (key == "localSpace") {
        config.localSpace = value.readBool();
    } else if (key == "pixelSnap") {
        config.pixelSnap = value.readFloat();
    } else if (key == "particleOrder") {
        config.particleOrder = value.readName<EmitterConfig2D::ParticleOrder>();
    } else if (key == "simulation") {
        config.simulation = value.readName<EmitterConfig2D::Simulation>();
    } else {
        readLook(key, value, config);
    }
}

void ParticleEffect2D::readLook(const std::string& key, const core::JsonReader& value, EmitterConfig2D& config) {
    if (key == "frames") {
        config.frames = value.readList<math::Rect2D>([](const core::JsonReader& frame) { return readRect(frame); });
    } else if (key == "frameGrid") {
        value.requireObject({"columns", "rows", "count"});
        config.frameGrid.columns = value.find("columns") ? static_cast<int>(value.at("columns").readCount()) : 1;
        config.frameGrid.rows = value.find("rows") ? static_cast<int>(value.at("rows").readCount()) : 1;
        config.frameGrid.count = value.find("count") ? static_cast<int>(value.at("count").readCount()) : 0;
    } else if (key == "frameMode") {
        config.frameMode = value.readName<EmitterConfig2D::FrameMode>();
    } else if (key == "frameRate") {
        config.frameRate = value.readFloat();
    } else if (key == "startSize") {
        config.startSize = value.readRange();
    } else if (key == "endSize") {
        config.endSize = value.readRange();
    } else if (key == "endSizeScale") {
        config.endSizeScale = value.readRange();
    } else if (key == "sizeCurve") {
        config.sizeCurve = value.readCurve();
    } else if (key == "aspect") {
        config.aspect = value.readRange();
    } else if (key == "stretch") {
        config.stretch = value.readFloat();
    } else if (key == "rotation") {
        config.rotation = value.readRange();
    } else if (key == "rotationStep") {
        config.rotationStep = value.readFloat();
    } else if (key == "tilt") {
        config.tilt = value.readFloat();
    } else if (key == "alignToVelocity") {
        config.alignToVelocity = value.readBool();
    } else if (key == "spin") {
        config.spin = value.readRange();
    } else if (key == "spinCurve") {
        config.spinCurve = value.readCurve();
    } else if (key == "colors") {
        config.colors = readColors(value);
    } else if (key == "colorTimes") {
        config.colorTimes = value.readList<float>([](const core::JsonReader& time) { return time.readFloat(); });
    } else if (key == "colorBlend") {
        config.colorBlend = value.readName<EmitterConfig2D::ColorBlend>();
    } else if (key == "tints") {
        config.tints = readColors(value);
    } else if (key == "tintMode") {
        config.tintMode = value.readName<EmitterConfig2D::TintMode>();
    } else if (key == "light") {
        value.requireObject({"type", "offset", "radius", "color", "intensity", "flicker", "fade"});
        EmitterConfig2D::Light made = config.light.value_or(EmitterConfig2D::Light{});
        if (const std::optional<core::JsonReader> type = value.find("type")) {
            made.type = type->readName<lighting2d::Light2D::Type>();
        }

        if (const std::optional<core::JsonReader> offset = value.find("offset")) {
            made.offset = offset->readVec2();
        }

        if (const std::optional<core::JsonReader> color = value.find("color")) {
            made.color = color->readColor();
        }

        if (const std::optional<core::JsonReader> flicker = value.find("flicker")) {
            flicker->requireObject({"speed", "amount"});
            made.flicker.speed = flicker->readFloat("speed", made.flicker.speed);
            made.flicker.amount = flicker->readFloat("amount", made.flicker.amount);
        }

        if (const std::optional<core::JsonReader> fade = value.find("fade")) {
            made.fade = fade->readName<EmitterConfig2D::Light::Fade>();
        }

        made.radius = value.readFloat("radius", made.radius);
        made.intensity = value.readFloat("intensity", made.intensity);
        config.light = made;
    } else if (key == "particleLights") {
        value.requireObject({"radius", "intensity", "max"});
        EmitterConfig2D::ParticleLights made = config.particleLights.value_or(EmitterConfig2D::ParticleLights{});
        made.radius = value.readFloat("radius", made.radius);
        made.intensity = value.readFloat("intensity", made.intensity);
        if (const std::optional<core::JsonReader> most = value.find("max")) {
            made.max = most->readCount();
        }

        config.particleLights = made;
    }
}

void ParticleEffect2D::readShape(const std::string& key, const core::JsonReader& value, std::string_view path, EmitterConfig2D& config, Context& context) {
    if (key == "shape") {
        config.shape = value.readName<EmitterConfig2D::Shape>();
    } else if (key == "shapeSize") {
        config.shapeSize = value.readVec2();
    } else if (key == "shapeAngle") {
        config.shapeAngle = value.readFloat();
    } else if (key == "shapeArc") {
        config.shapeArc = value.readRange();
    } else if (key == "shapeThickness") {
        config.shapeThickness = value.readFloat();
    } else if (key == "shapePoints") {
        config.shapePoints = value.readList<math::Vec2>([](const core::JsonReader& point) { return point.readVec2(); });
    } else if (key == "colorFromImage") {
        config.colorFromImage = value.readBool();
    } else {
        // An image shape reads its image once, while the effect loads, from its path alone or from an object with its options.
        ImageShape2D::Options options;
        std::string image;
        if (value.isObject()) {
            value.requireObject({"path", "source", "alphaThreshold"});
            image = value.at("path").readText();
            if (const std::optional<core::JsonReader> source = value.find("source")) {
                options.source = readRect(*source);
            }

            options.alphaThreshold = value.readFloat("alphaThreshold", options.alphaThreshold);
        } else {
            image = value.readText();
        }

        const std::string imagePath = io::Path::join(io::Path::folder(path), image);
        const std::vector<std::uint8_t> bytes = context.read(imagePath);
        config.shapeImage = std::make_shared<ImageShape2D>(context.decoders.decode(bytes, graphics::Image::kMaxSide, imagePath), options);
    }
}

void ParticleEffect2D::readOrder(const std::string& key, const core::JsonReader& value, EmitterConfig2D& config) {
    graphics2d::DrawOrder2D& order = config.order;
    if (key == "layer") {
        order.layer = value.readWhole<int>();
    } else if (key == "depth") {
        order.depth = value.readFloat();
    } else if (key == "sortOffset") {
        order.sortOffset = value.readFloat();
    } else if (key == "visibility") {
        const std::size_t visibility = value.readCount();
        if (visibility > std::numeric_limits<std::uint32_t>::max()) {
            value.fail("a whole number from 0 to 4294967295");
        }

        order.visibility = static_cast<std::uint32_t>(visibility);
    } else if (key == "emission") {
        order.emission = value.readFloat();
    } else if (key == "unshaded") {
        order.unshaded = value.readBool();
    } else if (key == "distortion") {
        order.distortion = value.readFloat();
    } else if (key == "lightMask") {
        const std::size_t mask = value.readCount();
        if (mask > 255) {
            value.fail("a whole number from 0 to 255");
        }

        order.lightMask = static_cast<std::uint8_t>(mask);
    } else {
        const graphics::BlendMode::Type blend = value.readName<graphics::BlendMode::Type>();
        if (graphics::BlendMode::readsBackdrop(blend)) {
            value.fail("\"alpha\", \"additive\", \"multiply\", \"screen\", \"premultiplied\" or \"opaque\"");
        }

        order.blend = blend;
    }
}

void ParticleEffect2D::applyTextures(EmitterConfig2D& config, const Files& files, const TextureMaker& make) {
    config.texture = make(files.texture, files.textureOptions);
    if (!files.trailTexture.empty()) {
        config.trail.texture = make(files.trailTexture, files.textureOptions);
    }

    for (std::size_t index = 0; index < files.subEmitters.size(); ++index) {
        applyTextures(*config.subEmitters[index].config, files.subEmitters[index], make);
    }
}

void ParticleEffect2D::resolveModules(EmitterConfig2D& config, const ModuleFinder& find) {
    for (EmitterConfig2D::Module& module : config.modules) {
        std::vector<particles::ModuleOption> options = std::move(module.options);
        module = find(module.name);
        module.options = std::move(options);
    }

    for (EmitterConfig2D::SubEmitter& sub : config.subEmitters) {
        resolveModules(*sub.config, find);
    }
}

void ParticleEffect2D::resolveModules(const ModuleFinder& find) {
    if (!isComposite()) {
        resolveModules(config, find);
    }

    for (Part& part : parts) {
        resolveModules(part.config, find);
    }
}

void ParticleEffect2D::applyTextures(const TextureMaker& make) {
    if (!isComposite()) {
        applyTextures(config, files, make);
    }

    for (Part& part : parts) {
        applyTextures(part.config, part.files, make);
    }
}

void ParticleEffect2D::collectTextures(const Files& source, std::vector<TextureFile>& found) {
    for (const std::string& path : {source.texture, source.trailTexture}) {
        const bool known = std::any_of(found.begin(), found.end(), [&](const TextureFile& file) { return file.path == path && file.options == source.textureOptions; });
        if (!path.empty() && !known) {
            found.push_back({.path = path, .options = source.textureOptions});
        }
    }

    for (const Files& sub : source.subEmitters) {
        collectTextures(sub, found);
    }
}

std::vector<ParticleEffect2D::TextureFile> ParticleEffect2D::getTextureFiles() const {
    std::vector<TextureFile> found;
    if (!isComposite()) {
        collectTextures(files, found);
    }

    for (const Part& part : parts) {
        collectTextures(part.files, found);
    }

    return found;
}

} // namespace haylen::particles2d
