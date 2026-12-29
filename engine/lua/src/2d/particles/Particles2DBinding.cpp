#include "2d/particles/Particles2DBinding.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/graphics/DistanceField2DBinding.hpp"
#include "2d/lighting/Light2DBinding.hpp"
#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/particles/ImageShape2D.hpp"
#include "haylen/2d/particles/ParticleEffect2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/ParticleSystem2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/2d/particles/Trail2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles2d::ParticleEffect2D> {
    static constexpr const char* kName = "haylen.ParticleEffect2D";
    using Storage = std::shared_ptr<haylen::particles2d::ParticleEffect2D>;
};

template <> struct Type<haylen::particles2d::Trail2D> {
    static constexpr const char* kName = "haylen.Trail2D";
    using Storage = std::shared_ptr<haylen::particles2d::Trail2D>;
};

template <> struct Type<haylen::particles2d::ImageShape2D> {
    static constexpr const char* kName = "haylen.ImageShape2D";
    using Storage = std::shared_ptr<haylen::particles2d::ImageShape2D>;
};

// Counts accept one integer or a `{min, max}` pair, and push as a pair.
template <> struct Converter<haylen::particles2d::EmitterConfig2D::CountRange> {
    static void push(lua_State* L, haylen::particles2d::EmitterConfig2D::CountRange value) {
        lua_createtable(L, 2, 0);
        Stack::push(L, value.min);
        lua_rawseti(L, -2, 1);
        Stack::push(L, value.max);
        lua_rawseti(L, -2, 2);
    }

    static haylen::particles2d::EmitterConfig2D::CountRange read(lua_State* L, int index) {
        if (lua_istable(L, index)) {
            const std::vector<std::size_t> pair = Stack::read<std::vector<std::size_t>>(L, index);
            if (pair.size() != 2) {
                luaL_argerror(L, index, "a count needs an integer or the pair {min, max}");
            }

            return {pair[0], pair[1]};
        }

        const auto count = Stack::read<std::size_t>(L, index);
        return {count, count};
    }
};

} // namespace haylen::lua

namespace haylen::lua::particles2d {

// Applies the keys present in the table on top of the given configuration, in one pass over the table.
haylen::particles2d::EmitterConfig2D Particles2DBinding::readConfig(lua_State* L, int index, haylen::particles2d::EmitterConfig2D config, lua::Table::FieldNames extraFields, const lua::OpenTable* outer) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::OpenTable open{.table = lua_topointer(L, index), .outer = outer};
    lua::Table::readFields(L, index, kConfigFields, {extraFields}, [L, &config, &open](std::string_view key) { readKey(L, key, config, open); });
    return config;
}

void Particles2DBinding::readKey(lua_State* L, std::string_view key, haylen::particles2d::EmitterConfig2D& config, const lua::OpenTable& open) {
    haylen::graphics2d::DrawOrder2D& order = config.order;
    if (key == "layer") {
        lua::Table::readValue(L, key, order.layer);
    } else if (key == "depth") {
        lua::Table::readValue(L, key, order.depth);
    } else if (key == "sortOffset") {
        lua::Table::readValue(L, key, order.sortOffset);
    } else if (key == "visibility") {
        lua::Table::readValue(L, key, order.visibility);
    } else if (key == "blend") {
        lua::Table::readValue(L, key, order.blend);
    } else if (key == "material") {
        lua::Table::readValue(L, key, order.material);
    } else if (key == "emission") {
        lua::Table::readValue(L, key, order.emission);
    } else if (key == "unshaded") {
        lua::Table::readValue(L, key, order.unshaded);
    } else if (key == "lightMask") {
        lua::Table::readValue(L, key, order.lightMask);
    } else if (key == "distortion") {
        lua::Table::readValue(L, key, order.distortion);
    } else if (key == "subEmitters") {
        readSubEmitters(L, config.subEmitters, open);
    } else if (key == "modules") {
        readModules(L, config.modules);
    } else if (key == "light") {
        readLight(L, config);
    } else if (key == "particleLights") {
        readParticleLights(L, config);
    } else if (key == "trail") {
        readTrail(L, config.trail);
    } else {
        readSimulation(L, key, config);
    }
}

void Particles2DBinding::readSimulation(lua_State* L, std::string_view key, haylen::particles2d::EmitterConfig2D& config) {
    if (key == "rate") {
        lua::Table::readValue(L, key, config.rate);
    } else if (key == "rateOverDistance") {
        lua::Table::readValue(L, key, config.rateOverDistance);
    } else if (key == "bursts") {
        readBursts(L, config.bursts);
    } else if (key == "delay") {
        lua::Table::readValue(L, key, config.delay);
    } else if (key == "cycle") {
        lua::Table::readValue(L, key, config.cycle);
    } else if (key == "duration") {
        lua::Table::readValue(L, key, config.duration);
    } else if (key == "prewarm") {
        lua::Table::readValue(L, key, config.prewarm);
    } else if (key == "maxParticles") {
        lua::Table::readValue(L, key, config.maxParticles);
    } else if (key == "lifetime") {
        lua::Table::readValue(L, key, config.lifetime);
    } else if (key == "speed") {
        lua::Table::readValue(L, key, config.speed);
    } else if (key == "speedCurve") {
        readCurve(L, key, config.speedCurve);
    } else if (key == "direction") {
        lua::Table::readValue(L, key, config.direction);
    } else if (key == "directionMode") {
        lua::Table::readValue(L, key, config.directionMode);
    } else if (key == "spread") {
        lua::Table::readValue(L, key, config.spread);
    } else if (key == "inheritVelocity") {
        lua::Table::readValue(L, key, config.inheritVelocity);
    } else if (key == "gravity") {
        lua::Table::readValue(L, key, config.gravity);
    } else if (key == "radialAcceleration") {
        lua::Table::readValue(L, key, config.radialAcceleration);
    } else if (key == "tangentialAcceleration") {
        lua::Table::readValue(L, key, config.tangentialAcceleration);
    } else if (key == "damping") {
        lua::Table::readValue(L, key, config.damping);
    } else if (key == "turbulence") {
        lua::Table::requireType(L, key, LUA_TTABLE);
        const int table = lua_gettop(L);
        const lua::Options fields(L, table, {kTurbulenceFields});
        fields.read("strength", config.turbulence.strength);
        fields.read("frequency", config.turbulence.frequency);
        fields.read("speed", config.turbulence.speed);
    } else if (key == "attractors") {
        readAttractors(L, config.attractors);
    } else if (key == "collision") {
        readCollision(L, config.collision);
    } else if (key == "bounds") {
        // The value `false` removes the bounds.
        if (lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0) {
            config.bounds.reset();
        } else {
            config.bounds = lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
    } else if (key == "boundsMode") {
        lua::Table::readValue(L, key, config.boundsMode);
    } else if (key == "localSpace") {
        lua::Table::readValue(L, key, config.localSpace);
    } else if (key == "pixelSnap") {
        lua::Table::readValue(L, key, config.pixelSnap);
    } else if (key == "particleOrder") {
        lua::Table::readValue(L, key, config.particleOrder);
    } else if (key == "simulation") {
        lua::Table::readValue(L, key, config.simulation);
    } else {
        readLook(L, key, config);
    }
}

void Particles2DBinding::readLook(lua_State* L, std::string_view key, haylen::particles2d::EmitterConfig2D& config) {
    if (key == "texture") {
        lua::Table::readValue(L, key, config.texture);
    } else if (key == "frames") {
        lua::Table::readValue(L, key, config.frames);
    } else if (key == "frameGrid") {
        lua::Table::requireType(L, key, LUA_TTABLE);
        const int table = lua_gettop(L);
        const lua::Options fields(L, table, {kGridFields});
        config.frameGrid = {.columns = 1, .rows = 1, .count = 0};
        fields.read("columns", config.frameGrid.columns);
        fields.read("rows", config.frameGrid.rows);
        fields.read("count", config.frameGrid.count);
    } else if (key == "frameMode") {
        lua::Table::readValue(L, key, config.frameMode);
    } else if (key == "frameRate") {
        lua::Table::readValue(L, key, config.frameRate);
    } else if (key == "startSize") {
        lua::Table::readValue(L, key, config.startSize);
    } else if (key == "endSize") {
        lua::Table::readValue(L, key, config.endSize);
    } else if (key == "endSizeScale") {
        if (lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0) {
            config.endSizeScale.reset();
        } else {
            config.endSizeScale = lua::Stack::read<haylen::math::FloatRange>(L, -1);
        }
    } else if (key == "sizeCurve") {
        readCurve(L, key, config.sizeCurve);
    } else if (key == "aspect") {
        lua::Table::readValue(L, key, config.aspect);
    } else if (key == "stretch") {
        lua::Table::readValue(L, key, config.stretch);
    } else if (key == "rotation") {
        lua::Table::readValue(L, key, config.rotation);
    } else if (key == "rotationStep") {
        lua::Table::readValue(L, key, config.rotationStep);
    } else if (key == "tilt") {
        lua::Table::readValue(L, key, config.tilt);
    } else if (key == "alignToVelocity") {
        lua::Table::readValue(L, key, config.alignToVelocity);
    } else if (key == "spin") {
        lua::Table::readValue(L, key, config.spin);
    } else if (key == "spinCurve") {
        readCurve(L, key, config.spinCurve);
    } else if (key == "colors") {
        lua::Table::readValue(L, key, config.colors);
    } else if (key == "colorTimes") {
        lua::Table::readValue(L, key, config.colorTimes);
    } else if (key == "colorBlend") {
        lua::Table::readValue(L, key, config.colorBlend);
    } else if (key == "tints") {
        lua::Table::readValue(L, key, config.tints);
    } else if (key == "tintMode") {
        lua::Table::readValue(L, key, config.tintMode);
    } else if (key == "shape") {
        lua::Table::readValue(L, key, config.shape);
    } else if (key == "shapeSize") {
        lua::Table::readValue(L, key, config.shapeSize);
    } else if (key == "shapeAngle") {
        lua::Table::readValue(L, key, config.shapeAngle);
    } else if (key == "shapeArc") {
        lua::Table::readValue(L, key, config.shapeArc);
    } else if (key == "shapePoints") {
        lua::Table::readValue(L, key, config.shapePoints);
    } else if (key == "shapeThickness") {
        lua::Table::readValue(L, key, config.shapeThickness);
    } else if (key == "shapeImage") {
        lua::Table::readValue(L, key, config.shapeImage);
    } else if (key == "colorFromImage") {
        lua::Table::readValue(L, key, config.colorFromImage);
    }
}

// Curves run for every particle, on worker threads too, so they take the named and described forms and never a Lua function.
void Particles2DBinding::readCurve(lua_State* L, std::string_view key, haylen::math::EasingCurve& curve) {
    lua::Table::readValue(L, key, curve);
    if (curve.getKind() == haylen::math::EasingCurve::Kind::Custom) {
        throw std::runtime_error(std::format("The particle curve \"{}\" takes a curve name or a table, not a function, because it runs for every particle.", key));
    }
}

// The speed and spin curves take `false` to keep the speed or the spin as it is.
void Particles2DBinding::readCurve(lua_State* L, std::string_view key, std::optional<haylen::math::EasingCurve>& curve) {
    if (lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0) {
        curve.reset();
        return;
    }

    haylen::math::EasingCurve read;
    readCurve(L, key, read);
    curve = std::move(read);
}

// Bursts are a list of `{time = seconds, count = particles or {min, max}, cycles, interval, probability}`.
void Particles2DBinding::readBursts(lua_State* L, std::vector<haylen::particles2d::EmitterConfig2D::Burst>& bursts) {
    lua::Table::requireType(L, "bursts", LUA_TTABLE);
    const int list = lua_gettop(L);
    bursts.clear();
    for (lua_Integer entry = 1; entry <= static_cast<lua_Integer>(lua_rawlen(L, list)); ++entry) {
        lua_rawgeti(L, list, entry);
        lua::Table::requireItemType(L, "bursts", entry, LUA_TTABLE);
        const int burst = lua_gettop(L);
        const lua::Options fields(L, burst, {kBurstFields});
        haylen::particles2d::EmitterConfig2D::Burst parsed;
        fields.read("time", parsed.time);
        fields.read("count", parsed.count);
        fields.read("cycles", parsed.cycles);
        fields.read("interval", parsed.interval);
        fields.read("probability", parsed.probability);
        bursts.push_back(parsed);
        lua_pop(L, 1);
    }
}

void Particles2DBinding::readAttractors(lua_State* L, std::vector<haylen::particles2d::EmitterConfig2D::Attractor>& attractors) {
    lua::Table::requireType(L, "attractors", LUA_TTABLE);
    const int list = lua_gettop(L);
    attractors.clear();
    for (lua_Integer entry = 1; entry <= static_cast<lua_Integer>(lua_rawlen(L, list)); ++entry) {
        lua_rawgeti(L, list, entry);
        lua::Table::requireItemType(L, "attractors", entry, LUA_TTABLE);
        const int table = lua_gettop(L);
        const lua::Options fields(L, table, {kAttractorFields});
        haylen::particles2d::EmitterConfig2D::Attractor attractor;
        fields.read("x", attractor.position.x);
        fields.read("y", attractor.position.y);
        fields.read("strength", attractor.strength);
        fields.read("radius", attractor.radius);
        fields.read("killRadius", attractor.killRadius);
        fields.read("space", attractor.space);
        attractors.push_back(attractor);
        lua_pop(L, 1);
    }
}

void Particles2DBinding::readCollision(lua_State* L, haylen::particles2d::EmitterConfig2D::Collision& collision) {
    lua::Table::requireType(L, "collision", LUA_TTABLE);
    const int table = lua_gettop(L);
    const lua::Options fields(L, table, {kCollisionFields});
    fields.read("type", collision.type);
    fields.read("y", collision.y);
    fields.read("area", collision.area);
    fields.read("bounce", collision.bounce);
    fields.read("friction", collision.friction);
    fields.read("result", collision.result);
    fields.read("lifeLoss", collision.lifeLoss);
    fields.read("sizeScale", collision.sizeScale);
}

void Particles2DBinding::readModules(lua_State* L, std::vector<haylen::particles2d::EmitterConfig2D::Module>& modules) {
    lua::Table::requireType(L, "modules", LUA_TTABLE);
    const haylen::particles2d::Particles2DPlugin& plugin = lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>();
    modules.clear();
    for (const std::string& name : lua::Stack::read<std::vector<std::string>>(L, -1)) {
        modules.push_back(plugin.findModule(name));
    }
}

// Each sub-emitter takes a `ParticleEffect` or an options table as its effect, with overrides on top of an effect.
void Particles2DBinding::readSubEmitters(lua_State* L, std::vector<haylen::particles2d::EmitterConfig2D::SubEmitter>& subEmitters, const lua::OpenTable& open) {
    lua::Table::requireType(L, "subEmitters", LUA_TTABLE);
    const int list = lua_gettop(L);
    subEmitters.clear();
    for (lua_Integer entry = 1; entry <= static_cast<lua_Integer>(lua_rawlen(L, list)); ++entry) {
        lua_rawgeti(L, list, entry);
        lua::Table::requireItemType(L, "subEmitters", entry, LUA_TTABLE);
        const int table = lua_gettop(L);
        const lua::Options fields(L, table, {kSubEmitterFields});
        haylen::particles2d::EmitterConfig2D::SubEmitter sub;
        lua_getfield(L, table, "effect");
        if (const auto* effect = lua::Userdata::test<haylen::particles2d::ParticleEffect2D>(L, -1)) {
            if ((*effect).isComposite()) {
                throw std::runtime_error("A sub-emitter needs an effect of one emitter, not a composite effect.");
            }

            sub.config = std::make_shared<haylen::particles2d::EmitterConfig2D>((*effect).config);
        } else if (lua_istable(L, -1)) {
            if (open.holds(L, -1)) {
                throw std::runtime_error("A sub-emitter cannot take as its effect an options table that holds it.");
            }

            sub.config = std::make_shared<haylen::particles2d::EmitterConfig2D>(readConfig(L, lua_gettop(L), {}, {}, &open));
        } else {
            throw std::runtime_error("A sub-emitter needs a \"ParticleEffect\" or an options table in \"effect\".");
        }

        lua_pop(L, 1);
        lua_getfield(L, table, "overrides");
        if (!lua_isnil(L, -1)) {
            if (open.holds(L, -1)) {
                throw std::runtime_error("A sub-emitter cannot take as its overrides an options table that holds it.");
            }

            *sub.config = readConfig(L, lua_gettop(L), *sub.config, {}, &open);
        }

        lua_pop(L, 1);
        fields.read("trigger", sub.trigger);
        fields.read("count", sub.count);
        fields.read("rate", sub.rate);
        fields.read("probability", sub.probability);
        fields.read("inheritVelocity", sub.inheritVelocity);
        fields.read("inheritColor", sub.inheritColor);
        subEmitters.push_back(std::move(sub));
        lua_pop(L, 1);
    }
}

// The value `false` removes the light.
void Particles2DBinding::readLight(lua_State* L, haylen::particles2d::EmitterConfig2D& config) {
    if (lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0) {
        config.light.reset();
        return;
    }

    lua::Table::requireType(L, "light", LUA_TTABLE);
    const int table = lua_gettop(L);
    const lua::Options tableFields(L, table, {kLightFields});
    haylen::particles2d::EmitterConfig2D::Light light = config.light.value_or(haylen::particles2d::EmitterConfig2D::Light{});
    tableFields.read("type", light.type);
    tableFields.read("offset", light.offset);
    tableFields.read("radius", light.radius);
    tableFields.read("color", light.color);
    tableFields.read("intensity", light.intensity);
    tableFields.read("fade", light.fade);
    lua_getfield(L, table, "flicker");
    if (!lua_isnil(L, -1)) {
        lua::Table::requireType(L, "flicker", LUA_TTABLE);
        const int flicker = lua_gettop(L);
        const lua::Options flickerFields(L, flicker, {kFlickerFields});
        flickerFields.read("speed", light.flicker.speed);
        flickerFields.read("amount", light.flicker.amount);
    }

    lua_pop(L, 1);
    config.light = light;
}

void Particles2DBinding::readParticleLights(lua_State* L, haylen::particles2d::EmitterConfig2D& config) {
    if (lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0) {
        config.particleLights.reset();
        return;
    }

    lua::Table::requireType(L, "particleLights", LUA_TTABLE);
    const int table = lua_gettop(L);
    const lua::Options fields(L, table, {kParticleLightFields});
    haylen::particles2d::EmitterConfig2D::ParticleLights lights = config.particleLights.value_or(haylen::particles2d::EmitterConfig2D::ParticleLights{});
    fields.read("radius", lights.radius);
    fields.read("intensity", lights.intensity);
    fields.read("max", lights.max);
    config.particleLights = lights;
}

void Particles2DBinding::readTrail(lua_State* L, haylen::particles2d::EmitterConfig2D::ParticleTrail& trail) {
    lua::Table::requireType(L, "trail", LUA_TTABLE);
    const int table = lua_gettop(L);
    const lua::Options fields(L, table, {kTrailFields});
    fields.read("length", trail.length);
    fields.read("lifetime", trail.lifetime);
    fields.read("widthStart", trail.widthStart);
    fields.read("widthEnd", trail.widthEnd);
    fields.read("colors", trail.colors);
    fields.read("texture", trail.texture);
}

template <typename T> void Particles2DBinding::setValue(lua_State* L, const char* name, const T& value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

// Pushes a configuration as the options table that `newEmitter` and `configure` accept, with every range as a `{min, max}` pair.
void Particles2DBinding::pushConfig(lua_State* L, const haylen::particles2d::EmitterConfig2D& config) {
    lua_createtable(L, 0, 72);
    setValue(L, "texture", config.texture);
    setValue(L, "frames", config.frames);
    if (config.frameGrid.columns > 0) {
        lua_createtable(L, 0, 3);
        setValue(L, "columns", config.frameGrid.columns);
        setValue(L, "rows", config.frameGrid.rows);
        setValue(L, "count", config.frameGrid.count);
        lua_setfield(L, -2, "frameGrid");
    }

    setValue(L, "frameMode", config.frameMode);
    setValue(L, "frameRate", config.frameRate);
    pushMotion(L, config);
    pushLook(L, config);

    const haylen::graphics2d::DrawOrder2D& order = config.order;
    setValue(L, "layer", order.layer);
    setValue(L, "depth", order.depth);
    setValue(L, "sortOffset", order.sortOffset);
    setValue(L, "visibility", order.visibility);
    setValue(L, "blend", order.blend);

    if (order.material.isValid()) {
        setValue(L, "material", order.material);
    }

    setValue(L, "emission", order.emission);
    setValue(L, "unshaded", order.unshaded);
    setValue(L, "lightMask", order.lightMask);
    setValue(L, "distortion", order.distortion);
}

void Particles2DBinding::pushMotion(lua_State* L, const haylen::particles2d::EmitterConfig2D& config) {
    setValue(L, "rate", config.rate);
    setValue(L, "rateOverDistance", config.rateOverDistance);
    lua_createtable(L, static_cast<int>(config.bursts.size()), 0);
    for (std::size_t index = 0; index < config.bursts.size(); ++index) {
        const haylen::particles2d::EmitterConfig2D::Burst& burst = config.bursts[index];
        lua_createtable(L, 0, 5);
        setValue(L, "time", burst.time);
        setValue(L, "count", burst.count);
        setValue(L, "cycles", burst.cycles);
        setValue(L, "interval", burst.interval);
        setValue(L, "probability", burst.probability);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "bursts");
    setValue(L, "delay", config.delay);
    setValue(L, "cycle", config.cycle);
    setValue(L, "duration", config.duration);
    setValue(L, "prewarm", config.prewarm);
    setValue(L, "maxParticles", config.maxParticles);
    setValue(L, "lifetime", config.lifetime);
    setValue(L, "speed", config.speed);

    if (config.speedCurve) {
        setValue(L, "speedCurve", *config.speedCurve);
    }

    setValue(L, "direction", config.direction);
    setValue(L, "directionMode", config.directionMode);
    setValue(L, "spread", config.spread);
    setValue(L, "inheritVelocity", config.inheritVelocity);
    setValue(L, "gravity", config.gravity);
    setValue(L, "radialAcceleration", config.radialAcceleration);
    setValue(L, "tangentialAcceleration", config.tangentialAcceleration);
    setValue(L, "damping", config.damping);

    lua_createtable(L, 0, 3);
    setValue(L, "strength", config.turbulence.strength);
    setValue(L, "frequency", config.turbulence.frequency);
    setValue(L, "speed", config.turbulence.speed);
    lua_setfield(L, -2, "turbulence");
    lua_createtable(L, static_cast<int>(config.attractors.size()), 0);
    for (std::size_t index = 0; index < config.attractors.size(); ++index) {
        const haylen::particles2d::EmitterConfig2D::Attractor& attractor = config.attractors[index];
        lua_createtable(L, 0, 6);
        setValue(L, "x", attractor.position.x);
        setValue(L, "y", attractor.position.y);
        setValue(L, "strength", attractor.strength);
        setValue(L, "radius", attractor.radius);
        setValue(L, "killRadius", attractor.killRadius);
        setValue(L, "space", attractor.space);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "attractors");
    const haylen::particles2d::EmitterConfig2D::Collision& collision = config.collision;
    lua_createtable(L, 0, 8);
    setValue(L, "type", collision.type);
    setValue(L, "y", collision.y);
    setValue(L, "area", collision.area);
    setValue(L, "bounce", collision.bounce);
    setValue(L, "friction", collision.friction);
    setValue(L, "result", collision.result);
    setValue(L, "lifeLoss", collision.lifeLoss);
    setValue(L, "sizeScale", collision.sizeScale);
    lua_setfield(L, -2, "collision");

    if (config.bounds) {
        setValue(L, "bounds", *config.bounds);
    }

    setValue(L, "boundsMode", config.boundsMode);
    setValue(L, "localSpace", config.localSpace);
    setValue(L, "pixelSnap", config.pixelSnap);
    setValue(L, "particleOrder", config.particleOrder);
    setValue(L, "simulation", config.simulation);
}

void Particles2DBinding::pushLook(lua_State* L, const haylen::particles2d::EmitterConfig2D& config) {
    setValue(L, "startSize", config.startSize);
    setValue(L, "endSize", config.endSize);

    if (config.endSizeScale) {
        setValue(L, "endSizeScale", *config.endSizeScale);
    }

    setValue(L, "sizeCurve", config.sizeCurve);
    setValue(L, "aspect", config.aspect);
    setValue(L, "stretch", config.stretch);
    setValue(L, "rotation", config.rotation);
    setValue(L, "rotationStep", config.rotationStep);
    setValue(L, "tilt", config.tilt);
    setValue(L, "alignToVelocity", config.alignToVelocity);
    setValue(L, "spin", config.spin);

    if (config.spinCurve) {
        setValue(L, "spinCurve", *config.spinCurve);
    }

    setValue(L, "colors", config.colors);
    setValue(L, "colorTimes", config.colorTimes);
    setValue(L, "colorBlend", config.colorBlend);
    setValue(L, "tints", config.tints);
    setValue(L, "tintMode", config.tintMode);
    setValue(L, "shape", config.shape);
    setValue(L, "shapeSize", config.shapeSize);
    setValue(L, "shapeAngle", config.shapeAngle);
    setValue(L, "shapeArc", config.shapeArc);
    setValue(L, "shapePoints", config.shapePoints);
    setValue(L, "shapeThickness", config.shapeThickness);
    setValue(L, "shapeImage", config.shapeImage);
    setValue(L, "colorFromImage", config.colorFromImage);

    lua_createtable(L, static_cast<int>(config.subEmitters.size()), 0);
    for (std::size_t index = 0; index < config.subEmitters.size(); ++index) {
        const haylen::particles2d::EmitterConfig2D::SubEmitter& sub = config.subEmitters[index];
        lua_createtable(L, 0, 7);
        pushConfig(L, *sub.config);
        lua_setfield(L, -2, "effect");
        setValue(L, "trigger", sub.trigger);
        setValue(L, "count", sub.count);
        setValue(L, "rate", sub.rate);
        setValue(L, "probability", sub.probability);
        setValue(L, "inheritVelocity", sub.inheritVelocity);
        setValue(L, "inheritColor", sub.inheritColor);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "subEmitters");

    lua_createtable(L, static_cast<int>(config.modules.size()), 0);
    for (std::size_t index = 0; index < config.modules.size(); ++index) {
        lua::Stack::push(L, config.modules[index].name);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "modules");

    const haylen::particles2d::EmitterConfig2D::ParticleTrail& trail = config.trail;
    lua_createtable(L, 0, 6);
    setValue(L, "length", trail.length);
    setValue(L, "lifetime", trail.lifetime);
    setValue(L, "widthStart", trail.widthStart);
    setValue(L, "widthEnd", trail.widthEnd);
    setValue(L, "colors", trail.colors);

    if (trail.texture.isValid()) {
        setValue(L, "texture", trail.texture);
    }

    lua_setfield(L, -2, "trail");
    if (config.light) {
        const haylen::particles2d::EmitterConfig2D::Light& light = *config.light;
        lua_createtable(L, 0, 7);
        setValue(L, "type", light.type);
        setValue(L, "offset", light.offset);
        setValue(L, "radius", light.radius);
        setValue(L, "color", light.color);
        setValue(L, "intensity", light.intensity);
        lua_createtable(L, 0, 2);
        setValue(L, "speed", light.flicker.speed);
        setValue(L, "amount", light.flicker.amount);
        lua_setfield(L, -2, "flicker");
        setValue(L, "fade", light.fade);
        lua_setfield(L, -2, "light");
    }

    if (config.particleLights) {
        lua_createtable(L, 0, 3);
        setValue(L, "radius", config.particleLights->radius);
        setValue(L, "intensity", config.particleLights->intensity);
        setValue(L, "max", config.particleLights->max);
        lua_setfield(L, -2, "particleLights");
    }
}

// Creates an emitter from an options table with `newEmitter({texture, rate, lifetime, speed, ...})`, or from a loaded effect with `newEmitter(effect, overrides)`.
int Particles2DBinding::newEmitter(lua_State* L) {
    const haylen::particles2d::ParticleEffect2D* effect = lua::Userdata::test<haylen::particles2d::ParticleEffect2D>(L, 1);
    if (effect != nullptr && effect->isComposite()) {
        throw std::runtime_error("The particle effect holds several emitters, so create it with \"particles2d.newSystem\".");
    }

    const int options = effect != nullptr ? 2 : 1;
    haylen::particles2d::EmitterConfig2D config = effect != nullptr ? effect->config : haylen::particles2d::EmitterConfig2D{};
    lua_Integer seed = 0;
    if (options == 1 || !lua_isnoneornil(L, options)) {
        config = readConfig(L, options, std::move(config), kSeedFields);
        lua::Table::readFields(L, options, kSeedFields, {kConfigFields}, [L, &seed](std::string_view key) { lua::Table::readValue(L, key, seed); });
    }

    haylen::particles2d::Particles2DPlugin& plugin = lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>();
    const auto emitter = std::make_shared<haylen::particles2d::ParticleEmitter2D>(std::move(config), static_cast<std::uint64_t>(seed), plugin.getGpuSimulation());
    plugin.track(emitter);
    lua::Userdata::emplace<haylen::particles2d::ParticleEmitter2D>(L, emitter);
    return 1;
}

// Creates a system from a loaded effect, composite or not, with `newSystem(effect, {seed = n})`.
int Particles2DBinding::newSystem(lua_State* L) {
    const haylen::particles2d::ParticleEffect2D& effect = lua::Userdata::check<haylen::particles2d::ParticleEffect2D>(L, 1);
    lua_Integer seed = 0;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kSeedFields});
        fields.read("seed", seed);
    }

    haylen::particles2d::Particles2DPlugin& plugin = lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>();
    const auto system = std::make_shared<haylen::particles2d::ParticleSystem2D>(effect, static_cast<std::uint64_t>(seed), plugin.getGpuSimulation());
    plugin.track(system);
    lua::Userdata::emplace<haylen::particles2d::ParticleSystem2D>(L, system);
    return 1;
}

// Reads the trail options and the draw order keys on top of the given options, so `configure` keeps whatever the table leaves out.
haylen::particles2d::Trail2D::Options Particles2DBinding::readTrailOptions(lua_State* L, int index, haylen::particles2d::Trail2D::Options options) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kTrailOptionFields, kTrailOrderFields});
    haylen::graphics2d::DrawOrder2D& order = options.order;
    fields.read("layer", order.layer);
    fields.read("depth", order.depth);
    fields.read("sortOffset", order.sortOffset);
    fields.read("visibility", order.visibility);
    fields.read("blend", order.blend);
    fields.read("material", order.material);
    fields.read("emission", order.emission);
    fields.read("unshaded", order.unshaded);
    fields.read("lightMask", order.lightMask);
    fields.read("lifetime", options.lifetime);
    fields.read("minDistance", options.minDistance);
    fields.read("maxPoints", options.maxPoints);
    fields.read("widthStart", options.widthStart);
    fields.read("widthEnd", options.widthEnd);
    if (lua_getfield(L, index, "widthCurve") != LUA_TNIL) {
        readCurve(L, "widthCurve", options.widthCurve);
    }

    lua_pop(L, 1);
    fields.read("colors", options.colors);
    fields.read("colorTimes", options.colorTimes);
    fields.read("texture", options.texture);
    return options;
}

int Particles2DBinding::newTrail(lua_State* L) {
    const auto trail = std::make_shared<haylen::particles2d::Trail2D>(readTrailOptions(L, 1, {}));
    lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>().track(trail);
    lua::Userdata::emplace<haylen::particles2d::Trail2D>(L, trail);
    return 1;
}

int Particles2DBinding::emitterConfigure(lua_State* L) {
    haylen::particles2d::ParticleEmitter2D& emitter = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1);
    emitter.setConfig(readConfig(L, 2, emitter.getConfig(), {}));
    return 0;
}

int Particles2DBinding::emitterConfig(lua_State* L) {
    pushConfig(L, lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).getConfig());
    return 1;
}

int Particles2DBinding::emitterPositions(lua_State* L) {
    const std::span<const haylen::math::Vec2> positions = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).getPositions();
    lua::Stack::push(L, std::vector<haylen::math::Vec2>(positions.begin(), positions.end()));
    return 1;
}

// Copies `x` and `y` of every live particle into a float buffer with `readPositions(buffer[, first])` and returns how many particles fit.
int Particles2DBinding::emitterReadPositions(lua_State* L) {
    const std::span<const haylen::math::Vec2> positions = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).getPositions();
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues();
    const lua_Integer first = luaL_optinteger(L, 3, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 3, "the first position is outside the buffer");
    const std::span<float> target = values.subspan(static_cast<std::size_t>(first - 1));
    const std::size_t count = std::min(positions.size(), target.size() / 2);
    for (std::size_t index = 0; index < count; ++index) {
        target[index * 2] = positions[index].x;
        target[index * 2 + 1] = positions[index].y;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(count));
    return 1;
}

int Particles2DBinding::emitterUpdate(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).update(lua::Stack::read<float>(L, 2), lua::Runtime::getEngine(L).getJobs());
    return 0;
}

int Particles2DBinding::emitterRestart(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).restart();
    return 0;
}

int Particles2DBinding::emitterCycleTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).getCycleTime());
    return 1;
}

int Particles2DBinding::emitterDraw(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>());
    return 0;
}

// A burst is an effect that a rollback cannot take back, so the steps that the snapshots play again hold it, as the audio holds the sounds that start in them.
int Particles2DBinding::emitterBurst(lua_State* L) {
    haylen::particles2d::ParticleEmitter2D& emitter = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1);
    const std::size_t count = lua::Stack::read<std::size_t>(L, 2);
    if (lua::Runtime::getEngine(L).getSnapshots().isResimulating()) {
        return 0;
    }

    emitter.burst(count);
    return 0;
}

int Particles2DBinding::emitterClear(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).clear();
    return 0;
}

int Particles2DBinding::emitterDrawnArea(lua_State* L) {
    const std::optional<haylen::math::Rect2D> area = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).getDrawnArea();
    if (area) {
        lua::Stack::push(L, *area);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int Particles2DBinding::emitterCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).getCount());
    return 1;
}

int Particles2DBinding::emitterSimulation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).getSimulation());
    return 1;
}

int Particles2DBinding::emitterAlive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).isAlive());
    return 1;
}

// Describes the live particle at an index from 1 to the count as `{x, y, vx, vy, age, lifetime, width, height, rotation, flipHorizontal, flipVertical, color, source}`.
int Particles2DBinding::emitterParticle(lua_State* L) {
    const haylen::particles2d::ParticleEmitter2D& emitter = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= emitter.getCount(), 2, "the emitter has no live particle at this index");
    const haylen::particles2d::ParticleEmitter2D::Particle particle = emitter.getParticle(static_cast<std::size_t>(index - 1));
    lua_createtable(L, 0, 13);
    setValue(L, "x", particle.position.x);
    setValue(L, "y", particle.position.y);
    setValue(L, "vx", particle.velocity.x);
    setValue(L, "vy", particle.velocity.y);
    setValue(L, "age", particle.age);
    setValue(L, "lifetime", particle.lifetime);
    setValue(L, "width", particle.sprite.size.x);
    setValue(L, "height", particle.sprite.size.y);
    setValue(L, "rotation", particle.sprite.rotation);
    setValue(L, "flipHorizontal", particle.sprite.flip.horizontal);
    setValue(L, "flipVertical", particle.sprite.flip.vertical);
    setValue(L, "color", particle.sprite.color);
    setValue(L, "source", particle.sprite.source);
    return 1;
}

// Attractors count from 1 like the list of the options.
int Particles2DBinding::emitterSetAttractor(lua_State* L) {
    haylen::particles2d::ParticleEmitter2D& emitter = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= emitter.getConfig().attractors.size(), 2, "the emitter has no attractor at this index");
    emitter.setAttractor(static_cast<std::size_t>(index - 1), {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)});
    return 0;
}

int Particles2DBinding::emitterSetShapePoints(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1).setShapePoints(lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2));
    return 0;
}

// The emitter keeps the world in its user value, so the world lives as long as the emitter collides with it.
int Particles2DBinding::emitterSetCollisionWorld(lua_State* L) {
    haylen::particles2d::ParticleEmitter2D& emitter = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1);
    if (lua_isnoneornil(L, 2)) {
        emitter.setCollisionWorld(nullptr);
        return 0;
    }

    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 2);
    std::uint32_t mask = ~std::uint32_t{0};
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kFilterFields});
        if (lua_getfield(L, 3, "mask") != LUA_TNIL) {
            mask = lua::physics2d::CollisionShape2DBinding::readCategories(L, -1, "the world collision of an emitter", "mask");
        }

        lua_pop(L, 1);
    }

    emitter.setCollisionWorld(world, {.mask = mask});
    return 0;
}

// Sets the distance field that a collision of the type `field` reads with `emitter:setCollisionField(field)`, or none with `nil`.
int Particles2DBinding::emitterSetCollisionField(lua_State* L) {
    haylen::particles2d::ParticleEmitter2D& emitter = lua::Userdata::check<haylen::particles2d::ParticleEmitter2D>(L, 1);
    if (lua_isnoneornil(L, 2)) {
        emitter.setCollisionField(nullptr);
        return 0;
    }

    emitter.setCollisionField(lua::Userdata::checkShared<haylen::graphics2d::DistanceField2D>(L, 2));
    return 0;
}

int Particles2DBinding::effectTexturePath(lua_State* L) {
    const haylen::particles2d::ParticleEffect2D& effect = lua::Userdata::check<haylen::particles2d::ParticleEffect2D>(L, 1);
    if (effect.isComposite()) {
        lua_pushnil(L);
    } else {
        lua::Stack::push(L, effect.files.texture);
    }

    return 1;
}

int Particles2DBinding::effectConfig(lua_State* L) {
    const haylen::particles2d::ParticleEffect2D& effect = lua::Userdata::check<haylen::particles2d::ParticleEffect2D>(L, 1);
    if (effect.isComposite()) {
        lua_pushnil(L);
    } else {
        pushConfig(L, effect.config);
    }

    return 1;
}

int Particles2DBinding::effectComposite(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleEffect2D>(L, 1).isComposite());
    return 1;
}

// Lists the emitters of a composite effect as `{name, offset, scale, texturePath, config}`.
int Particles2DBinding::effectParts(lua_State* L) {
    const haylen::particles2d::ParticleEffect2D& effect = lua::Userdata::check<haylen::particles2d::ParticleEffect2D>(L, 1);
    lua_createtable(L, static_cast<int>(effect.parts.size()), 0);
    for (std::size_t index = 0; index < effect.parts.size(); ++index) {
        const haylen::particles2d::ParticleEffect2D::Part& part = effect.parts[index];
        lua_createtable(L, 0, 5);
        setValue(L, "name", part.name);
        setValue(L, "offset", part.offset);
        setValue(L, "scale", part.scale);
        setValue(L, "texturePath", part.files.texture);
        pushConfig(L, part.config);
        lua_setfield(L, -2, "config");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Particles2DBinding::systemUpdate(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).update(lua::Stack::read<float>(L, 2), lua::Runtime::getEngine(L).getJobs());
    return 0;
}

int Particles2DBinding::systemDraw(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>());
    return 0;
}

int Particles2DBinding::systemRestart(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).restart();
    return 0;
}

int Particles2DBinding::systemClear(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).clear();
    return 0;
}

int Particles2DBinding::systemEmitter(lua_State* L) {
    const std::shared_ptr<haylen::particles2d::ParticleEmitter2D> emitter = lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).findEmitter(lua::Stack::read<std::string_view>(L, 2));
    if (!emitter) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::particles2d::ParticleEmitter2D>(L, emitter);
    return 1;
}

int Particles2DBinding::systemEmitters(lua_State* L) {
    const haylen::particles2d::ParticleSystem2D& system = lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1);
    lua_createtable(L, static_cast<int>(system.getEmitterCount()), 0);
    for (std::size_t index = 0; index < system.getEmitterCount(); ++index) {
        lua::Userdata::emplace<haylen::particles2d::ParticleEmitter2D>(L, system.getEmitter(index));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Particles2DBinding::systemDrawnArea(lua_State* L) {
    const std::optional<haylen::math::Rect2D> area = lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).getDrawnArea();
    if (area) {
        lua::Stack::push(L, *area);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int Particles2DBinding::systemCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).getCount());
    return 1;
}

int Particles2DBinding::systemAlive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).isAlive());
    return 1;
}

int Particles2DBinding::systemEmitting(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).isEmitting());
    return 1;
}

int Particles2DBinding::systemSetEmitting(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::ParticleSystem2D>(L, 1).setEmitting(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Particles2DBinding::trailUpdate(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::Trail2D>(L, 1).update(lua::Stack::read<float>(L, 2));
    return 0;
}

int Particles2DBinding::trailDraw(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::Trail2D>(L, 1).draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>());
    return 0;
}

int Particles2DBinding::trailClear(lua_State* L) {
    lua::Userdata::check<haylen::particles2d::Trail2D>(L, 1).clear();
    return 0;
}

int Particles2DBinding::trailConfigure(lua_State* L) {
    haylen::particles2d::Trail2D& trail = lua::Userdata::check<haylen::particles2d::Trail2D>(L, 1);
    trail.setOptions(readTrailOptions(L, 2, trail.getOptions()));
    return 0;
}

void Particles2DBinding::pushTrailOptions(lua_State* L, const haylen::particles2d::Trail2D::Options& options) {
    lua_createtable(L, 0, 12);
    setValue(L, "lifetime", options.lifetime);
    setValue(L, "minDistance", options.minDistance);
    setValue(L, "maxPoints", options.maxPoints);
    setValue(L, "widthStart", options.widthStart);
    setValue(L, "widthEnd", options.widthEnd);
    setValue(L, "widthCurve", options.widthCurve);
    setValue(L, "colors", options.colors);
    setValue(L, "colorTimes", options.colorTimes);

    if (options.texture.isValid()) {
        setValue(L, "texture", options.texture);
    }

    setValue(L, "layer", options.order.layer);
    setValue(L, "depth", options.order.depth);
    setValue(L, "sortOffset", options.order.sortOffset);
    setValue(L, "visibility", options.order.visibility);
    setValue(L, "blend", options.order.blend);

    if (options.order.material.isValid()) {
        setValue(L, "material", options.order.material);
    }

    setValue(L, "emission", options.order.emission);
    setValue(L, "unshaded", options.order.unshaded);
    setValue(L, "lightMask", options.order.lightMask);
}

int Particles2DBinding::trailConfig(lua_State* L) {
    pushTrailOptions(L, lua::Userdata::check<haylen::particles2d::Trail2D>(L, 1).getOptions());
    return 1;
}

int Particles2DBinding::trailCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::Trail2D>(L, 1).getCount());
    return 1;
}

int Particles2DBinding::trailAlive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::Trail2D>(L, 1).isAlive());
    return 1;
}

int Particles2DBinding::shapeCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ImageShape2D>(L, 1).getPoints().size());
    return 1;
}

int Particles2DBinding::shapeWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ImageShape2D>(L, 1).getSize().x);
    return 1;
}

int Particles2DBinding::shapeHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::particles2d::ImageShape2D>(L, 1).getSize().y);
    return 1;
}

int Particles2DBinding::setComponentEffect(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>().setEffect(component, lua::Userdata::checkShared<haylen::particles2d::ParticleEffect2D>(L, 2));
    return 0;
}

// Plays the particles of one emitter with `setEmitter(component, options)`, which take the options of `newEmitter`.
int Particles2DBinding::setComponentEmitter(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const haylen::particles2d::EmitterConfig2D config = readConfig(L, 2, {}, {});
    lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>().setEmitter(component, config);
    return 0;
}

int Particles2DBinding::componentSystem(lua_State* L) {
    std::shared_ptr<haylen::particles2d::ParticleSystem2D> system = lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>().getSystem(lua::Userdata::check<haylen::nodes::Component>(L, 1));
    if (!system) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::particles2d::ParticleSystem2D>(L, std::move(system));
    return 1;
}

int Particles2DBinding::componentEmitter(lua_State* L) {
    std::shared_ptr<haylen::particles2d::ParticleEmitter2D> emitter = lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>().getEmitter(lua::Userdata::check<haylen::nodes::Component>(L, 1));
    if (!emitter) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::particles2d::ParticleEmitter2D>(L, std::move(emitter));
    return 1;
}

// Answers whether the particles that ask for the GPU run on it, with the reason of a fallback and the most particles that an emitter holds there.
int Particles2DBinding::support(lua_State* L) {
    const haylen::particles2d::GpuSimulation2D::Support answer = lua::Runtime::getEngine(L).getService<haylen::particles2d::Particles2DPlugin>().getGpuSimulation()->getSupport();
    lua_createtable(L, 0, 3);
    setValue(L, "state", answer.state);
    setValue(L, "reason", answer.reason);
    setValue(L, "maxParticles", answer.maxParticles);
    return 1;
}

int Particles2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newEmitter", &lua::Binding::native<&newEmitter>},
        {"newSystem", &lua::Binding::native<&newSystem>},
        {"newTrail", &lua::Binding::native<&newTrail>},
        {"support", &lua::Binding::native<&support>},
        {"setEffect", &lua::Binding::native<&setComponentEffect>},
        {"setEmitter", &lua::Binding::native<&setComponentEmitter>},
        {"system", &lua::Binding::native<&componentSystem>},
        {"emitter", &lua::Binding::native<&componentEmitter>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Particles2DBinding::pushEffect(lua_State* L, std::shared_ptr<haylen::particles2d::ParticleEffect2D> effect) {
    lua::Userdata::emplace<haylen::particles2d::ParticleEffect2D>(L, std::move(effect));
}

void Particles2DBinding::pushImageShape(lua_State* L, std::shared_ptr<haylen::particles2d::ImageShape2D> shape) {
    lua::Userdata::emplace<haylen::particles2d::ImageShape2D>(L, std::move(shape));
}

void Particles2DBinding::install(lua_State* L) {
    lua::RegisteredObjects::add<haylen::particles2d::ParticleEffect2D>(L);
    lua::ClassBuilder<haylen::particles2d::ParticleEffect2D>(L).property("texturePath", &lua::Binding::native<&effectTexturePath>).property("config", &lua::Binding::native<&effectConfig>).property("composite", &lua::Binding::native<&effectComposite>).property("parts", &lua::Binding::native<&effectParts>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::particles2d::ParticleEffect2D>>).install();
    lua::ClassBuilder<haylen::particles2d::ImageShape2D>(L).property("count", &lua::Binding::native<&shapeCount>).property("width", &lua::Binding::native<&shapeWidth>).property("height", &lua::Binding::native<&shapeHeight>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::particles2d::ImageShape2D>>).install();
    lua::ClassBuilder<haylen::particles2d::ParticleEmitter2D>(L).function("configure", &lua::Binding::native<&emitterConfigure>).function("positions", &lua::Binding::native<&emitterPositions>).function("readPositions", &lua::Binding::native<&emitterReadPositions>).function("update", &lua::Binding::native<&emitterUpdate>).function("draw", &lua::Binding::native<&emitterDraw>).function("burst", &lua::Binding::native<&emitterBurst>).function("clear", &lua::Binding::native<&emitterClear>).function("restart", &lua::Binding::native<&emitterRestart>).function("particle", &lua::Binding::native<&emitterParticle>).function("setAttractor", &lua::Binding::native<&emitterSetAttractor>).function("setShapePoints", &lua::Binding::native<&emitterSetShapePoints>).function("setCollisionWorld", &lua::Binding::native<&emitterSetCollisionWorld>).function("setCollisionField", &lua::Binding::native<&emitterSetCollisionField>).nestedField<&haylen::particles2d::ParticleEmitter2D::position, &haylen::math::Vec2::x>("x").nestedField<&haylen::particles2d::ParticleEmitter2D::position, &haylen::math::Vec2::y>("y").field<&haylen::particles2d::ParticleEmitter2D::position>("position").field<&haylen::particles2d::ParticleEmitter2D::scale>("scale").field<&haylen::particles2d::ParticleEmitter2D::rotation>("rotation").field<&haylen::particles2d::ParticleEmitter2D::mirrored>("mirrored").field<&haylen::particles2d::ParticleEmitter2D::emitting>("emitting").property("count", &lua::Binding::native<&emitterCount>).property("drawnArea", &lua::Binding::native<&emitterDrawnArea>).property("alive", &lua::Binding::native<&emitterAlive>).property("simulation", &lua::Binding::native<&emitterSimulation>).property("cycleTime", &lua::Binding::native<&emitterCycleTime>).property("config", &lua::Binding::native<&emitterConfig>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::particles2d::ParticleEmitter2D>>).install();
    lua::ClassBuilder<haylen::particles2d::ParticleSystem2D>(L).function("update", &lua::Binding::native<&systemUpdate>).function("draw", &lua::Binding::native<&systemDraw>).function("restart", &lua::Binding::native<&systemRestart>).function("clear", &lua::Binding::native<&systemClear>).function("emitter", &lua::Binding::native<&systemEmitter>).function("emitters", &lua::Binding::native<&systemEmitters>).accessor<&haylen::particles2d::ParticleSystem2D::getX, &haylen::particles2d::ParticleSystem2D::setX>("x").accessor<&haylen::particles2d::ParticleSystem2D::getY, &haylen::particles2d::ParticleSystem2D::setY>("y").accessor<&haylen::particles2d::ParticleSystem2D::getPosition, &haylen::particles2d::ParticleSystem2D::setPosition>("position").accessor<&haylen::particles2d::ParticleSystem2D::getScale, &haylen::particles2d::ParticleSystem2D::setScale>("scale").accessor<&haylen::particles2d::ParticleSystem2D::getRotation, &haylen::particles2d::ParticleSystem2D::setRotation>("rotation").accessor<&haylen::particles2d::ParticleSystem2D::isMirrored, &haylen::particles2d::ParticleSystem2D::setMirrored>("mirrored").property("emitting", &lua::Binding::native<&systemEmitting>, &lua::Binding::native<&systemSetEmitting>).property("count", &lua::Binding::native<&systemCount>).property("drawnArea", &lua::Binding::native<&systemDrawnArea>).property("alive", &lua::Binding::native<&systemAlive>).install();
    lua::ClassBuilder<haylen::particles2d::Trail2D>(L).function("update", &lua::Binding::native<&trailUpdate>).function("draw", &lua::Binding::native<&trailDraw>).function("clear", &lua::Binding::native<&trailClear>).function("configure", &lua::Binding::native<&trailConfigure>).nestedField<&haylen::particles2d::Trail2D::position, &haylen::math::Vec2::x>("x").nestedField<&haylen::particles2d::Trail2D::position, &haylen::math::Vec2::y>("y").field<&haylen::particles2d::Trail2D::position>("position").method<&haylen::particles2d::Trail2D::teleport>("teleport").accessor<&haylen::particles2d::Trail2D::isEmitting, &haylen::particles2d::Trail2D::setEmitting>("emitting").property("count", &lua::Binding::native<&trailCount>).property("alive", &lua::Binding::native<&trailAlive>).property("config", &lua::Binding::native<&trailConfig>).install();
    lua::Binding::preload(L, "haylen.particles2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::particles2d
