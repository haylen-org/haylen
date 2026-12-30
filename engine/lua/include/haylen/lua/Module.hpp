#pragma once

#include <string_view>

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

// A Lua module of the engine or of a project that extends it, which installs the `haylen.<module>` modules that Lua requires into the Lua state of an app. The modules of the engine and the modules that projects add use this same interface, and every hook runs on the frame thread.
class Module {
  public:
    virtual ~Module() = default;

    // The name that Lua requires the module by, such as `haylen.ui`, which names the module in errors.
    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // The id of the plugin whose subsystem the module gives to scripts, such as `haylen.ui`, or `haylen.lua` for a module that needs no plugin besides the Lua layer. The script plugin installs the module only when the plugin set of the engine holds that plugin, and otherwise `require` of the module raises an error that names the plugin.
    [[nodiscard]] virtual std::string_view getPlugin() const noexcept = 0;

    // Whether the module takes the place of the module of the engine of the same name, such as a `haylen.ui` of a plugin that gives scripts a UI of its own. Such a module is added after the module it replaces and installs with `Binding::replace`. Several modules may replace one, the last one added in front.
    [[nodiscard]] virtual bool isReplacement() const noexcept;

    // Installs the module into the Lua state once the plugins of the engine started, usually with `Binding::preload`, so `require` builds it the first time a script asks for it.
    virtual void install(haylen::core::Engine& engine, lua_State* L) = 0;

    // Lets go of the Lua values that the module keeps when the app stops, before the Lua state closes.
    virtual void stop(haylen::core::Engine& engine);
};

} // namespace haylen::lua
