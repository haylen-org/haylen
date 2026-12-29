#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginsClient.hpp"
#include "haylen/lua/Modules.hpp"

struct lua_State;

namespace varn::runtime {
class Runtime;
}

namespace haylen::platform {
class DevelopmentSession;
}

namespace haylen::lua::development {
class ExecutionBudget;
}

namespace haylen::lua {

class Autoloads;
class AutoloadsService;
class Collector;
class Jobs;
class ModulesService;
class PublishedServices;
class SearchersService;
class Warnings;
struct Config;

// The engine plugin of the Lua layer, which an app that runs Lua adds after the plugins of the engine, which reads the `lua` section of `haylen.json` and which provides `haylen.lua.Modules`, `haylen.lua.Searchers`, `haylen.lua.Autoloads` and `haylen.lua.Services`, where plugins of every language add, replace and find Lua modules, add autoloads and publish the services that scripts reach. Its start creates the Lua runtime of Varn on the scheduler of the engine, prepares the Lua state for the app, installs every Lua module in order and takes the modules that reach native code out of the state of an app without native access. It keeps the settings of the `lua` section of `haylen.json`, runs the jobs of `haylen.jobs` and the autoloads of the app, writes the warnings of Lua to the log, and closes the Lua state once every plugin stopped and released the Lua values it held, while the plugins whose objects the scripts still hold exist.
class ScriptPlugin final : public haylen::core::Plugin {
  public:
    ScriptPlugin();
    ~ScriptPlugin() override;

    ScriptPlugin(const ScriptPlugin&) = delete;
    ScriptPlugin& operator=(const ScriptPlugin&) = delete;

    static constexpr std::string_view kService = "haylen.lua.Script";

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;
    void stop(haylen::core::Engine& engine) override;
    void releaseObjects() noexcept override;
    void fixedUpdate(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void update(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void lateUpdate(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void render(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void ui(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void overlay(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void endFrame(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);

    // Adds a Lua module after the modules of the engine, such as the module of a plugin of a project that extends the engine, or a module that replaces a module of the engine, and installs it at once when the Lua state already runs. Throws `std::invalid_argument` when a module of the same name is already added and the module replaces none.
    template <typename T> T& addModule(std::unique_ptr<T> module) {
        T& added = modules.add(std::move(module));
        if (owner != nullptr) {
            install(added);
        }

        return added;
    }

    // Throws `std::logic_error` when no module of the type is added.
    template <typename T> [[nodiscard]] T& getModule() const {
        return modules.get<T>();
    }

    // The Lua state of the app, which exists from the start of the plugin until every plugin stopped.
    [[nodiscard]] lua_State* getState() const noexcept;
    [[nodiscard]] varn::runtime::Runtime& getRuntime() noexcept;
    [[nodiscard]] const Config& getConfig() const noexcept;
    [[nodiscard]] Autoloads& getAutoloads() noexcept;

    // The autoloads that plugins add through the contract, which load as the app starts.
    [[nodiscard]] AutoloadsService& getAddedAutoloads() noexcept;
    [[nodiscard]] Jobs& getJobs() noexcept;

    // The services that plugins publish for scripts, which `haylen.plugins.service` returns by name.
    [[nodiscard]] PublishedServices& getPublishedServices() noexcept;

    // The plugins of the engine of the app, in the order of the plugin set.
    [[nodiscard]] haylen::core::PluginsClient getPlugins() const noexcept;

    // Whether the plugin set of the app holds the plugin, which decides whether the Lua modules of that plugin install.
    [[nodiscard]] bool holdsPlugin(std::string_view id) const;

    // The owners of the kernel, which the Lua clients of the contract make for the owners of scripts.
    [[nodiscard]] haylen::core::LifetimesClient getLifetimes() const noexcept;

    // The owner of the kernel that every owner a script names or leaves out is made under, which ends before the Lua state closes, so nothing that a script registered through the contract outlives the functions it holds.
    [[nodiscard]] HaylenOwner getScripts() const noexcept;

    // The execution budget of the Lua state of the app: the budget of the development session, the budget of an app that another app embeds, or none for an app that runs on its own outside development.
    [[nodiscard]] std::shared_ptr<development::ExecutionBudget> getBudget() const noexcept;

  private:
    // Whether jobs wait for the next frame to go on.
    [[nodiscard]] bool isMoving() const;

    // Installs a module whose plugin the plugin set holds, and otherwise leaves a loader that raises an error naming the plugin, or the module of the engine that a replacement would replace.
    void install(Module& module);
    void startCollector(haylen::core::Engine& engine);
    void refuseUnlinked(lua_State* L);
    [[nodiscard]] bool hasModule(std::string_view name) const;
    static int refuseModule(lua_State* L);
    void attachBudget(haylen::core::Engine& engine, lua_State* L, development::ExecutionBudget& budget);
    static int refuseHook(lua_State* L);

    // The refreshes of a display that tells none.
    static constexpr double kPlainRefresh = 60.0;

    haylen::core::Engine* owner = nullptr;
    HaylenObject pluginsObject{};
    HaylenObject httpChainObject{};
    HaylenObject lifetimesObject{};
    HaylenOwner scripts = 0;
    haylen::platform::DevelopmentSession* session = nullptr;
    std::unique_ptr<const Config> config;

    // The budget of an embedded app outlives its Lua state, since it is the allocator of the state until the state closed.
    std::shared_ptr<development::ExecutionBudget> embeddedBudget;

    // The warnings outlive the Lua state that writes them, and the modules let go of what they hold before the state closes.
    std::unique_ptr<Warnings> warnings;
    std::unique_ptr<varn::runtime::Runtime> runtime;
    Modules modules;

    // Frees what the scripts no longer reach, or none in an app that takes the collector over.
    std::unique_ptr<Collector> collector;

    // The modules that plugins add through the contract, whose loaders live in the Lua state while it runs.
    std::unique_ptr<ModulesService> addedModules;
    std::unique_ptr<SearchersService> searchers;
    std::unique_ptr<PublishedServices> publishedServices;

    // The modules that installed, in order, which stop in reverse.
    std::vector<Module*> installed;
    std::unique_ptr<Autoloads> autoloads;
    std::unique_ptr<AutoloadsService> addedAutoloads;
    std::unique_ptr<Jobs> jobs;
};

} // namespace haylen::lua
