#pragma once

#include <array>
#include <cstdint>

#include "haylen/3d/graphics/Visibility3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Visibility3D> {
    static constexpr const char* kName = "haylen.Visibility3D";
    using Storage = haylen::graphics3d::Visibility3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Visibility3D` class of `haylen.graphics3d`, which tells when the nodes with a `visibility3d` component come on the screen and leave it.
class Visibility3DBinding final {
  public:
    // What `visibility:on` listens to.
    enum class Event : std::uint8_t {
        Enter,
        Exit,
    };

    static void install(lua_State* L);

    // Returns the visibility of a `visibility3d` component with `visibility(component)`.
    static int create(lua_State* L);

  private:
    static int getComponent(lua_State* L);

    // Hears the component with `on(event, listener[, {owner}])`, where the event is `enter` or `exit`, whose listener takes nothing.
    static int on(lua_State* L);
};

} // namespace haylen::lua::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::graphics3d::Visibility3DBinding::Event> : EnumTable<haylen::lua::graphics3d::Visibility3DBinding::Event> {
    static constexpr std::array<Entry, 2> kNames{{{"enter", Value::Enter}, {"exit", Value::Exit}}};
};

} // namespace haylen::core
