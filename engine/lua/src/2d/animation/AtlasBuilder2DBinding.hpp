#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/2d/animation/AtlasBuilder2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::AtlasBuilder2D> {
    static constexpr const char* kName = "haylen.AtlasBuilder2D";
    using Storage = std::shared_ptr<haylen::animation2d::AtlasBuilder2D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `AtlasBuilder2D` class of `haylen.animation2d`.
class AtlasBuilder2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a builder with `animation2d.newAtlasBuilder()`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kOptionFields{"padding", "extrude", "maxSize", "trim", "outlineCorners"};

    [[nodiscard]] static haylen::animation2d::AtlasBuilder2D::Options readOptions(lua_State* L, int index, std::span<const std::string_view> extra);
    static int add(lua_State* L);
    static int addAtlas(lua_State* L);
    static int build(lua_State* L);
    static int buildAsync(lua_State* L);
    static int getSize(lua_State* L);
};

} // namespace haylen::lua::animation2d
