#pragma once

#include <string_view>

struct lua_State;

namespace haylen::bench {

// Runs the Lua of the benchmarks that time what scripts cost, and prints the error of a chunk or a call that fails, so the benchmark stops the measurement it was in.
class BenchmarkLua final {
  public:
    // Runs a chunk of Lua and returns whether it ran.
    static bool run(lua_State* L, const char* source);

    // Calls the global function of that name without arguments, which a chunk defined before, and returns whether it ran.
    static bool call(lua_State* L, const char* function);

    // Calls the global function once per frame, times each call and adds the row of the frames to the table, or adds nothing when a call fails.
    static bool measureFrames(lua_State* L, std::string_view name, const char* function, int frames);
};

} // namespace haylen::bench
