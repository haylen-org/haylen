#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/Reference.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

// The autoloads of an app: Lua modules that load before the first scene and live for the whole app. Each one is the table its module returns, which `require` returns again and `haylen.autoloads.<name>` holds. It receives `start`, `fixedUpdate`, `update`, `lateUpdate`, `render`, `ui`, `overlay` and `stop` when it defines them, and its `processMode` field decides whether it runs while the game is paused.
class Autoloads final {
  public:
    // An autoload started or stopped, valid while the event is delivered.
    struct AutoloadStarted {
        std::string_view name;

        static void describe(haylen::core::TypeBuilder<AutoloadStarted>& type) {
            type.name("AutoloadStarted").category(haylen::core::TypeDescriptor::Category::Event).field<&AutoloadStarted::name>("name");
        }
    };
    struct AutoloadStopped {
        std::string_view name;

        static void describe(haylen::core::TypeBuilder<AutoloadStopped>& type) {
            type.name("AutoloadStopped").category(haylen::core::TypeDescriptor::Category::Event).field<&AutoloadStopped::name>("name");
        }
    };

    static void registerEvents(haylen::core::TypeRegistry& types);

    // Loads the module, keeps its table under the name and calls its `start`. A name can only be taken once, and taking it again for the same module keeps the autoload. A module whose `start` fails is no autoload, so another call may add it again.
    void add(lua_State* L, const std::string& name, const std::string& module);

    // Names an autoload after its module, with the last part in camel case, so `state.player-data` becomes `playerData`.
    [[nodiscard]] static std::string getName(std::string_view module);

    // Pushes the table that maps names to autoload tables, which is `haylen.autoloads`.
    static void pushTable(lua_State* L);

    // Pushes a list of the autoload tables in the order they loaded.
    void pushList(lua_State* L) const;

    // Whether an autoload is the module of the name.
    [[nodiscard]] bool hasModule(std::string_view module) const noexcept;

    void fixedUpdate(haylen::core::Engine& engine, float stepSeconds);
    void update(haylen::core::Engine& engine, float deltaSeconds);
    void lateUpdate(haylen::core::Engine& engine, float deltaSeconds);
    void render();
    void ui();
    void overlay();

    // Calls `stop` on the autoload of the name, takes it out of `haylen.autoloads` and ends what it owns, such as the autoload of a plugin whose owner ended. A name of no autoload does nothing, since the app stops every autoload as it stops.
    void remove(haylen::core::Engine& engine, std::string_view name);

    // Calls `stop` on every autoload, the last one first, and lets go of them.
    void stop(haylen::core::Engine& engine);

  private:
    // An autoload that stopped while the callbacks of a stage visit the autoloads by index stays until the next stage, so no other autoload misses its callback.
    struct Entry {
        std::string name;
        std::string module;
        Reference table;
        bool stopped = false;
    };

    static constexpr const char* kTable = "haylen.autoloads";

    // Takes the autoload of the name out of `haylen.autoloads` and marks it as stopped, and returns its table, or nothing for a name of no autoload.
    [[nodiscard]] Reference takeOut(std::string_view name);

    // Ends everything that the table of an autoload owns.
    static void release(const Reference& table);
    void compact();
    [[nodiscard]] static bool canProcess(haylen::core::Engine& engine, const Entry& entry);
    static void call(const Reference& table, const char* method, int arguments = 0, const std::function<void(lua_State*)>& pushArguments = {});

    std::vector<Entry> entries;
};

} // namespace haylen::lua
