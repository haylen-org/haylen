#include "haylen/2d/particles/Effect.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/2d/particles/ImageShape.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::particles2d {

math::FloatRange Effect::readRange(const core::JsonReader& value) {
    if (!value.isList()) {
        const float number = value.readFloat();
        return {number, number};
    }

    if (value.size() != 2) {
        value.fail("a number or a list of a least and a most number");
    }

    return {value.item(0).readFloat(), value.item(1).readFloat()};
}

math::Rect2D Effect::readRect(const core::JsonReader& value) {
    if (!value.isList() || value.size() != 4) {
        value.fail("a list of the x, the y, the width and the height of a rectangle");
    }

    return {value.item(0).readFloat(), value.item(1).readFloat(), value.item(2).readFloat(), value.item(3).readFloat()};
}

std::size_t Effect::readCount(const core::JsonReader& value) {
    const std::int64_t count = value.readInteger();
    if (count < 0) {
        value.fail("a whole number of at least 0");
    }

    return static_cast<std::size_t>(count);
}

// A whole number that a field of the type `int` holds, such as a layer, so no number wraps.
int Effect::readInt(const core::JsonReader& value) {
    const std::int64_t number = value.readInteger();
    if (!std::in_range<int>(number)) {
        value.fail("a whole number from -2147483648 to 2147483647");
    }

    return static_cast<int>(number);
}

EmitterConfig::CountRange Effect::readCountRange(const core::JsonReader& value) {
    if (value.isList()) {
        if (value.size() != 2) {
            value.fail("a whole number or a list of a least and a most whole number");
        }

        return {readCount(value.item(0)), readCount(value.item(1))};
    }

    const std::size_t count = readCount(value);
    return {count, count};
}

std::vector<math::Color> Effect::readColors(const core::JsonReader& value) {
    return readList<math::Color>(value, [](const core::JsonReader& item) { return item.readColor(); });
}

// Curves take the forms the easing of tweens takes, without functions: a name, `{"curve", "overshoot"}`, `{"curve", "amplitude", "period"}`, `{"steps", "position"}`, `{"cubicBezier"}` or `{"points"}`.
math::EasingCurve Effect::readCurve(const core::JsonReader& value) {
    if (!value.isObject()) {
        return math::EasingCurve(value.readName<math::Easing::Type>());
    }

    value.requireObject({"curve", "overshoot", "amplitude", "period", "steps", "position", "cubicBezier", "points"});
    if (const std::optional<core::JsonReader> steps = value.find("steps")) {
        const math::Easing::StepPosition position = value.find("position") ? value.at("position").readName<math::Easing::StepPosition>() : math::Easing::StepPosition::End;
        return math::EasingCurve::steps(readInt(*steps), position);
    }

    if (const std::optional<core::JsonReader> handles = value.find("cubicBezier")) {
        if (!handles->isList() || handles->size() != 4) {
            handles->fail("the four numbers x1, y1, x2 and y2");
        }

        return math::EasingCurve::cubicBezier(handles->item(0).readFloat(), handles->item(1).readFloat(), handles->item(2).readFloat(), handles->item(3).readFloat());
    }

    if (const std::optional<core::JsonReader> list = value.find("points")) {
        list->requireList();
        std::vector<math::Vec2> points;
        for (std::size_t index = 0; index < list->size(); ++index) {
            const core::JsonReader point = list->item(index);
            const float x = list->size() > 1 ? static_cast<float>(index) / static_cast<float>(list->size() - 1) : 0.0F;
            points.push_back(point.isList() ? point.readVec2() : math::Vec2{x, point.readFloat()});
        }

        return math::EasingCurve::points(std::move(points));
    }

    const math::Easing::Type type = value.find("curve") ? value.at("curve").readName<math::Easing::Type>() : math::Easing::Type::Linear;
    if (value.find("overshoot")) {
        return math::EasingCurve::back(type, value.at("overshoot").readFloat());
    }

    if (value.find("amplitude") || value.find("period")) {
        return math::EasingCurve::elastic(type, value.readFloat("amplitude", math::Easing::kElasticAmplitude), value.readFloat("period", math::Easing::kElasticPeriod));
    }

    return math::EasingCurve(type);
}

bool Effect::isEmitterKey(std::string_view key) noexcept {
    static constexpr std::array<std::string_view, 74> kKeys{
        "texture", "filter", "wrap", "frames", "frameGrid", "frameMode", "frameRate", "rate", "rateOverDistance", "bursts", "delay", "cycle", "duration", "prewarm", "maxParticles", "simulation", "lifetime", "speed", "speedCurve", "direction", "directionMode", "spread", "inheritVelocity", "gravity", "radialAcceleration", "tangentialAcceleration", "damping", "turbulence", "attractors", "collision", "bounds", "boundsMode", "startSize", "endSize", "endSizeScale", "sizeCurve", "aspect", "stretch", "rotation", "rotationStep", "tilt", "alignToVelocity", "spin", "spinCurve", "colors", "colorTimes", "colorBlend", "tints", "tintMode", "shape", "shapeSize", "shapeAngle", "shapeArc", "shapePoints", "shapeThickness", "shapeImage", "colorFromImage", "localSpace", "pixelSnap", "particleOrder", "subEmitters", "modules", "trail", "light", "particleLights", "layer", "depth", "sortOffset", "visibility", "blend", "emission", "unshaded", "lightMask", "distortion",
    };
    return std::find(kKeys.begin(), kKeys.end(), key) != kKeys.end();
}

Effect Effect::parse(std::string_view text, std::string_view path, const Reader& read, const graphics::ImageDecoders& decoders) {
    Context context{.read = read, .decoders = decoders, .reading = {std::string(path)}};
    Effect effect;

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
Effect::Part Effect::readPart(const core::JsonReader& entry, std::string_view path, Context& context) {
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
        const std::int64_t layer = std::int64_t{part.config.order.layer} + readInt(*offset);
        if (!std::in_range<int>(layer)) {
            throw std::invalid_argument("The emitter \"" + part.name + "\" of the composite particle effect \"" + std::string(path) + "\" lands on a layer outside -2147483648 to 2147483647.");
        }

        part.config.order.layer = static_cast<int>(layer);
    }

    return part;
}

void Effect::readReference(const core::JsonReader& entry, std::string_view path, EmitterConfig& config, Files& files, Context& context) {
    const std::string target = io::Path::join(io::Path::directory(path), entry.at("effect").readText());
    if (std::find(context.reading.begin(), context.reading.end(), target) != context.reading.end()) {
        throw std::invalid_argument("The particle effect \"" + std::string(path) + "\" refers to itself through \"" + target + "\".");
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

EmitterConfig::SubEmitter Effect::readSubEmitter(const core::JsonReader& entry, std::string_view path, Files& files, Context& context) {
    entry.requireObject(kSubEmitterFields);

    EmitterConfig::SubEmitter sub;
    sub.config = std::make_shared<EmitterConfig>();
    readReference(entry, path, *sub.config, files, context);

    if (const std::optional<core::JsonReader> trigger = entry.find("trigger")) {
        sub.trigger = trigger->readName<EmitterConfig::SubEmitter::Trigger>();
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
void Effect::readEmitter(const core::JsonReader& options, std::string_view path, std::span<const std::string_view> ignored, EmitterConfig& config, Files& files, Context& context) {
    options.requireObject();
    for (const auto& [key, value] : options.getValue().items()) {
        if (std::find(ignored.begin(), ignored.end(), key) != ignored.end()) {
            continue;
        }

        if (!isEmitterKey(key)) {
            options.failUnknownKey(key);
        }

        readKey(key, options.at(key), path, config, files, context);
    }
}

void Effect::readKey(const std::string& key, const core::JsonReader& value, std::string_view path, EmitterConfig& config, Files& files, Context& context) {
    if (key == "texture") {
        files.texture = io::Path::join(io::Path::directory(path), value.readText());
    } else if (key == "filter") {
        files.textureOptions["filter"] = core::EnumNames<graphics::Texture::Filter>::name(value.readName<graphics::Texture::Filter>());
    } else if (key == "wrap") {
        files.textureOptions["wrap"] = core::EnumNames<graphics::Texture::Wrap>::name(value.readName<graphics::Texture::Wrap>());
    } else if (key == "modules") {
        config.modules = readList<EmitterConfig::Module>(value, [](const core::JsonReader& item) { return EmitterConfig::Module{.name = item.readText()}; });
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
            config.trail.length = readCount(*length);
        }

        config.trail.lifetime = value.readFloat("lifetime", config.trail.lifetime);
        config.trail.widthStart = value.readFloat("widthStart", config.trail.widthStart);
        config.trail.widthEnd = value.readFloat("widthEnd", config.trail.widthEnd);
        if (const std::optional<core::JsonReader> colors = value.find("colors")) {
            config.trail.colors = readColors(*colors);
        }

        if (const std::optional<core::JsonReader> texture = value.find("texture")) {
            files.trailTexture = io::Path::join(io::Path::directory(path), texture->readText());
        }
    } else if (key.starts_with("shape") || key == "colorFromImage") {
        readShape(key, value, path, config, context);
    } else if (key == "layer" || key == "depth" || key == "sortOffset" || key == "visibility" || key == "blend" || key == "emission" || key == "unshaded" || key == "lightMask" || key == "distortion") {
        readOrder(key, value, config);
    } else {
        readMotion(key, value, config);
    }
}

void Effect::readMotion(const std::string& key, const core::JsonReader& value, EmitterConfig& config) {
    if (key == "rate") {
        config.rate = value.readFloat();
    } else if (key == "rateOverDistance") {
        config.rateOverDistance = value.readFloat();
    } else if (key == "bursts") {
        // clang-format off
        config.bursts = readList<EmitterConfig::Burst>(value, [](const core::JsonReader& burst) {
            burst.requireObject({"time", "count", "cycles", "interval", "probability"});
            EmitterConfig::Burst planned;
            planned.time = burst.readFloat("time", 0.0F);
            planned.count = burst.find("count") ? readCountRange(burst.at("count")) : EmitterConfig::CountRange{};
            planned.cycles = burst.find("cycles") ? static_cast<int>(std::min<std::size_t>(readCount(burst.at("cycles")), std::numeric_limits<int>::max())) : 1;
            planned.interval = burst.readFloat("interval", 0.0F);
            planned.probability = burst.readFloat("probability", 1.0F);
            return planned;
        });
        // clang-format on
    } else if (key == "delay") {
        config.delay = value.readFloat();
    } else if (key == "cycle") {
        config.cycle = value.readName<EmitterConfig::Cycle>();
    } else if (key == "duration") {
        config.duration = value.readFloat();
    } else if (key == "prewarm") {
        config.prewarm = value.readFloat();
    } else if (key == "maxParticles") {
        config.maxParticles = readCount(value);
    } else if (key == "lifetime") {
        config.lifetime = readRange(value);
    } else if (key == "speed") {
        config.speed = readRange(value);
    } else if (key == "speedCurve") {
        config.speedCurve = readCurve(value);
    } else if (key == "direction") {
        config.direction = value.readFloat();
    } else if (key == "directionMode") {
        config.directionMode = value.readName<EmitterConfig::DirectionMode>();
    } else if (key == "spread") {
        config.spread = value.readFloat();
    } else if (key == "inheritVelocity") {
        config.inheritVelocity = value.readFloat();
    } else if (key == "gravity") {
        config.gravity = value.readVec2();
    } else if (key == "radialAcceleration") {
        config.radialAcceleration = readRange(value);
    } else if (key == "tangentialAcceleration") {
        config.tangentialAcceleration = readRange(value);
    } else if (key == "damping") {
        config.damping = value.readFloat();
    } else if (key == "turbulence") {
        value.requireObject({"strength", "frequency", "speed"});
        config.turbulence.strength = value.readFloat("strength", 0.0F);
        config.turbulence.frequency = value.readFloat("frequency", 0.01F);
        config.turbulence.speed = value.readFloat("speed", 0.5F);
    } else if (key == "attractors") {
        // clang-format off
        config.attractors = readList<EmitterConfig::Attractor>(value, [](const core::JsonReader& attractor) {
            attractor.requireObject({"x", "y", "strength", "radius", "killRadius", "space"});
            EmitterConfig::Attractor made;
            made.position = {attractor.readFloat("x", 0.0F), attractor.readFloat("y", 0.0F)};
            made.strength = attractor.readFloat("strength", 0.0F);
            made.radius = attractor.readFloat("radius", 100.0F);
            made.killRadius = attractor.readFloat("killRadius", 0.0F);
            if (const std::optional<core::JsonReader> space = attractor.find("space")) {
                made.space = space->readName<EmitterConfig::Attractor::Space>();
            }

            return made;
        });
        // clang-format on
    } else if (key == "collision") {
        value.requireObject({"type", "y", "area", "bounce", "friction", "result", "lifeLoss", "sizeScale"});
        EmitterConfig::Collision& made = config.collision;
        if (const std::optional<core::JsonReader> type = value.find("type")) {
            made.type = type->readName<EmitterConfig::Collision::Type>();
        }

        if (const std::optional<core::JsonReader> area = value.find("area")) {
            made.area = readRect(*area);
        }

        if (const std::optional<core::JsonReader> result = value.find("result")) {
            made.result = result->readName<EmitterConfig::Collision::Result>();
        }

        made.y = value.readFloat("y", made.y);
        made.bounce = value.readFloat("bounce", made.bounce);
        made.friction = value.readFloat("friction", made.friction);
        made.lifeLoss = value.readFloat("lifeLoss", made.lifeLoss);
        made.sizeScale = value.readFloat("sizeScale", made.sizeScale);
    } else if (key == "bounds") {
        config.bounds = readRect(value);
    } else if (key == "boundsMode") {
        config.boundsMode = value.readName<EmitterConfig::BoundsMode>();
    } else if (key == "localSpace") {
        config.localSpace = value.readBool();
    } else if (key == "pixelSnap") {
        config.pixelSnap = value.readFloat();
    } else if (key == "particleOrder") {
        config.particleOrder = value.readName<EmitterConfig::ParticleOrder>();
    } else if (key == "simulation") {
        config.simulation = value.readName<EmitterConfig::Simulation>();
    } else {
        readLook(key, value, config);
    }
}

void Effect::readLook(const std::string& key, const core::JsonReader& value, EmitterConfig& config) {
    if (key == "frames") {
        config.frames = readList<math::Rect2D>(value, [](const core::JsonReader& frame) { return readRect(frame); });
    } else if (key == "frameGrid") {
        value.requireObject({"columns", "rows", "count"});
        config.frameGrid.columns = value.find("columns") ? static_cast<int>(readCount(value.at("columns"))) : 1;
        config.frameGrid.rows = value.find("rows") ? static_cast<int>(readCount(value.at("rows"))) : 1;
        config.frameGrid.count = value.find("count") ? static_cast<int>(readCount(value.at("count"))) : 0;
    } else if (key == "frameMode") {
        config.frameMode = value.readName<EmitterConfig::FrameMode>();
    } else if (key == "frameRate") {
        config.frameRate = value.readFloat();
    } else if (key == "startSize") {
        config.startSize = readRange(value);
    } else if (key == "endSize") {
        config.endSize = readRange(value);
    } else if (key == "endSizeScale") {
        config.endSizeScale = readRange(value);
    } else if (key == "sizeCurve") {
        config.sizeCurve = readCurve(value);
    } else if (key == "aspect") {
        config.aspect = readRange(value);
    } else if (key == "stretch") {
        config.stretch = value.readFloat();
    } else if (key == "rotation") {
        config.rotation = readRange(value);
    } else if (key == "rotationStep") {
        config.rotationStep = value.readFloat();
    } else if (key == "tilt") {
        config.tilt = value.readFloat();
    } else if (key == "alignToVelocity") {
        config.alignToVelocity = value.readBool();
    } else if (key == "spin") {
        config.spin = readRange(value);
    } else if (key == "spinCurve") {
        config.spinCurve = readCurve(value);
    } else if (key == "colors") {
        config.colors = readColors(value);
    } else if (key == "colorTimes") {
        config.colorTimes = readList<float>(value, [](const core::JsonReader& time) { return time.readFloat(); });
    } else if (key == "colorBlend") {
        config.colorBlend = value.readName<EmitterConfig::ColorBlend>();
    } else if (key == "tints") {
        config.tints = readColors(value);
    } else if (key == "tintMode") {
        config.tintMode = value.readName<EmitterConfig::TintMode>();
    } else if (key == "light") {
        value.requireObject({"type", "offset", "radius", "color", "intensity", "flicker", "fade"});
        EmitterConfig::Light made;
        if (const std::optional<core::JsonReader> type = value.find("type")) {
            made.type = type->readName<lighting2d::Light::Type>();
        }

        if (const std::optional<core::JsonReader> offset = value.find("offset")) {
            made.offset = offset->readVec2();
        }

        if (const std::optional<core::JsonReader> color = value.find("color")) {
            made.color = color->readColor();
        }

        if (const std::optional<core::JsonReader> flicker = value.find("flicker")) {
            flicker->requireObject({"speed", "amount"});
            made.flicker.speed = flicker->readFloat("speed", 0.0F);
            made.flicker.amount = flicker->readFloat("amount", 0.0F);
        }

        if (const std::optional<core::JsonReader> fade = value.find("fade")) {
            made.fade = fade->readName<EmitterConfig::Light::Fade>();
        }

        made.radius = value.readFloat("radius", made.radius);
        made.intensity = value.readFloat("intensity", made.intensity);
        config.light = made;
    } else if (key == "particleLights") {
        value.requireObject({"radius", "intensity", "max"});
        EmitterConfig::ParticleLights made;
        made.radius = value.readFloat("radius", made.radius);
        made.intensity = value.readFloat("intensity", made.intensity);
        if (const std::optional<core::JsonReader> most = value.find("max")) {
            made.max = readCount(*most);
        }

        config.particleLights = made;
    }
}

void Effect::readShape(const std::string& key, const core::JsonReader& value, std::string_view path, EmitterConfig& config, Context& context) {
    if (key == "shape") {
        config.shape = value.readName<EmitterConfig::Shape>();
    } else if (key == "shapeSize") {
        config.shapeSize = value.readVec2();
    } else if (key == "shapeAngle") {
        config.shapeAngle = value.readFloat();
    } else if (key == "shapeArc") {
        config.shapeArc = readRange(value);
    } else if (key == "shapeThickness") {
        config.shapeThickness = value.readFloat();
    } else if (key == "shapePoints") {
        config.shapePoints = readList<math::Vec2>(value, [](const core::JsonReader& point) { return point.readVec2(); });
    } else if (key == "colorFromImage") {
        config.colorFromImage = value.readBool();
    } else {
        // An image shape reads its image once, while the effect loads, from its path alone or from an object with its options.
        ImageShape::Options options;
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

        const std::string imagePath = io::Path::join(io::Path::directory(path), image);
        const std::vector<std::uint8_t> bytes = context.read(imagePath);
        config.shapeImage = std::make_shared<ImageShape>(context.decoders.decode(bytes, graphics::Image::kMaxSide, imagePath), options);
    }
}

void Effect::readOrder(const std::string& key, const core::JsonReader& value, EmitterConfig& config) {
    graphics2d::DrawOrder& order = config.order;
    if (key == "layer") {
        order.layer = readInt(value);
    } else if (key == "depth") {
        order.depth = value.readFloat();
    } else if (key == "sortOffset") {
        order.sortOffset = value.readFloat();
    } else if (key == "visibility") {
        const std::size_t visibility = readCount(value);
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
        const std::size_t mask = readCount(value);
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

void Effect::applyTextures(EmitterConfig& config, const Files& files, const TextureMaker& make) {
    config.texture = make(files.texture, files.textureOptions);
    if (!files.trailTexture.empty()) {
        config.trail.texture = make(files.trailTexture, files.textureOptions);
    }

    for (std::size_t index = 0; index < files.subEmitters.size(); ++index) {
        applyTextures(*config.subEmitters[index].config, files.subEmitters[index], make);
    }
}

void Effect::resolveModules(EmitterConfig& config, const ModuleFinder& find) {
    for (EmitterConfig::Module& module : config.modules) {
        module = find(module.name);
    }

    for (EmitterConfig::SubEmitter& sub : config.subEmitters) {
        resolveModules(*sub.config, find);
    }
}

void Effect::resolveModules(const ModuleFinder& find) {
    if (!isComposite()) {
        resolveModules(config, find);
    }

    for (Part& part : parts) {
        resolveModules(part.config, find);
    }
}

void Effect::applyTextures(const TextureMaker& make) {
    if (!isComposite()) {
        applyTextures(config, files, make);
    }

    for (Part& part : parts) {
        applyTextures(part.config, part.files, make);
    }
}

void Effect::collectTextures(const Files& source, std::vector<TextureFile>& found) {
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

std::vector<Effect::TextureFile> Effect::getTextureFiles() const {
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
