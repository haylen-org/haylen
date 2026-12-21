#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"

struct lua_State;

namespace haylen::core {
class PluginSet;
}

namespace haylen::io {
class Package;
}

namespace haylen::lua {

class PublishedServices;

// The Lua part of a plugin of the app, the file `source/plugin.lua` of its folder, which joins the plugin set of the engine as a plugin of its own, so it starts after the Lua layer, the tools of development and the plugins it depends on, and stops before them. The table that the file returns is the plugin: its `hooks` join the stages of the frame under the id of the plugin, its `provides` publish tables for scripts and give the services of the contract that `parts.lua.provides` of its `plugin.json` declares, which the plugin set hands to other plugins through the providers of `lua::ScriptedProviders`, and its `start` runs as a method, where what it registers without an owner belongs to the plugin. As the plugin stops, its tables leave the services, `stop` runs as a method and everything the plugin owns ends.
class ScriptedPlugin final : public haylen::core::Plugin {
  public:
    // Takes the id of the plugin of the app, the id that the plugin takes in the set, the id of the plugin or, when its engine part holds that id, the id with `.lua` after it, and the services of the contract that it provides. Throws `std::invalid_argument` for a service that Lua cannot provide.
    ScriptedPlugin(std::string plugin, std::string member, const std::vector<std::string>& declared);

    // Adds the Lua part of every plugin that `haylen.json` lists and whose folder holds a plugin file, each after the plugins it depends on. The manifests of the plugins give their order only when a plugin has a file to run, so an app whose plugins have none reads no manifest.
    static void addAll(haylen::core::PluginSet& set, const haylen::io::Package& package);

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;
    void stop(haylen::core::Engine& engine) override;

  private:
    // The module of a plugin, after its id.
    static constexpr std::string_view kModule = ".plugin";
    static constexpr std::string_view kEnginePartSuffix = ".lua";
    static constexpr std::array<std::string_view, 4> kHookFields{"stage", "run", "before", "after"};

    // A service of the contract that the plugin provides, with the provider that calls the methods of its table.
    struct Provided {
        std::string name;
        std::unique_ptr<ScriptedProvider> provider;
        bool bound = false;
    };

    [[nodiscard]] static bool hasFile(const haylen::io::Package& package, const std::string& id);
    [[nodiscard]] static std::vector<std::string> readProvided(const haylen::io::Package& package, const std::string& id);
    [[nodiscard]] Provided* findProvided(std::string_view name) noexcept;
    void load(lua_State* L);
    void checkField(lua_State* L, int index, const char* name, int type) const;
    void addHooks(lua_State* L, int index) const;
    void publish(lua_State* L, int index);
    static void call(const Reference& target, const char* name);
    static void release(const Reference& target);

    std::string pluginId;
    std::string memberId;
    HaylenObject scriptObject{};
    PublishedServices* published = nullptr;
    Reference table;
    std::vector<std::uint64_t> services;
    std::vector<Provided> provided;
};

} // namespace haylen::lua
