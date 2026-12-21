#pragma once

#include <array>
#include <string_view>

#include "haylen/xr/Xr.hpp"

struct lua_State;

namespace haylen::lua::xr {

// Installs `haylen.xr`, which tells whether the runtimes of XR run a mode of session and opens the sessions of the app.
class XrBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kSessionOptions{"mode", "space", "required", "optional"};

    [[nodiscard]] static haylen::xr::Xr& getXr(lua_State* L);

    static int sessionSupport(lua_State* L);
    static int requestSession(lua_State* L);
    static int sessions(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::xr
