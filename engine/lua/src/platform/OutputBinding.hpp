#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"

namespace haylen::lua {

template <> struct Type<haylen::platform::Output> {
    static constexpr const char* kName = "haylen.Output";
    using Storage = std::shared_ptr<haylen::platform::Output>;
};

} // namespace haylen::lua

namespace haylen::lua::platform {

// Installs the `Output` class of `haylen.display`, an output of the app on another display, and opens one with `display.open(id, options)`.
class OutputBinding final {
  public:
    static void install(lua_State* L);
    static int open(lua_State* L);

  private:
    // Pushes the event as a table with the `Output` itself, the id of its display and the size and pixel density of its target.
    template <typename Size> static void pushSize(lua_State* L, const Size& event) {
        pushEvent(L, event.output);
        lua::Stack::push(L, event.display);
        lua_setfield(L, -2, "display");
        lua::Stack::push(L, event.width);
        lua_setfield(L, -2, "width");
        lua::Stack::push(L, event.height);
        lua_setfield(L, -2, "height");
        lua::Stack::push(L, event.pixelDensity);
        lua_setfield(L, -2, "pixelDensity");
    }

    static void pushEvent(lua_State* L, const std::shared_ptr<haylen::platform::Output>& output);
    static void pushHidden(lua_State* L, const haylen::platform::Outputs::OutputHidden& event);
    static void pushClosed(lua_State* L, const haylen::platform::Outputs::OutputClosed& event);
    static void pushInput(lua_State* L, const haylen::platform::Outputs::OutputInput& event);

    static constexpr std::array<std::string_view, 6> kOptions{"fullscreen", "width", "height", "title", "clearColor", "owner"};

    static int id(lua_State* L);
    static int display(lua_State* L);
    static int state(lua_State* L);
    static int shown(lua_State* L);
    static int ending(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int pixelDensity(lua_State* L);
    static int workArea(lua_State* L);
    static int appearance(lua_State* L);
    static int target(lua_State* L);
    static int clearColor(lua_State* L);
    static int setClearColor(lua_State* L);
    static int close(lua_State* L);
};

} // namespace haylen::lua::platform
