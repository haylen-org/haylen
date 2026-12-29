#include "2d/physics/CollisionShape2DBinding.hpp"

#include <array>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>
#include <vector>

#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics2d {

using haylen::physics2d::CollisionShape2D;

void CollisionShape2DBinding::push(lua_State* L, std::shared_ptr<const CollisionShape2D> shape) {
    lua::Userdata::emplace<const CollisionShape2D>(L, std::move(shape));
}

const std::shared_ptr<const CollisionShape2D>& CollisionShape2DBinding::check(lua_State* L, int index) {
    return lua::Userdata::checkShared<const CollisionShape2D>(L, index);
}

haylen::physics2d::CollisionFilter2D CollisionShape2DBinding::readFilter(lua_State* L, int index, const lua::Options& fields, haylen::physics2d::CollisionFilter2D filter) {
    if (lua_getfield(L, index, "category") != LUA_TNIL) {
        filter.category = readCategories(L, -1, "a 2D physics filter", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "mask") != LUA_TNIL) {
        filter.mask = readCategories(L, -1, "a 2D physics filter", "mask");
    }

    lua_pop(L, 1);
    fields.read("group", filter.group);
    return filter;
}

std::uint32_t CollisionShape2DBinding::readBits(lua_State* L, int index, std::string_view subject, std::string_view option) {
    if (lua_type(L, index) == LUA_TSTRING) {
        return lua::Runtime::getEngine(L).getService<haylen::physics2d::Physics2DPlugin>().getCategories().getBit(lua_tostring(L, index));
    }

    int whole = 0;
    const lua_Integer bits = lua_tointegerx(L, index, &whole);
    if (whole == 0 || bits < 0 || bits > static_cast<lua_Integer>(std::numeric_limits<std::uint32_t>::max())) {
        throw std::invalid_argument(std::format("The option \"{}\" of {} takes the names of categories or whole numbers of 32 bits.", option, subject));
    }

    return static_cast<std::uint32_t>(bits);
}

std::uint32_t CollisionShape2DBinding::readCategories(lua_State* L, int index, std::string_view subject, std::string_view option) {
    const int value = lua_absindex(L, index);
    if (lua_type(L, value) != LUA_TTABLE) {
        return readBits(L, value, subject, option);
    }

    std::uint32_t bits = 0;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, value));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, value, item);
        bits |= readBits(L, -1, subject, option);
        lua_pop(L, 1);
    }

    return bits;
}

haylen::physics2d::PhysicsMaterial2D CollisionShape2DBinding::readMaterial(const lua::Options& fields, haylen::physics2d::PhysicsMaterial2D material) {
    fields.read("density", material.density);
    fields.read("friction", material.friction);
    fields.read("restitution", material.restitution);
    fields.read("rollingResistance", material.rollingResistance);
    fields.read("tangentSpeed", material.tangentSpeed);
    fields.read("oneWay", material.oneWay);
    return material;
}

bool CollisionShape2DBinding::hasAnyField(lua_State* L, int index, std::span<const std::string_view> names) {
    for (const std::string_view name : names) {
        lua_pushlstring(L, name.data(), name.size());
        const bool found = lua_rawget(L, index) != LUA_TNIL;
        lua_pop(L, 1);
        if (found) {
            return true;
        }
    }

    return false;
}

CollisionShape2D::Child CollisionShape2DBinding::readChild(lua_State* L, int index, std::shared_ptr<const CollisionShape2D> shape, std::span<const std::string_view> extra) {
    CollisionShape2D::Child child{.shape = std::move(shape)};
    if (lua_isnoneornil(L, index)) {
        return child;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kPlacementFields, kMaterialFields, kFilterFields, extra});
    fields.read("position", child.position);
    fields.read("rotation", child.rotation);
    fields.read("sensor", child.sensor);
    if (hasAnyField(L, index, kMaterialFields)) {
        child.material = readMaterial(fields, {});
    }

    if (hasAnyField(L, index, kFilterFields)) {
        child.filter = readFilter(L, index, fields, {});
    }

    return child;
}

void CollisionShape2DBinding::pushOutline(lua_State* L, const haylen::physics2d::Body2D::Outline& outline) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, outline.points);
    lua_setfield(L, -2, "points");
    lua::Stack::push(L, outline.closed);
    lua_setfield(L, -2, "closed");
}

int CollisionShape2DBinding::make(lua_State* L, CollisionShape2D::Geometry geometry) {
    push(L, CollisionShape2D::make(std::move(geometry)));
    return 1;
}

// Makes a circle around the origin with `newCircle(radius)`.
int CollisionShape2DBinding::newCircle(lua_State* L) {
    return make(L, CollisionShape2D::Circle{.radius = lua::Stack::read<float>(L, 1)});
}

// Makes a box around the origin with `newBox(size)`, whose size is a `Vec2`.
int CollisionShape2DBinding::newBox(lua_State* L) {
    return make(L, CollisionShape2D::Box{.size = lua::Stack::read<haylen::math::Vec2>(L, 1)});
}

// Makes a capsule between the centers of its round ends with `newCapsule(first, second, radius)`.
int CollisionShape2DBinding::newCapsule(lua_State* L) {
    return make(L, CollisionShape2D::Capsule{.first = lua::Stack::read<haylen::math::Vec2>(L, 1), .second = lua::Stack::read<haylen::math::Vec2>(L, 2), .radius = lua::Stack::read<float>(L, 3)});
}

int CollisionShape2DBinding::newSegment(lua_State* L) {
    return make(L, CollisionShape2D::Segment{.first = lua::Stack::read<haylen::math::Vec2>(L, 1), .second = lua::Stack::read<haylen::math::Vec2>(L, 2)});
}

int CollisionShape2DBinding::newPolygon(lua_State* L) {
    return make(L, CollisionShape2D::Polygon{.points = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 1)});
}

// Makes a chain with `newChain(points[, {loop, ghosts}])`, an open one unless `loop` closes it, whose outline goes on with the two ghosts.
int CollisionShape2DBinding::newChain(lua_State* L) {
    CollisionShape2D::Chain chain{.points = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 1)};
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kChainFields});
        fields.read("loop", chain.loop);
        std::optional<std::vector<haylen::math::Vec2>> ghosts;
        fields.read("ghosts", ghosts);
        if (ghosts) {
            if (ghosts->size() != 2) {
                throw std::invalid_argument("The \"ghosts\" of a physics chain are two points, the one before its first point and the one after its last.");
            }

            chain.ghosts = CollisionShape2D::Chain::Ghosts{.before = ghosts->front(), .after = ghosts->back()};
        }
    }

    return make(L, std::move(chain));
}

// Makes a compound with `newCompound(children)`, whose children are tables `{shape, position, rotation, sensor}` that may give a material or a filter of their own with the keys of body options.
int CollisionShape2DBinding::newCompound(lua_State* L) {
    return make(L, CollisionShape2D::Compound{.children = readChildren(L, 1)});
}

std::vector<CollisionShape2D::Child> CollisionShape2DBinding::readChildren(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, index));
    std::vector<CollisionShape2D::Child> children;
    children.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        lua::Table::requireItemType(L, "children", static_cast<lua_Integer>(item), LUA_TTABLE);
        const int entry = lua_gettop(L);
        lua_getfield(L, entry, "shape");
        std::shared_ptr<const CollisionShape2D> shape = check(L, -1);
        lua_pop(L, 1);
        children.push_back(readChild(L, entry, std::move(shape), kShapeFields));
        lua_pop(L, 1);
    }

    return children;
}

int CollisionShape2DBinding::getKind(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getKind());
    return 1;
}

// Reads the radius of a circle or a capsule.
int CollisionShape2DBinding::getRadius(lua_State* L) {
    const CollisionShape2D::Geometry& geometry = check(L, 1)->getGeometry();
    if (const auto* circle = std::get_if<CollisionShape2D::Circle>(&geometry)) {
        lua::Stack::push(L, circle->radius);
        return 1;
    }

    if (const auto* capsule = std::get_if<CollisionShape2D::Capsule>(&geometry)) {
        lua::Stack::push(L, capsule->radius);
        return 1;
    }

    throw std::runtime_error("Only circles and capsules have a radius.");
}

int CollisionShape2DBinding::getSize(lua_State* L) {
    const auto* box = std::get_if<CollisionShape2D::Box>(&check(L, 1)->getGeometry());
    if (box == nullptr) {
        throw std::runtime_error("Only boxes have a size.");
    }

    lua::Stack::push(L, box->size);
    return 1;
}

// Reads the first end of a capsule or a segment.
int CollisionShape2DBinding::getFirst(lua_State* L) {
    const CollisionShape2D::Geometry& geometry = check(L, 1)->getGeometry();
    if (const auto* capsule = std::get_if<CollisionShape2D::Capsule>(&geometry)) {
        lua::Stack::push(L, capsule->first);
        return 1;
    }

    if (const auto* segment = std::get_if<CollisionShape2D::Segment>(&geometry)) {
        lua::Stack::push(L, segment->first);
        return 1;
    }

    throw std::runtime_error("Only capsules and segments have ends.");
}

int CollisionShape2DBinding::getSecond(lua_State* L) {
    const CollisionShape2D::Geometry& geometry = check(L, 1)->getGeometry();
    if (const auto* capsule = std::get_if<CollisionShape2D::Capsule>(&geometry)) {
        lua::Stack::push(L, capsule->second);
        return 1;
    }

    if (const auto* segment = std::get_if<CollisionShape2D::Segment>(&geometry)) {
        lua::Stack::push(L, segment->second);
        return 1;
    }

    throw std::runtime_error("Only capsules and segments have ends.");
}

// Reads the points of a polygon or a chain as they were given.
int CollisionShape2DBinding::getPoints(lua_State* L) {
    const CollisionShape2D::Geometry& geometry = check(L, 1)->getGeometry();
    if (const auto* polygon = std::get_if<CollisionShape2D::Polygon>(&geometry)) {
        lua::Stack::push(L, polygon->points);
        return 1;
    }

    if (const auto* chain = std::get_if<CollisionShape2D::Chain>(&geometry)) {
        lua::Stack::push(L, chain->points);
        return 1;
    }

    throw std::runtime_error("Only polygons and chains have points.");
}

int CollisionShape2DBinding::isLoop(lua_State* L) {
    const auto* chain = std::get_if<CollisionShape2D::Chain>(&check(L, 1)->getGeometry());
    if (chain == nullptr) {
        throw std::runtime_error("Only chains close into a loop.");
    }

    lua::Stack::push(L, chain->loop);
    return 1;
}

// Lists the points that the outline of an open chain goes on with before its first point and after its last, or nothing.
int CollisionShape2DBinding::getGhosts(lua_State* L) {
    const auto* chain = std::get_if<CollisionShape2D::Chain>(&check(L, 1)->getGeometry());
    if (chain == nullptr || !chain->ghosts) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, std::vector{chain->ghosts->before, chain->ghosts->after});
    return 1;
}

// Lists the convex pieces of a polygon, each a list of points, and nothing for the other kinds.
int CollisionShape2DBinding::getPieces(lua_State* L) {
    const std::vector<std::vector<haylen::math::Vec2>>& pieces = check(L, 1)->getPieces();
    lua_createtable(L, static_cast<int>(pieces.size()), 0);
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        lua::Stack::push(L, pieces[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Lists the children of a compound as the tables that `newCompound` takes.
int CollisionShape2DBinding::getChildren(lua_State* L) {
    const auto* compound = std::get_if<CollisionShape2D::Compound>(&check(L, 1)->getGeometry());
    if (compound == nullptr) {
        throw std::runtime_error("Only compounds have children.");
    }

    lua_createtable(L, static_cast<int>(compound->children.size()), 0);
    for (std::size_t index = 0; index < compound->children.size(); ++index) {
        pushChild(L, compound->children[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void CollisionShape2DBinding::pushChild(lua_State* L, const CollisionShape2D::Child& child) {
    lua_createtable(L, 0, 4);
    push(L, child.shape);
    lua_setfield(L, -2, "shape");
    lua::Stack::push(L, child.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, child.rotation);
    lua_setfield(L, -2, "rotation");
    if (child.sensor.has_value()) {
        lua::Stack::push(L, *child.sensor);
        lua_setfield(L, -2, "sensor");
    }

    if (child.material.has_value()) {
        pushMaterial(L, *child.material);
    }

    if (child.filter.has_value()) {
        pushFilter(L, *child.filter);
    }
}

// Sets the keys of a material on the table at the top of the stack.
void CollisionShape2DBinding::pushMaterial(lua_State* L, const haylen::physics2d::PhysicsMaterial2D& material) {
    lua::Stack::push(L, material.density);
    lua_setfield(L, -2, "density");
    lua::Stack::push(L, material.friction);
    lua_setfield(L, -2, "friction");
    lua::Stack::push(L, material.restitution);
    lua_setfield(L, -2, "restitution");
    lua::Stack::push(L, material.rollingResistance);
    lua_setfield(L, -2, "rollingResistance");
    lua::Stack::push(L, material.tangentSpeed);
    lua_setfield(L, -2, "tangentSpeed");
    if (material.oneWay.has_value()) {
        lua::Stack::push(L, *material.oneWay);
        lua_setfield(L, -2, "oneWay");
    }
}

// Sets the keys of a filter on the table at the top of the stack.
void CollisionShape2DBinding::pushFilter(lua_State* L, const haylen::physics2d::CollisionFilter2D& filter) {
    lua::Stack::push(L, static_cast<lua_Integer>(filter.category));
    lua_setfield(L, -2, "category");
    lua::Stack::push(L, static_cast<lua_Integer>(filter.mask));
    lua_setfield(L, -2, "mask");
    lua::Stack::push(L, filter.group);
    lua_setfield(L, -2, "group");
}

void CollisionShape2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newCircle", &lua::Binding::native<&newCircle>},
        {"newBox", &lua::Binding::native<&newBox>},
        {"newCapsule", &lua::Binding::native<&newCapsule>},
        {"newSegment", &lua::Binding::native<&newSegment>},
        {"newPolygon", &lua::Binding::native<&newPolygon>},
        {"newChain", &lua::Binding::native<&newChain>},
        {"newCompound", &lua::Binding::native<&newCompound>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void CollisionShape2DBinding::install(lua_State* L) {
    lua::ClassBuilder<const CollisionShape2D>(L).property("kind", &lua::Binding::native<&getKind>).property("radius", &lua::Binding::native<&getRadius>).property("size", &lua::Binding::native<&getSize>).property("first", &lua::Binding::native<&getFirst>).property("second", &lua::Binding::native<&getSecond>).property("points", &lua::Binding::native<&getPoints>).property("loop", &lua::Binding::native<&isLoop>).property("ghosts", &lua::Binding::native<&getGhosts>).property("pieces", &lua::Binding::native<&getPieces>).property("children", &lua::Binding::native<&getChildren>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<const CollisionShape2D>>).install();
}

} // namespace haylen::lua::physics2d
