#pragma once

#include <lua.hpp>

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/lua/Reference.hpp"

namespace haylen::lua::development {

// The Lua modules of an app in development: the names and the source text each package module loaded with, which modules require which, and, in a table of the registry, the owner of what each module registered while it ran its top level, the values it kept with `hotReload.keep` together with the owners of what their `create` registered, and the snapshot of what it produced. It replaces `require` with a version that records all of this, which only development uses, so the modules of apps that ship load exactly as before.
class ModuleGraph final {
  public:
    struct Module {
        std::string path;
        std::vector<std::string> names;
        std::string source;

        // The package paths of the modules that the top level of this one required in its last load, and of the ones that its functions required later.
        std::set<std::string> dependencies;
        std::set<std::string> laterDependencies;
        bool restartOnChange = false;

        // Whether the last reload of the file failed, so the code that runs is older than the file until the file holds that code again or a reload applies.
        bool failed = false;
    };

    // Replaces `require` in the Lua state, whose modules are then recorded here. The graph must outlive the Lua state.
    void install(lua_State* L);

    [[nodiscard]] const Module* find(std::string_view path) const;
    [[nodiscard]] Module* find(std::string_view path);

    // Returns the paths in an order where every module comes after the modules it requires, keeping the load order inside a cycle.
    [[nodiscard]] std::vector<std::string> order(const std::vector<std::string>& paths) const;

    // Returns the loaded modules that require any of the paths, directly or through other modules, in load order.
    [[nodiscard]] std::vector<std::string> findDependents(const std::vector<std::string>& paths) const;

    // Whether code of a file of the app that is no module, such as `source/main.lua`, required the module.
    [[nodiscard]] bool isRequiredOutsideModules(std::string_view path) const;

    // Forgets a module whose file the app no longer has: its names leave `package.loaded`, what its top level and its kept values registered ends, and its records go.
    void remove(lua_State* L, const std::string& path);

    // The path of the module that runs its top level now, or an empty text.
    [[nodiscard]] std::string_view getLoading() const noexcept;

    // Starts and ends a run of the top level of a module, during which registrations without an owner belong to the owner at index and `hotReload.keep` reads the kept values of the module. Runs nest like requires do, and a run that failed drops the values it kept first.
    void beginLoad(lua_State* L, const std::string& path, int owner);
    void endLoad(lua_State* L, bool succeeded);

    // Pushes the value that the module that runs its top level kept under the key, or calls the function at index `create` the first time and keeps its result. What the function registers without an owner belongs to the kept value, so it outlives the reloads of the module.
    void pushKept(lua_State* L, const std::string& key, int create);

    // Push the owner and the snapshot of a module, or `nil`.
    static void pushOwner(lua_State* L, std::string_view path);
    static void pushSnapshot(lua_State* L, std::string_view path);

    // Set the owner and the snapshot of a module from the values at the indices.
    static void setOwner(lua_State* L, std::string_view path, int index);
    static void setSnapshot(lua_State* L, std::string_view path, int index);

    // Releases the owner at index of the last load of a module and the owners of its earlier loads, such as those under another name.
    static void releaseOwners(lua_State* L, int index);

    // Pushes the table of the registry that holds the owners, snapshots, kept values and their owners, which a walk of the heap leaves alone.
    static void pushStore(lua_State* L);

    // Pushes the weak table that maps every table a module produced when it loaded to the path of that module.
    static void pushCreators(lua_State* L);

    // Gives the chunk at index the value on top of the stack as its `_ENV`, which every function of the chunk shares, and pops it.
    static void setEnvironment(lua_State* L, int chunk);

  private:
    static constexpr const char* kStore = "haylen.modules";

    // A first load in progress, which its steps read through a light userdata.
    struct FirstLoad {
        ModuleGraph* graph = nullptr;
        const std::string* path = nullptr;
        std::string source;
    };

    // A run of the top level of a module, with the owner that registrations without an owner took before it and the keys of the values it kept first.
    struct Loading {
        std::string path;
        Reference previous;
        std::vector<std::string> kept{};
    };

    static void pushSection(lua_State* L, const char* name);

    // Pushes the table of the module at `path` in the section, which the first use creates.
    static void pushModuleTable(lua_State* L, const char* section, std::string_view path);
    static void dropKept(lua_State* L, std::string_view path, const std::vector<std::string>& keys);
    static int require(lua_State* L);
    static int recordGlobal(lua_State* L);
    static int beginFirstLoad(lua_State* L);
    static int finishFirstLoad(lua_State* L);

    void recordRequire(lua_State* L, const std::string& name);
    [[nodiscard]] static bool dependsOnAny(const Module& module, const std::set<std::string, std::less<>>& paths);
    int load(lua_State* L, const std::string& name, const std::string& path);
    void abandonFirstLoad(lua_State* L, const std::string& path, int chunk, int owner, std::size_t depth);

    // Gives the chunk at index an environment that writes through to the globals and records every write in a new table, which it leaves on the stack and whose index it returns.
    static int pushRecordingEnvironment(lua_State* L, int chunk);
    void finishLoad(lua_State* L, const std::string& path, std::string source, int result, int written);

    std::map<std::string, Module, std::less<>> modules;
    std::map<std::string, std::string, std::less<>> pathsByName;
    std::vector<std::string> loadOrder;
    std::vector<Loading> loading;

    // The modules that code of a file of the app that is no module required.
    std::set<std::string, std::less<>> requiredOutsideModules;
};

} // namespace haylen::lua::development
