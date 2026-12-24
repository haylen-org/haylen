#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "development/ModuleGraph.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"

struct lua_State;

namespace haylen::lua::development {

// Reloads the Lua modules of an app in development for the hot reload plugin: its module graph replaces `require` of the Lua state, so it records every module that the app loads, and a changed module reloads in place with the state of the app, in the order the modules require each other.
class ModuleHotReload final : public haylen::platform::HotReloadPlugin::Scripts {
  public:
    // A module that reloaded in place, with the name it is required by and its path in the package. The reload finishes before its listeners hear it, at the end of the frame.
    struct ModuleReloaded {
        std::string module;
        std::string path;

        static void describe(haylen::core::TypeBuilder<ModuleReloaded>& type) {
            type.name("ModuleReloaded").category(haylen::core::TypeDescriptor::Category::Event).field<&ModuleReloaded::module>("module").field<&ModuleReloaded::path>("path");
        }
    };

    static void registerEvents(haylen::core::TypeRegistry& types);

    explicit ModuleHotReload(lua_State* L);

    [[nodiscard]] bool isLoaded(std::string_view path) const override;
    [[nodiscard]] std::string findRestartReason(haylen::core::Engine& engine, const std::string& path) const override;
    void remove(haylen::core::Engine& engine, const std::string& path) override;
    [[nodiscard]] bool reload(haylen::core::Engine& engine, const std::vector<std::string>& paths, haylen::platform::HotReloadPlugin::Report& report, std::string& restartFile) override;

    // The modules that the app loaded, with the values they keep across reloads.
    [[nodiscard]] ModuleGraph& getGraph() noexcept {
        return graph;
    }

  private:
    // Marks the owners of the last loads of the modules as ones that retire while a reload runs their new code, so the new code adds things under the names that the old code holds.
    class Retirement final {
      public:
        Retirement(lua_State* L, std::vector<std::string> paths);
        ~Retirement();

        Retirement(const Retirement&) = delete;
        Retirement& operator=(const Retirement&) = delete;

      private:
        void mark(bool value) const;

        lua_State* state;
        std::vector<std::string> modules;
    };

    // Calls the `reloaded` hooks and returns the error of the first one that failed.
    [[nodiscard]] std::optional<haylen::core::AppError> callHooks(haylen::core::Engine& engine, const std::vector<std::string>& paths, int instances) const;

    // Whether the module is the plugin file `source/plugin.lua` of a plugin of the app, such as `maps.plugin`, whose Lua part started with it.
    [[nodiscard]] static bool isPluginFile(const haylen::core::Engine& engine, std::string_view module);

    static constexpr std::string_view kEntry = "source/main.lua";
    static constexpr std::string_view kPluginFile = ".plugin";

    lua_State* state;
    ModuleGraph graph;
};

} // namespace haylen::lua::development
