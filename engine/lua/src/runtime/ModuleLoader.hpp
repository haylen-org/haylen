#pragma once

#include <lua.hpp>

namespace haylen::lua {

// The `require` of every app, which loads a module once from the first searcher of `package.searchers` that finds it, as the one of the Lua language does, and names a missing module with a sentence that ends with what each searcher reported. Development records the modules of the app through its own `require`, which finds and runs them with the same steps, so a missing module reads the same in both.
class ModuleLoader final {
  public:
    // Replaces `require` and the searchers of the state with the one of the modules of the engine and of plugins, which wait in `package.preload`, and the one of the modules of the app package.
    static void install(lua_State* L, lua_CFunction packageSearcher);

    // Keeps the name of the module at index 1 and the table of the loaded modules at index 2, and returns whether the module loaded already, with its value on top of them.
    [[nodiscard]] static bool pushLoaded(lua_State* L, const char* name);

    // Leaves the loader and its data at indices 3 and 4, after the name and the table of the loaded modules, or throws `std::runtime_error` when no searcher finds the module.
    static void findLoader(lua_State* L, const char* name);

    // Calls the loader that `findLoader` left, keeps what it returns as the module and returns the module and the data of the loader to the script.
    static int run(lua_State* L, const char* name);

  private:
    static int require(lua_State* L);
    static int searchPreloaded(lua_State* L);
};

} // namespace haylen::lua
