#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/XrHands3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::XrHands3D> {
    static constexpr const char* kName = "haylen.XrHands3D";
    using Storage = std::shared_ptr<haylen::graphics3d::XrHands3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `XrHands3D` class of `haylen.graphics3d`, which draws the joints and the bones of the hands that an XR session tracks in a render world.
class XrHands3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates the hands of a render world with `newXrHands(world, [options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kFields{"joints", "bones", "layers", "color", "activeColor"};

    // The properties read and write the options, which the next update takes.
    template <auto Member> static int getOption(lua_State* L);
    template <auto Member> static int setOption(lua_State* L);
    static int update(lua_State* L);
};

} // namespace haylen::lua::graphics3d
