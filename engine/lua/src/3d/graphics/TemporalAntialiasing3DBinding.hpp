#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/TemporalAntialiasing3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::TemporalAntialiasing3D> {
    static constexpr const char* kName = "haylen.TemporalAntialiasing3D";
    using Storage = std::shared_ptr<haylen::graphics3d::TemporalAntialiasing3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `TemporalAntialiasing3D` class of `haylen.graphics3d`, temporal antialiasing with options of its own, which are its properties, that `addAntialiasing` offers to cameras under a name.
class TemporalAntialiasing3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates temporal antialiasing with `newTemporalAntialiasing([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kFields{"feedback", "varianceClip"};
};

} // namespace haylen::lua::graphics3d
