#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/lua/Reference.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

class PublishedServices;

// Runs the file `source/plugin.lua` of every plugin of the app that has one before the scripts of the app, each after the plugins it depends on. The table that the file returns is the plugin: its `hooks` join the stages of the frame under the id of the plugin, its `provides` publish tables for scripts, and its `start` runs as a method, where what it registers without an owner belongs to the plugin. At the stop of the app the plugins stop the last one first: their tables leave the services, `stop` runs as a method and everything the plugin owns ends.
class PluginScripts final {
  public:
    void start(haylen::core::Engine& engine, lua_State* L, PublishedServices& services);
    void stop(haylen::core::Engine& engine);

    // Whether the module is the `plugin.lua` of a plugin that started, such as `maps.plugin`, which a reload cannot change in place.
    [[nodiscard]] bool hasModule(std::string_view module) const noexcept;

  private:
    struct Entry {
        std::string id;
        Reference table;
        std::vector<std::uint64_t> services;
    };

    // The module of a plugin, after its id.
    static constexpr std::string_view kModule = ".plugin";
    static constexpr std::array<std::string_view, 4> kHookFields{"stage", "run", "before", "after"};

    [[nodiscard]] static bool hasFile(haylen::core::Engine& engine, const std::string& id);
    void startPlugin(lua_State* L, const std::string& id);
    void load(lua_State* L, const std::string& id);
    static void checkField(lua_State* L, int table, const std::string& id, const char* name, int type);
    static void addHooks(lua_State* L, int table, const std::string& id);
    void publish(lua_State* L, int table, Entry& entry);
    static void call(const Reference& table, const char* name);
    static void release(const Reference& table);

    PublishedServices* published = nullptr;
    std::vector<Entry> entries;
};

} // namespace haylen::lua
