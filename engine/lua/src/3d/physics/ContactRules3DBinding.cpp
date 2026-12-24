#include "3d/physics/ContactRules3DBinding.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/PhysicsWorld3DBinding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::ContactRules3D;

int ContactRules3DBinding::getContactRules(lua_State* L) {
    const ContactRules3D& rules = PhysicsWorld3DBinding::check(L).getContactRules();
    lua_createtable(L, 0, 3);

    lua_createtable(L, static_cast<int>(rules.ignoredCategories.size()), 0);
    for (std::size_t index = 0; index < rules.ignoredCategories.size(); ++index) {
        const ContactRules3D::IgnoredCategories& rule = rules.ignoredCategories[index];
        pushSides(L, rule.first, rule.second);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "ignore");
    lua_createtable(L, static_cast<int>(rules.ignoredGroups.size()), 0);
    for (std::size_t index = 0; index < rules.ignoredGroups.size(); ++index) {
        const ContactRules3D::IgnoredGroups& rule = rules.ignoredGroups[index];
        pushSides(L, rule.first, rule.second);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "ignoreGroups");
    lua_createtable(L, static_cast<int>(rules.materials.size()), 0);
    for (std::size_t index = 0; index < rules.materials.size(); ++index) {
        const ContactRules3D::Material& rule = rules.materials[index];
        pushSides(L, rule.first, rule.second);
        if (rule.friction) {
            lua::Stack::push(L, *rule.friction);
            lua_setfield(L, -2, "friction");
        }

        if (rule.restitution) {
            lua::Stack::push(L, *rule.restitution);
            lua_setfield(L, -2, "restitution");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "materials");
    return 1;
}

// The world checks the rules as a whole before it takes them, so a table with a mistake leaves the rules it had.
int ContactRules3DBinding::setContactRules(lua_State* L) {
    const lua::Options fields(L, 3, {kFields});
    ContactRules3D rules;
    readIgnored(L, 3, rules);
    readGroups(L, 3, rules);
    readMaterials(L, 3, rules);
    PhysicsWorld3DBinding::check(L).setContactRules(std::move(rules));
    return 0;
}

int ContactRules3DBinding::pushList(lua_State* L, int index, const char* field) {
    if (lua_getfield(L, index, field) == LUA_TNIL) {
        lua_pop(L, 1);
        return 0;
    }

    lua::Table::requireType(L, field, LUA_TTABLE);
    return static_cast<int>(lua_rawlen(L, -1));
}

std::uint32_t ContactRules3DBinding::readSide(lua_State* L, int index, const char* side, std::uint32_t fallback) {
    if (lua_getfield(L, index, side) == LUA_TNIL) {
        lua_pop(L, 1);
        return fallback;
    }

    const std::uint32_t categories = Body3DBinding::readCategories(L, -1, kSubject, side);
    lua_pop(L, 1);
    return categories;
}

void ContactRules3DBinding::pushSides(lua_State* L, lua_Integer first, lua_Integer second) {
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, first);
    lua_setfield(L, -2, "first");
    lua::Stack::push(L, second);
    lua_setfield(L, -2, "second");
}

void ContactRules3DBinding::readIgnored(lua_State* L, int index, ContactRules3D& rules) {
    const int count = pushList(L, index, "ignore");
    for (int item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "ignore", item, LUA_TTABLE);
        const int rule = lua_absindex(L, -1);
        const lua::Options sides(L, rule, {kSideFields});
        rules.ignoredCategories.push_back({.first = readSide(L, rule, "first", 0), .second = readSide(L, rule, "second", 0)});
        lua_pop(L, 1);
    }

    if (count > 0) {
        lua_pop(L, 1);
    }
}

void ContactRules3DBinding::readGroups(lua_State* L, int index, ContactRules3D& rules) {
    const int count = pushList(L, index, "ignoreGroups");
    for (int item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "ignoreGroups", item, LUA_TTABLE);
        const lua::Options sides(L, -1, {kSideFields});
        ContactRules3D::IgnoredGroups groups;
        sides.read("first", groups.first);
        sides.read("second", groups.second);
        rules.ignoredGroups.push_back(groups);
        lua_pop(L, 1);
    }

    if (count > 0) {
        lua_pop(L, 1);
    }
}

void ContactRules3DBinding::readMaterials(lua_State* L, int index, ContactRules3D& rules) {
    const int count = pushList(L, index, "materials");
    for (int item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "materials", item, LUA_TTABLE);
        const int rule = lua_absindex(L, -1);
        const lua::Options values(L, rule, {kSideFields, kMaterialFields});
        ContactRules3D::Material material{.first = readSide(L, rule, "first", 0), .second = readSide(L, rule, "second", ~std::uint32_t{0})};
        values.read("friction", material.friction);
        values.read("restitution", material.restitution);
        rules.materials.push_back(material);
        lua_pop(L, 1);
    }

    if (count > 0) {
        lua_pop(L, 1);
    }
}

} // namespace haylen::lua::physics3d
