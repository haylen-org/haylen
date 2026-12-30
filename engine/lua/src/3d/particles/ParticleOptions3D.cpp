#include "3d/particles/ParticleOptions3D.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/particles/MeshShape3DBinding.hpp"
#include "3d/particles/ParticleEffect3DBinding.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "particles/ModuleNames.hpp"

namespace haylen::lua {

using CountRange = haylen::particles3d::EmitterConfig3D::CountRange;

void Converter<CountRange>::push(lua_State* L, CountRange value) {
    lua_createtable(L, 2, 0);
    Stack::push(L, value.min);
    lua_rawseti(L, -2, 1);
    Stack::push(L, value.max);
    lua_rawseti(L, -2, 2);
}

CountRange Converter<CountRange>::read(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        const auto count = Stack::read<std::size_t>(L, index);
        return {count, count};
    }

    const std::vector<std::size_t> pair = Stack::read<std::vector<std::size_t>>(L, index);
    if (pair.size() != 2) {
        luaL_argerror(L, index, "a count needs an integer or the pair {min, max}");
    }

    return {pair[0], pair[1]};
}

} // namespace haylen::lua

namespace haylen::lua::particles3d {

using haylen::math::EasingCurve;

ParticleOptions3D::Config ParticleOptions3D::readConfig(lua_State* L, int index, Config config, lua::Table::FieldNames extra) {
    luaL_checktype(L, index, LUA_TTABLE);
    readFields(L, index, config, {.table = lua_topointer(L, index)}, {extra});
    return config;
}

ParticleOptions3D::TrailOptions ParticleOptions3D::readTrail(lua_State* L, int index, TrailOptions options) {
    luaL_checktype(L, index, LUA_TTABLE);
    readFields(L, index, options, {.table = lua_topointer(L, index)});
    return options;
}

template <typename T> void ParticleOptions3D::readFields(lua_State* L, int index, T& target, const lua::OpenTable& open, std::initializer_list<lua::Table::FieldNames> extra) {
    // clang-format off
    lua::Table::readFields(L, index, kNames<T>, extra, [L, &target, &open](std::string_view key) {
        const auto readField = [&](const auto& field) {
            if (key != field.first) {
                return false;
            }

            readValue(L, key, target.*field.second, open);
            return true;
        };
        std::apply([&readField](const auto&... field) { static_cast<void>((readField(field) || ...)); }, getFields<T>());
    });
    // clang-format on
}

template <typename T> void ParticleOptions3D::readValue(lua_State* L, std::string_view name, T& target, const lua::OpenTable& open) {
    if constexpr (kHasFields<T>) {
        lua::Table::requireType(L, name, LUA_TTABLE);
        if constexpr (std::is_same_v<T, Config::FrameGrid>) {
            // An emitter without a grid has no columns and rows that a table could keep.
            if (target.columns == 0) {
                target = {.columns = 1, .rows = 1, .count = 0};
            }
        }

        readFields(L, lua_gettop(L), target, open);
    } else {
        lua::Table::readValue(L, name, target);
    }
}

template <typename T> void ParticleOptions3D::readValue(lua_State* L, std::string_view name, std::optional<T>& target, const lua::OpenTable& open) {
    if (!std::is_same_v<T, bool> && lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0) {
        target.reset();
        return;
    }

    T read = target.value_or(T{});
    readValue(L, name, read, open);
    target = std::move(read);
}

template <typename T> void ParticleOptions3D::readValue(lua_State* L, std::string_view name, std::vector<T>& target, const lua::OpenTable& open) {
    if constexpr (std::is_same_v<T, Config::Module>) {
        lua::Table::requireType(L, name, LUA_TTABLE);
        readModules(L, target);
    } else if constexpr (kHasFields<T>) {
        lua::Table::requireType(L, name, LUA_TTABLE);
        const int list = lua_gettop(L);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
        std::vector<T> items(static_cast<std::size_t>(count));
        for (lua_Integer place = 1; place <= count; ++place) {
            lua_rawgeti(L, list, place);
            lua::Table::requireItemType(L, name, place, LUA_TTABLE);
            readItem(L, items[static_cast<std::size_t>(place - 1)], open);
            lua_pop(L, 1);
        }

        target = std::move(items);
    } else {
        lua::Table::readValue(L, name, target);
    }
}

// Curves run for every particle, on worker threads too, so they take the named and described forms and never a Lua function.
void ParticleOptions3D::readValue(lua_State* L, std::string_view name, EasingCurve& target, const lua::OpenTable&) {
    lua::Table::readValue(L, name, target);
    if (target.getKind() == EasingCurve::Kind::Custom) {
        throw std::runtime_error(std::format("The curve \"{}\" takes a curve name or a table, not a function, because it runs for every particle.", name));
    }
}

// The value `false` takes the mesh away, so the particles draw as quads again.
void ParticleOptions3D::readValue(lua_State* L, std::string_view name, haylen::graphics3d::Mesh3D& target, const lua::OpenTable&) {
    if (lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0) {
        target = {};
        return;
    }

    lua::Table::readValue(L, name, target);
}

template <typename T> void ParticleOptions3D::readItem(lua_State* L, T& target, const lua::OpenTable& open) {
    readFields(L, lua_gettop(L), target, open);
}

void ParticleOptions3D::readItem(lua_State* L, Config::SubEmitter& target, const lua::OpenTable& open) {
    const int table = lua_gettop(L);
    readFields(L, table, target, open, {kChildFields});
    target.config = readChild(L, table, "A sub-emitter", open);
}

// Every observer takes its name, its condition and its bound, and each action the keys of what it does alone, so a key that would do nothing is a mistake.
void ParticleOptions3D::readItem(lua_State* L, Observer& target, const lua::OpenTable& open) {
    const int table = lua_gettop(L);
    readRequired(L, table, "condition", "An observer", target.condition);
    readRequired(L, table, "action", "An observer", target.action);
    switch (target.action) {
    case Observer::Action::Emit:
        readFields(L, table, target, open, {kNames<Observer::Emission>, kChildFields});
        readFields(L, table, target.emission, open, {kNames<Observer>, kChildFields});
        target.emission.config = readChild(L, table, "An observer that emits", open);
        break;
    case Observer::Action::Change:
        readFields(L, table, target, open, {kChangeField});
        if (lua_getfield(L, table, "change") == LUA_TNIL) {
            throw std::runtime_error("An observer that changes the emitter needs a table of its new values in \"change\".");
        }

        readValue(L, "change", target.change, open);
        lua_pop(L, 1);
        break;
    case Observer::Action::Sound:
        readFields(L, table, target, open, {kNames<Observer::Sound>});
        readFields(L, table, target.sound, open, {kNames<Observer>});
        break;
    case Observer::Action::Event:
        readFields(L, table, target, open);
        break;
    }
}

template <typename T> void ParticleOptions3D::readRequired(lua_State* L, int table, const char* name, std::string_view subject, T& target) {
    if (lua_getfield(L, table, name) == LUA_TNIL) {
        throw std::runtime_error(std::format("{} needs \"{}\" in its table.", subject, name));
    }

    lua::Table::readValue(L, name, target);
    lua_pop(L, 1);
}

void ParticleOptions3D::readModules(lua_State* L, std::vector<Config::Module>& modules) {
    if (!lua_istable(L, -1)) {
        throw std::runtime_error("The modules of a particle emitter are a list of names or of tables.");
    }

    haylen::lua::particles::ModuleNames::read(L, lua::Runtime::getEngine(L).getService<haylen::particles3d::Particles3DPlugin>(), modules);
}

std::shared_ptr<ParticleOptions3D::Config> ParticleOptions3D::readChild(lua_State* L, int table, std::string_view subject, const lua::OpenTable& open) {
    auto config = std::make_shared<Config>();
    lua_getfield(L, table, "effect");
    if (const auto* effect = lua::Userdata::test<haylen::particles3d::ParticleEffect3D>(L, -1)) {
        if (effect->isComposite()) {
            throw std::runtime_error(std::format("{} needs an effect of one emitter, not a composite effect.", subject));
        }

        *config = effect->config;
    } else if (lua_istable(L, -1)) {
        if (open.holds(L, -1)) {
            throw std::runtime_error(std::format("{} cannot take as its effect an options table that holds it.", subject));
        }

        readFields(L, lua_gettop(L), *config, {.table = lua_topointer(L, -1), .outer = &open});
    } else {
        throw std::runtime_error(std::format("{} needs a \"ParticleEffect3D\" or an options table in \"effect\".", subject));
    }

    lua_pop(L, 1);
    if (lua_getfield(L, table, "overrides") != LUA_TNIL) {
        lua::Table::requireType(L, "overrides", LUA_TTABLE);
        if (open.holds(L, -1)) {
            throw std::runtime_error(std::format("{} cannot take as its overrides an options table that holds it.", subject));
        }

        readFields(L, lua_gettop(L), *config, {.table = lua_topointer(L, -1), .outer = &open});
    }

    lua_pop(L, 1);
    return config;
}

// Every range pushes as a `{min, max}` pair, and an option that is off leaves its key out.
void ParticleOptions3D::pushConfig(lua_State* L, const Config& config) {
    pushFields(L, config);
}

void ParticleOptions3D::pushTrail(lua_State* L, const TrailOptions& options) {
    pushFields(L, options);
}

template <typename T> void ParticleOptions3D::setFields(lua_State* L, const T& value) {
    // clang-format off
    const auto setField = [L, &value](const auto& field) {
        pushValue(L, value.*field.second);
        lua_setfield(L, -2, field.first);
    };
    // clang-format on
    std::apply([&setField](const auto&... field) { (setField(field), ...); }, getFields<T>());
}

template <typename T> void ParticleOptions3D::pushFields(lua_State* L, const T& value) {
    lua_createtable(L, 0, static_cast<int>(kNames<T>.size()));
    setFields(L, value);
}

template <typename T> void ParticleOptions3D::pushValue(lua_State* L, const T& value) {
    if constexpr (kHasFields<T>) {
        pushFields(L, value);
    } else {
        lua::Stack::push(L, value);
    }
}

template <typename T> void ParticleOptions3D::pushValue(lua_State* L, const std::optional<T>& value) {
    if (value) {
        pushValue(L, *value);
    } else {
        lua_pushnil(L);
    }
}

template <typename T> void ParticleOptions3D::pushValue(lua_State* L, const std::vector<T>& values) {
    lua_createtable(L, static_cast<int>(values.size()), 0);
    for (std::size_t index = 0; index < values.size(); ++index) {
        pushValue(L, values[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

void ParticleOptions3D::pushValue(lua_State* L, const haylen::graphics::Texture& value) {
    if (value.isValid()) {
        lua::Stack::push(L, value);
    } else {
        lua_pushnil(L);
    }
}

void ParticleOptions3D::pushValue(lua_State* L, const haylen::graphics3d::Mesh3D& value) {
    if (value.isValid()) {
        lua::Stack::push(L, value);
    } else {
        lua_pushnil(L);
    }
}

void ParticleOptions3D::pushValue(lua_State* L, const Config::FrameGrid& value) {
    if (value.columns > 0) {
        pushFields(L, value);
    } else {
        lua_pushnil(L);
    }
}

void ParticleOptions3D::pushValue(lua_State* L, const Config::Module& value) {
    lua::Stack::push(L, value.name);
}

void ParticleOptions3D::pushValue(lua_State* L, const Config::SubEmitter& value) {
    pushFields(L, value);
    pushConfig(L, *value.config);
    lua_setfield(L, -2, "effect");
}

void ParticleOptions3D::pushValue(lua_State* L, const Observer& value) {
    pushFields(L, value);
    switch (value.action) {
    case Observer::Action::Emit:
        setFields(L, value.emission);
        pushConfig(L, *value.emission.config);
        lua_setfield(L, -2, "effect");
        break;
    case Observer::Action::Change:
        pushFields(L, value.change);
        lua_setfield(L, -2, "change");
        break;
    case Observer::Action::Sound:
        setFields(L, value.sound);
        break;
    case Observer::Action::Event:
        break;
    }
}

} // namespace haylen::lua::particles3d
