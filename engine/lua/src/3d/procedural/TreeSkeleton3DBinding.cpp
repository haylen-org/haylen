#include "3d/procedural/TreeSkeleton3DBinding.hpp"

#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/procedural/Procedural3DBinding.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Random.hpp"
#include "math/MathBinding.hpp"

namespace haylen::lua::procedural3d {

using haylen::procedural3d::LSystem3D;
using haylen::procedural3d::SpaceColonization3D;
using haylen::procedural3d::TreeMesher3D;
using haylen::procedural3d::TreeSkeleton3D;

TreeSkeleton3D TreeSkeleton3DBinding::Crown::grow(haylen::math::Random& random) const {
    SpaceColonization3D::Options filled = options;
    filled.points = points;
    return SpaceColonization3D::grow(filled, random);
}

bool TreeSkeleton3DBinding::readThickness(lua_State* L, const lua::Options& fields, TreeSkeleton3D::Thickness& thickness) {
    if (!fields.push("thickness")) {
        return false;
    }

    lua::Table::requireType(L, "thickness", LUA_TTABLE);
    const lua::Options wood(L, lua_gettop(L), {kThicknessFields});
    wood.read("tipRadius", thickness.tipRadius);
    wood.read("exponent", thickness.exponent);
    wood.read("taper", thickness.taper);
    lua_pop(L, 1);
    return true;
}

LSystem3D::Options TreeSkeleton3DBinding::readSystem(lua_State* L, std::span<const std::string_view> extra) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kSystemFields, kRandomFields, extra});
    LSystem3D::Options options;
    fields.read("axiom", options.axiom);
    fields.read("rounds", options.rounds);
    fields.read("angle", options.angle);
    fields.read("step", options.step);
    fields.read("lengthScale", options.lengthScale);
    fields.read("angleVariation", options.angleVariation);
    fields.read("stepVariation", options.stepVariation);
    fields.read("bend", options.bend);
    readThickness(L, fields, options.thickness);

    // The rules of one symbol keep the order of their list, and those of two symbols never meet, so the order in which Lua walks the table changes nothing.
    if (fields.push("rules")) {
        lua::Table::requireType(L, "rules", LUA_TTABLE);
        const int rules = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, rules) != 0) {
            readRule(L, options.rules);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    return options;
}

void TreeSkeleton3DBinding::readRule(lua_State* L, std::vector<LSystem3D::Rule>& rules) {
    const int value = lua_gettop(L);
    std::size_t length = 0;
    const char* symbol = lua_type(L, value - 1) == LUA_TSTRING ? lua_tolstring(L, value - 1, &length) : nullptr;
    if (length != 1) {
        throw std::invalid_argument("The keys of \"rules\" are symbols of one character, such as \"F\".");
    }
    if (lua_type(L, value) == LUA_TSTRING) {
        rules.push_back({.symbol = *symbol, .text = lua::Stack::read<std::string>(L, value)});
        return;
    }

    lua::Table::requireType(L, "rules", LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, value));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, value, item);
        lua::Table::requireItemType(L, "rules", item, LUA_TTABLE);
        const lua::Options fields(L, lua_gettop(L), {kRuleFields});
        LSystem3D::Rule rule{.symbol = *symbol};
        fields.read("text", rule.text);
        fields.read("weight", rule.weight);
        rules.push_back(std::move(rule));
        lua_pop(L, 1);
    }
}

TreeSkeleton3DBinding::Crown TreeSkeleton3DBinding::readCrown(lua_State* L, std::span<const std::string_view> extra) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kColonizationFields, kRandomFields, extra});
    Crown crown;
    SpaceColonization3D::Options& options = crown.options;
    fields.read("crown", options.crown);
    fields.read("shape", options.shape);
    fields.read("pointCount", options.pointCount);
    fields.read("points", crown.points);
    fields.read("root", options.root);
    fields.read("segmentLength", options.segmentLength);
    fields.read("influenceDistance", options.influenceDistance);
    fields.read("killDistance", options.killDistance);
    fields.read("lift", options.lift);
    readThickness(L, fields, options.thickness);
    return crown;
}

TreeMesher3D::Options TreeSkeleton3DBinding::readMesh(lua_State* L, std::span<const std::string_view> extra) {
    TreeMesher3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kMeshFields, kRandomFields, extra});
    if (!fields) {
        return options;
    }

    fields->read("sides", options.sides);
    fields->read("minRadius", options.minRadius);
    fields->read("barkLength", options.barkLength);
    if (fields->push("leaves")) {
        lua::Table::requireType(L, "leaves", LUA_TTABLE);
        const lua::Options cards(L, lua_gettop(L), {kLeavesFields});
        TreeMesher3D::Leaves& leaves = options.leaves.emplace(TreeMesher3D::Leaves{});
        cards.read("size", leaves.size);
        cards.read("spacing", leaves.spacing);
        cards.read("maxRadius", leaves.maxRadius);
        cards.read("tilt", leaves.tilt);
        cards.read("variation", leaves.variation);
        cards.read("cards", leaves.cards);
        cards.read("roundness", leaves.roundness);
        lua_pop(L, 1);
    }
    return options;
}

std::uint32_t TreeSkeleton3DBinding::toPlace(lua_Integer number, std::string_view field) {
    if (number < 1 || number > static_cast<lua_Integer>(TreeSkeleton3D::kMaxNodes)) {
        throw std::invalid_argument(std::format("The option \"{}\" is the number of a node, from 1 for the first one, not {}.", field, number));
    }
    return static_cast<std::uint32_t>(number - 1);
}

int TreeSkeleton3DBinding::pushTree(lua_State* L, TreeSkeleton3D tree) {
    lua::Userdata::emplace<TreeSkeleton3D>(L, std::make_shared<TreeSkeleton3D>(std::move(tree)));
    return 1;
}

int TreeSkeleton3DBinding::newTreeSkeleton(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kTreeFields});
    TreeSkeleton3D tree;

    // clang-format off
    Procedural3DBinding::readTables(L, fields, "nodes", [L, &tree](int index) {
        const lua::Options node(L, index, {kNodeFields});
        TreeSkeleton3D::Node& added = tree.nodes.emplace_back();
        lua_Integer parent = 0;
        node.read("position", added.position);
        node.read("parent", parent);
        node.read("radius", added.radius);
        added.parent = parent == 0 ? TreeSkeleton3D::kNoParent : toPlace(parent, "parent");
    });
    Procedural3DBinding::readTables(L, fields, "leaves", [L, &tree](int index) {
        const lua::Options leaf(L, index, {kLeafFields});
        TreeSkeleton3D::Leaf& added = tree.leaves.emplace_back();
        lua_Integer node = 0;
        leaf.read("node", node);
        leaf.read("direction", added.direction);
        added.node = toPlace(node, "node");
    });
    // clang-format on

    tree.validate();
    TreeSkeleton3D::Thickness thickness;
    if (readThickness(L, fields, thickness)) {
        tree.thicken(thickness);
    }
    return pushTree(L, std::move(tree));
}

int TreeSkeleton3DBinding::lSystem(lua_State* L) {
    const LSystem3D::Options options = readSystem(L, {});
    haylen::math::Random local(0);
    return pushTree(L, LSystem3D::grow(options, lua::math::MathBinding::readGenerator(L, 1, local)));
}

int TreeSkeleton3DBinding::lSystemAsync(lua_State* L) {
    LSystem3D::Options options = readSystem(L, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    return lua::AsyncJob::share<TreeSkeleton3D>(L, 1, "procedural3d.lSystemAsync", [options = std::move(options), random]() mutable { return LSystem3D::grow(options, random); });
}

int TreeSkeleton3DBinding::spaceColonization(lua_State* L) {
    const Crown crown = readCrown(L, {});
    haylen::math::Random local(0);
    return pushTree(L, crown.grow(lua::math::MathBinding::readGenerator(L, 1, local)));
}

int TreeSkeleton3DBinding::spaceColonizationAsync(lua_State* L) {
    Crown crown = readCrown(L, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    return lua::AsyncJob::share<TreeSkeleton3D>(L, 1, "procedural3d.spaceColonizationAsync", [crown = std::move(crown), random]() mutable { return crown.grow(random); });
}

// Builds the bark and the leaves with `skeleton:mesh([{sides, minRadius, barkLength, leaves, seed, random}])`.
int TreeSkeleton3DBinding::mesh(lua_State* L) {
    const TreeSkeleton3D& tree = lua::Userdata::check<TreeSkeleton3D>(L, 1);
    const TreeMesher3D::Options options = readMesh(L, {});
    haylen::math::Random local(0);
    haylen::math::Random& random = lua_istable(L, 2) ? lua::math::MathBinding::readGenerator(L, 2, local) : local;
    Procedural3DBinding::pushMesh(L, Procedural3DBinding::makeMesh(TreeMesher3D::build(tree, options, random)));
    return 1;
}

int TreeSkeleton3DBinding::meshAsync(lua_State* L) {
    std::shared_ptr<TreeSkeleton3D> tree = lua::Userdata::checkShared<TreeSkeleton3D>(L, 1);
    const TreeMesher3D::Options options = readMesh(L, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua_istable(L, 2) ? lua::math::MathBinding::readGenerator(L, 2, local) : local;
    return lua::AsyncJob::run(L, 2, "procedural3d.meshAsync", [tree = std::move(tree), options, random]() mutable { return Procedural3DBinding::makeMesh(TreeMesher3D::build(*tree, options, random)); }, &Procedural3DBinding::pushMesh);
}

// Lists the pieces of wood at least as thick as the smallest radius, such as for the capsules of a body, with `skeleton:segments([{minRadius}])`.
int TreeSkeleton3DBinding::segments(lua_State* L) {
    const TreeSkeleton3D& tree = lua::Userdata::check<TreeSkeleton3D>(L, 1);
    float minRadius = 0.0F;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSegmentFields})) {
        fields->read("minRadius", minRadius);
    }

    lua_newtable(L);
    lua_Integer count = 0;
    for (const TreeSkeleton3D::Node& node : tree.nodes) {
        if (node.parent == TreeSkeleton3D::kNoParent || node.radius < minRadius) {
            continue;
        }

        lua_createtable(L, 0, 4);
        lua::Stack::push(L, tree.nodes[node.parent].position);
        lua_setfield(L, -2, "from");
        lua::Stack::push(L, node.position);
        lua_setfield(L, -2, "to");
        lua::Stack::push(L, tree.nodes[node.parent].radius);
        lua_setfield(L, -2, "fromRadius");
        lua::Stack::push(L, node.radius);
        lua_setfield(L, -2, "toRadius");
        lua_rawseti(L, -2, ++count);
    }
    return 1;
}

int TreeSkeleton3DBinding::nodeCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<TreeSkeleton3D>(L, 1).nodes.size()));
    return 1;
}

int TreeSkeleton3DBinding::leafCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<TreeSkeleton3D>(L, 1).leaves.size()));
    return 1;
}

int TreeSkeleton3DBinding::box(lua_State* L) {
    const TreeSkeleton3D& tree = lua::Userdata::check<TreeSkeleton3D>(L, 1);
    haylen::math::Box3D bounds;
    for (std::size_t node = 0; node < tree.nodes.size(); ++node) {
        const haylen::math::Vec3 position = tree.nodes[node].position;
        bounds = node == 0 ? haylen::math::Box3D{position, position} : bounds.merged(position);
    }
    lua::Stack::push(L, bounds);
    return 1;
}

void TreeSkeleton3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newTreeSkeleton", &lua::Binding::native<&newTreeSkeleton>},
        {"lSystem", &lua::Binding::native<&lSystem>},
        {"lSystemAsync", &lua::Binding::native<&lSystemAsync>},
        {"spaceColonization", &lua::Binding::native<&spaceColonization>},
        {"spaceColonizationAsync", &lua::Binding::native<&spaceColonizationAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void TreeSkeleton3DBinding::install(lua_State* L) {
    lua::ClassBuilder<TreeSkeleton3D>(L).function("mesh", &lua::Binding::native<&mesh>).function("meshAsync", &lua::Binding::native<&meshAsync>).function("segments", &lua::Binding::native<&segments>).property("nodeCount", &lua::Binding::native<&nodeCount>).property("leafCount", &lua::Binding::native<&leafCount>).property("box", &lua::Binding::native<&box>).install();
}

} // namespace haylen::lua::procedural3d
