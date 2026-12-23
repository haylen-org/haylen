#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::lua {
class Jobs;
}

namespace haylen::lua::core {

// Installs `haylen.jobs`, which starts Lua jobs and lets them pause at checkpoints.
class JobsBinding final {
  public:
    static void install(lua_State* L);

    // Tells whether a job yielded the results on top of its stack from `jobs.checkpoint`.
    [[nodiscard]] static bool isCheckpoint(lua_State* job, int results);

  private:
    static constexpr auto kSpawnFields = std::to_array<std::string_view>({"owner"});

    // Its address marks the yields that come from `jobs.checkpoint`.
    inline static char checkpointKey = 0;

    [[nodiscard]] static lua::Jobs& getJobs(lua_State* L);
    static int spawn(lua_State* L);
    static int checkpoint(lua_State* L);
    static int setBudget(lua_State* L);
    static int budget(lua_State* L);
    static int runningCount(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
