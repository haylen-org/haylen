#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/ContactShadows3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ContactShadows3D> {
    static constexpr const char* kName = "haylen.ContactShadows3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ContactShadows3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ContactShadows3D` class of `haylen.graphics3d`, contact shadows with options of its own, which are its properties, that `addEffect` offers to cameras under a name.
class ContactShadows3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates contact shadows with `newContactShadows([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"length", "thickness", "history"};
};

} // namespace haylen::lua::graphics3d
