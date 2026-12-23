#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/lua/Module.hpp"

namespace haylen::lua {

// The Lua modules of the optional built-in plugins that the executable of an app that runs Lua links, which the script plugin installs at their places among the Lua modules of the engine. The executable defines `getEntries` once, as it defines `core::AppPlugins::getBuiltIns`: the generated project of an app lists the modules of the optional plugins that the app keeps, and the players of the SDK list the modules of every optional plugin of the SDK.
class AppModules final {
  public:
    struct Entry {
        std::string_view name;
        std::unique_ptr<Module> (*create)() = nullptr;
    };

    // A Lua module of an optional built-in plugin, with the plugin that it needs.
    struct Optional {
        std::string_view name;
        std::string_view plugin;
    };

    // Defined by the executable, not by the engine.
    [[nodiscard]] static std::span<const Entry> getEntries();

    template <typename T> [[nodiscard]] static std::unique_ptr<Module> create() {
        return std::make_unique<T>();
    }

    // The Lua modules of the optional built-in plugins, whose `require` in a program that leaves the plugin out raises the error that names the plugin.
    static constexpr std::array<Optional, 11> kOptional{{
        {.name = "haylen.physics2d", .plugin = "haylen.physics2d"},
        {.name = "haylen.particles2d", .plugin = "haylen.particles2d"},
        {.name = "haylen.navigation2d", .plugin = "haylen.navigation2d"},
        {.name = "haylen.gltf", .plugin = "haylen.gltf"},
        {.name = "haylen.animation3d", .plugin = "haylen.animation3d"},
        {.name = "haylen.graphics3d", .plugin = "haylen.graphics3d"},
        {.name = "haylen.procedural3d", .plugin = "haylen.procedural3d"},
        {.name = "haylen.physics3d", .plugin = "haylen.physics3d"},
        {.name = "haylen.particles3d", .plugin = "haylen.particles3d"},
        {.name = "haylen.navigation3d", .plugin = "haylen.navigation3d"},
        {.name = "haylen.terrain3d", .plugin = "haylen.navigation3d"},
    }};

    // Returns the plugin that a Lua module of an optional built-in plugin needs, or an empty name for any other module.
    [[nodiscard]] static constexpr std::string_view findPlugin(std::string_view name) noexcept {
        for (const Optional& optional : kOptional) {
            if (optional.name == name) {
                return optional.plugin;
            }
        }

        return {};
    }
};

} // namespace haylen::lua
