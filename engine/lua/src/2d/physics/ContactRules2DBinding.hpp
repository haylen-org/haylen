#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/ContactRules2D.hpp"

namespace haylen::lua::physics2d {

// Reads and writes the contact rules of a 2D world through the property `world.contactRules`, a table of the lists `ignore` and `materials`, whose entries name the categories of their two sides in `first` and `second`, and `ignoreGroups`, whose entries name two groups.
class ContactRules2DBinding final {
  public:
    static int getContactRules(lua_State* L);
    static int setContactRules(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"ignore", "ignoreGroups", "materials"};
    static constexpr std::array<std::string_view, 2> kSideFields{"first", "second"};
    static constexpr std::array<std::string_view, 2> kMaterialFields{"friction", "restitution"};
    static constexpr std::string_view kSubject = "a contact rule of a 2D physics world";

    // Pushes the list of the field of the table at the index and returns its length, or pushes nothing and returns 0 when the table lacks it.
    [[nodiscard]] static int pushList(lua_State* L, int index, const char* field);

    // Reads the categories of a side of the rule at the index, or returns `fallback` when the rule leaves the side out.
    [[nodiscard]] static std::uint32_t readSide(lua_State* L, int index, const char* side, std::uint32_t fallback);
    static void pushSides(lua_State* L, lua_Integer first, lua_Integer second);
    static void readIgnored(lua_State* L, int index, haylen::physics2d::ContactRules2D& rules);
    static void readGroups(lua_State* L, int index, haylen::physics2d::ContactRules2D& rules);
    static void readMaterials(lua_State* L, int index, haylen::physics2d::ContactRules2D& rules);
};

} // namespace haylen::lua::physics2d
