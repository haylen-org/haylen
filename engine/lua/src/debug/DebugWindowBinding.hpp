#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "debug/ScriptedDebugWindow.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::debug {

// Adds `debug.addWindow` and installs the `DebugWindow` class, the handle of a window of the debug tools that a script adds, whose body it builds again with `refresh`, which it shows and hides through `shown` and which `remove` takes out of the tools. The debug tools own the window, so its handle reads as released once the window left them.
class DebugWindowBinding final {
  public:
    static void install(lua_State* L);
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kWindowFields{"title", "body", "on", "onClose", "side", "width", "height"};
    static constexpr std::array<std::string_view, 1> kOwnerFields{"owner"};

    [[nodiscard]] static std::shared_ptr<lua::Owners::Function> readFunction(lua_State* L, const char* field, int owner);
    static int addWindow(lua_State* L);
    static int remove(lua_State* L);
};

} // namespace haylen::lua::debug

namespace haylen::lua {

template <> struct Type<haylen::lua::debug::ScriptedDebugWindow> {
    static constexpr const char* kName = "haylen.DebugWindow";
    using Storage = std::weak_ptr<haylen::lua::debug::ScriptedDebugWindow>;
};

} // namespace haylen::lua
