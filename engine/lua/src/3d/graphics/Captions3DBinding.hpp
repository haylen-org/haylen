#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/Captions3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Captions3D> {
    static constexpr const char* kName = "haylen.Captions3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Captions3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Captions3D` class of `haylen.graphics3d`, whose properties are the options that `world:addCaptions` takes. The captions keep their render world alive.
class Captions3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds captions to the render world with `world:addCaptions([options])`.
    static int addCaptions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 11> kFields{"placement", "point", "distance", "elevation", "width", "slack", "followTime", "depthTest", "layers", "visible", "owner"};
    static constexpr std::array<std::string_view, 2> kCaptionFields{"speaker", "duration"};

    static int show(lua_State* L);
    static int remove(lua_State* L);
    static int clear(lua_State* L);
    static int count(lua_State* L);
};

} // namespace haylen::lua::graphics3d
