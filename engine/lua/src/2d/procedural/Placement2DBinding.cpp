#include "2d/procedural/Placement2DBinding.hpp"

#include <array>
#include <utility>

#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Random.hpp"
#include "math/MathBinding.hpp"

namespace haylen::lua::procedural2d {

// Reads `{kind, center, radius, width, height, points, rotation}`, a circle when it names no kind.
haylen::procedural2d::Placement2D::Shape Placement2DBinding::readShape(lua_State* L, int index) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kShapeFields});
    haylen::procedural2d::Placement2D::Shape shape;
    fields.read("kind", shape.kind);
    fields.read("center", shape.center);
    fields.read("radius", shape.radius);
    fields.read("width", shape.size.x);
    fields.read("height", shape.size.y);
    fields.read("points", shape.points);
    fields.read("rotation", shape.rotation);
    return shape;
}

haylen::procedural2d::Placement2D::Options Placement2DBinding::readOptions(lua_State* L, int index, std::span<const std::string_view> extra) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options indexFields(L, index, {kFields, extra});
    haylen::procedural2d::Placement2D::Options options;
    indexFields.read("area", options.area);
    indexFields.read("order", options.order);
    indexFields.read("attempts", options.attempts);

    lua_getfield(L, index, "kinds");
    lua::Table::requireType(L, "kinds", LUA_TTABLE);
    const lua_Integer kinds = luaL_len(L, -1);
    for (lua_Integer place = 1; place <= kinds; ++place) {
        lua_rawgeti(L, -1, place);
        const int kind = lua_gettop(L);
        luaL_checktype(L, kind, LUA_TTABLE);
        const lua::Options kindFields(L, kind, {kKindFields});
        haylen::procedural2d::Placement2D::Kind& entry = options.kinds.emplace_back();
        kindFields.read("count", entry.count);
        kindFields.read("spacing", entry.spacing);
        kindFields.read("margin", entry.margin);
        kindFields.read("rotate", entry.rotate);
        lua_getfield(L, kind, "shape");
        entry.footprint = readShape(L, lua_gettop(L));
        lua_pop(L, 2);
    }

    lua_pop(L, 1);

    if (lua_getfield(L, index, "forbidden") != LUA_TNIL) {
        lua::Table::requireType(L, "forbidden", LUA_TTABLE);
        const lua_Integer count = luaL_len(L, -1);
        for (lua_Integer area = 1; area <= count; ++area) {
            lua_rawgeti(L, -1, area);
            options.forbidden.push_back(readShape(L, lua_gettop(L)));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    return options;
}

void Placement2DBinding::pushResult(lua_State* L, const haylen::procedural2d::Placement2D::Result& result) {
    lua_createtable(L, 0, 2);
    lua_createtable(L, static_cast<int>(result.entities.size()), 0);
    for (std::size_t index = 0; index < result.entities.size(); ++index) {
        const haylen::procedural2d::Placement2D::Entity& entity = result.entities[index];
        lua_createtable(L, 0, 4);
        lua_pushinteger(L, static_cast<lua_Integer>(entity.kind) + 1);
        lua_setfield(L, -2, "kind");
        lua::Stack::push(L, entity.position.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, entity.position.y);
        lua_setfield(L, -2, "y");
        lua::Stack::push(L, entity.rotation);
        lua_setfield(L, -2, "rotation");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "entities");

    lua_createtable(L, static_cast<int>(result.missing.size()), 0);
    for (std::size_t kind = 0; kind < result.missing.size(); ++kind) {
        lua_pushinteger(L, static_cast<lua_Integer>(result.missing[kind]));
        lua_rawseti(L, -2, static_cast<lua_Integer>(kind + 1));
    }

    lua_setfield(L, -2, "missing");
}

int Placement2DBinding::place(lua_State* L) {
    const haylen::procedural2d::Placement2D::Options options = readOptions(L, 1, {});
    haylen::math::Random local(0);
    haylen::math::Random& random = lua::math::MathBinding::readGenerator(L, 1, local);
    pushResult(L, haylen::procedural2d::Placement2D::place(options, random));
    return 1;
}

int Placement2DBinding::placeAsync(lua_State* L) {
    haylen::procedural2d::Placement2D::Options options = readOptions(L, 1, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    // clang-format off
    return lua::AsyncJob::run(L, 1, "procedural2d.placeAsync", [options = std::move(options), random]() mutable {
        return haylen::procedural2d::Placement2D::place(options, random);
    }, [](lua_State* state, const haylen::procedural2d::Placement2D::Result& result) { pushResult(state, result); });
    // clang-format on
}

void Placement2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"place", &lua::Binding::native<&place>},
        {"placeAsync", &lua::Binding::native<&placeAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::procedural2d
