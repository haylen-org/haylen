#pragma once

#include <span>
#include <string_view>

#include "haylen/lua/AppModules.hpp"

namespace haylen::lua {
class Modules;
}

namespace haylen::lua::modules {

// The Lua modules every app that runs Lua starts with.
class BuiltInModules final {
  public:
    // Adds them in dependency order, so each one installs after the modules it uses, such as the module of assets before the modules that register how their assets reach Lua, with the module of each optional plugin that the program links at its place among them. Throws `std::logic_error` for a linked module that belongs to no optional plugin.
    static void registerAll(Modules& modules, std::span<const AppModules::Entry> linked);

  private:
    static void addLinked(Modules& modules, std::span<const AppModules::Entry> linked, std::string_view name);
};

} // namespace haylen::lua::modules
