#pragma once

#include <lua.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/AppError.hpp"
#include "haylen/lua/Reference.hpp"

namespace haylen::io {
class Package;
}

namespace haylen::lua::development {

class ModuleClosures;
class ModuleGraph;

// Reloads changed Lua modules in place, one batch at a time. A module runs again in a staging environment with an owner of its own, and only when it ran without errors does its new code join the old state: the new functions take over the variables of the old ones by name, the new value merges into the live value field by field, and its globals merge into the globals. A literal the developer edited wins while the app never changed it, state the app changed wins otherwise, and engine objects and instances keep their identity. Once every module of the batch reloaded, one walk of the heap puts the new functions wherever the old ones were.
class ModuleReloader final {
  public:
    enum class Status : std::uint8_t {
        Patched,
        Unchanged,
        Failed,
        Restart,
    };

    // A failed module changed nothing and carries its error, and a module that cannot reload in place carries the reason the app restarts instead.
    struct Result {
        Status status = Status::Unchanged;
        std::optional<haylen::core::AppError> error{};
        std::string reason{};
    };

    ModuleReloader(lua_State* L, ModuleGraph& modules, const haylen::io::Package& source);

    // Reloads the loaded module of the file. A batch reloads its modules in the order of `ModuleGraph::order`, so a module runs after the modules it requires.
    [[nodiscard]] Result reload(const std::string& file);

    // Puts the new functions and the live tables in place of the old functions and the staging tables everywhere in the heap, once the batch reloaded, and pushes a list of the tables whose metatable is a patched table, such as the instances of a patched class.
    void finish();

  private:
    static constexpr const char* kDepthMessage = "The tables of a module are nested too deeply to reload.";

    [[nodiscard]] static std::string_view getKind(lua_State* L, int index) noexcept;

    // Push and set the value of the module in `package.loaded`.
    void pushLoaded();
    void setLoaded(int index);

    // Leaves the value that the field keeps on the stack, from the value of the last load at `base`, the live value and the value of the new load.
    void pushMerged(int base, int live, int fresh, const std::string& field);
    void mergeTable(int live, int fresh, int base, const std::string& field);
    void mergeField(int live, int base, int key, int value, const std::string& field);

    // Keeps a field keyed by a table for after the merge of the module, when the table of the new load that keys it has merged into its live table wherever the module holds it.
    void defer(int live, int fresh, int base, int key, const std::string& field);
    void mergeDeferred();
    void mergeMetatables(int live, int fresh, int base, const std::string& field);

    // Maps the functions of a live table that the new load replaced in the same table, such as a table kept with `hotReload.keep`, from the functions of the last load.
    void mapReplaced(int live, int base, int depth);
    void mapFunction(int previous, int fresh);
    void joinVariables(const ModuleClosures& previous, const ModuleClosures& fresh, int base);
    void mergeGlobals(int staging, int base);
    void pushPreviousGlobals(int base);
    [[nodiscard]] bool isClaimed(int index, bool byModule);

    // Whether the value at index is an engine object that the last load of the module registered, which ends with that load.
    [[nodiscard]] bool isEnding(int index);
    [[nodiscard]] bool isOfModule(int function);

    lua_State* state;
    ModuleGraph& graph;
    const haylen::io::Package& package;
    Reference replacements;
    Reference patched;
    Reference deferred;

    // The copies of the metatables that the tables of the last load of the module had, by the copy of each table.
    Reference metatables;
    std::string path;
    std::string name;
};

} // namespace haylen::lua::development
