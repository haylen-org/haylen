#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Snapshots.hpp"

namespace haylen::lua::development {

// Warns once for each place in the code of an app in development where a step of the simulation reads what differs between machines: the clock of the system, the random generator of the Lua state, or the order of `pairs` over keys that follow memory addresses, or over string keys while `lua.hashSeed` of `haylen.json` sets no seed. A step is the code between `snapshots.setSimulating(true)` and `false`, and the warning names its file and line. Only an app in development checks, and an app removes the check by its id in the `engine` section of `haylen.json`.
class DeterminismCheckPlugin final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.lua.DeterminismCheck";

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;

  private:
    // A function of the Lua state that the check wraps, what its call does that differs between machines and what to do instead. A source that checks keys warns only for a table whose order of keys differs between machines.
    struct Source {
        const char* library = nullptr;
        const char* function = nullptr;
        const char* action = nullptr;
        const char* advice = nullptr;
        bool checksKeys = false;
    };

    // The kinds of keys of a table whose order of visits differs between machines.
    struct Keys {
        bool addresses = false;
        bool strings = false;
    };

    static const std::array<Source, 6> kSources;

    // The `pairs` over string keys of an app without a seed of the hashes of strings.
    static const Source kStringKeys;

    static void wrap(lua_State* L, std::size_t index, haylen::core::Snapshots& snapshots, int warned, bool seeded);
    static int check(lua_State* L);
    static int warnOfCall(lua_State* L);
    static int returnAll(lua_State* L, int status, lua_KContext context);
    [[nodiscard]] static const Source* findCause(lua_State* L, const Source& source, bool seeded);
    static void warnOnce(lua_State* L, const Source& source);
    [[nodiscard]] static Keys readKeys(lua_State* L, int index);
};

} // namespace haylen::lua::development
