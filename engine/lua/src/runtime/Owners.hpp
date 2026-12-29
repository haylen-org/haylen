#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"

namespace haylen::core {
class FrameQueue;
}

namespace haylen::lua {

class Task;

// Ties listeners, tweens, timers, tasks and GUIs to the Lua value that owns them, such as a scene table, an autoload, a GUI or a game object. Everything an owner holds ends when the owner is released, which scenes do when they unload, or when the owner is garbage collected, which ends it at the end of the frame. An owner keeps the functions of its listeners, so a function that refers to its owner never keeps the owner alive.
class Owners final {
  public:
    // Holds the Lua function of a listener: strongly without an owner, or through the owner, in which case the function goes away with it.
    class Function final {
      public:
        // An owner index of 0 means no owner.
        Function(lua_State* L, int function, int owner);
        ~Function();

        Function(const Function&) = delete;
        Function& operator=(const Function&) = delete;

        // Pushes the function and returns `true`, or pushes nothing and returns `false` once its owner is gone.
        [[nodiscard]] bool push(lua_State* L) const;

      private:
        lua_State* state;
        Reference strong;
        lua_Integer key = 0;
    };

    // A link that stands for something with an owner of its own outside Lua, such as an owner of the plugin contract, which retires with the owner that holds the link.
    class RetiringLink : public haylen::core::Connection::Link {
      public:
        virtual void setRetiring(bool value) = 0;
    };

    // Makes the owner at index the owner of what registers without an owner while the scope lives, or no owner with an index of 0, and restores the previous one. The code under it calls Lua through protected calls, so a failure leaves the Lua state as the scope expects it.
    class DefaultScope final {
      public:
        DefaultScope(lua_State* L, int owner);
        ~DefaultScope();

        DefaultScope(const DefaultScope&) = delete;
        DefaultScope& operator=(const DefaultScope&) = delete;

      private:
        lua_State* state;
        Reference previous;
    };

    // A listener that a binding registers: its owner on the stack, or 0 without one, the lifetime its connection ends with and its function, which a registration without a Lua function leaves empty.
    struct Listener {
        int owner = 0;
        haylen::core::Lifetime lifetime{};
        std::shared_ptr<Function> function{};
    };

    // Raises a Lua error unless the value at index can own things, which tables and userdata can.
    static void checkOwner(lua_State* L, int index);

    // Reads a listener from the function at `function` and the optional `{owner = owner}` table at `options`, taking the default owner without one, which it pushes, or the value at `fallback` when there is no default owner either, or none with a `fallback` of 0.
    [[nodiscard]] static Listener readListener(lua_State* L, int function, int options, int fallback = 0);

    // Reads the owner of a registration without a Lua function from the optional `{owner = owner}` table at `options` the way `readListener` does, and leaves the function of the listener empty.
    [[nodiscard]] static Listener readOwner(lua_State* L, int options, int fallback = 0);

    // Reads the owner of a registration whose options hold more than `owner`, read by `fields`, the way `readOwner` does.
    [[nodiscard]] static Listener readOwner(lua_State* L, const std::optional<Options>& fields, int fallback = 0);

    // Reads the function that the option `name` holds, such as `onProgress`, which the owner of the options keeps, or returns null without one.
    [[nodiscard]] static std::shared_ptr<Function> readCallback(lua_State* L, const std::optional<Options>& fields, const char* name);

    // Pushes the owner that the `owner` option names, which it checks, or the default owner when the options name none or there are no options, and returns its index, or returns 0 and pushes nothing when there is neither.
    static int pushOwner(lua_State* L, const std::optional<Options>& fields);

    // Ends the connection of the listener with its owner, or with the scripts of the app without one, and pushes the connection, which the binding returns.
    static void pushConnection(lua_State* L, const Listener& listener, haylen::core::Connection connection);
    static void pushConnection(lua_State* L, int owner, haylen::core::Connection connection);

    // Notes that the object at the top of the stack, which a function returns, ends with the owner at index, or does nothing with an owner index of 0. Only an object of the default owner is noted, since a reload of a module asks `isHeld` which objects of the module end with its last load.
    static void hold(lua_State* L, int owner);

    // Returns whether `hold` noted that the object at index ends with the owner at index.
    [[nodiscard]] static bool isHeld(lua_State* L, int owner, int object);

    // Pushes the owner that a registration without an `owner` option belongs to and returns its index, or returns 0 and pushes nothing when it belongs to none. In development, what a module registers while it runs its top level belongs to the owner of the module, so a reload of the module ends it.
    static int pushDefault(lua_State* L);

    // Makes the table at index the owner of what registers without an owner from now on, or ends that with `nil`, and pushes the previous one.
    static void swapDefault(lua_State* L, int index);

    // Pushes the table of the functions that the owner at index holds for its listeners, or `nil` when it holds none.
    static void pushFunctions(lua_State* L, int owner);

    // Returns the lifetime of the owner at index, which ends as soon as the owner is released or collected. What a binding registers in C++ takes it as its owner, so it never runs once the owner ended, and listeners count as stale from then until they are removed. A released owner gives a new lifetime to what registers after the release.
    [[nodiscard]] static haylen::core::Lifetime getLifetime(lua_State* L, int owner);

    // Reads the function of a field of the table at index, which the owner at index keeps, or an owner index of 0 for none, and returns nothing for a missing field.
    [[nodiscard]] static std::shared_ptr<Function> readFunction(lua_State* L, int table, const char* name, int owner);

    // Ends the connection when the owner at index is released or collected, or when the scripts of the app end with an owner index of 0, since what registers without an owner belongs to them.
    static void add(lua_State* L, int owner, haylen::core::Connection connection);

    // Holds the link, which nothing else keeps alive, and disconnects it when the owner at index is released or collected, or when the scripts of the app end with an owner index of 0.
    static void add(lua_State* L, int owner, std::shared_ptr<haylen::core::Connection::Link> link);

    // Cancels the task when the owner at index is released or collected.
    static void addTask(lua_State* L, int owner, const std::shared_ptr<Task>& task);

    // Marks the owner at index as one that is about to end, or takes the mark back when it stays, which `haylen::core::Lifetime::isRetiring` tells of its lifetime, so the code that takes its place adds things under the names that it holds.
    static void setRetiring(lua_State* L, int owner, bool value);

    // Ends the lifetime of the owner at index and everything it holds right now.
    static void release(lua_State* L, int owner);

    // Ends everything that the scripts of the app registered as the app stops, with an owner or without one: every task first, so nothing of the app resumes, then every connection and then every link, the owners made last first. A step that fails is reported and the others still run. From then on nothing registers anymore: every registration throws `std::runtime_error` with a sentence that says that the app is stopping, since code of the app that runs while its tasks close could otherwise register without end.
    static void releaseAll(lua_State* L);

    // Returns whether `releaseAll` ran, so the scripts take no registration anymore.
    [[nodiscard]] static bool areEnding(lua_State* L);

    // Pushes the table of the registry under the name, which holds its keys, its values or both weakly as the mode `k`, `v` or `kv` says, and creates it on the first use.
    static void pushWeakTable(lua_State* L, const char* name, const char* mode);

  private:
    static constexpr std::array<std::string_view, 1> kListenerFields{"owner"};
    static constexpr const char* kScopes = "haylen.owners";
    static constexpr const char* kFunctions = "haylen.ownedFunctions";
    static constexpr const char* kFunctionScopes = "haylen.ownedFunctionScopes";
    static constexpr const char* kScopeType = "haylen.OwnerScope";
    static constexpr const char* kDefault = "haylen.defaultOwner";
    static constexpr const char* kScripts = "haylen.scriptsOwner";
    static constexpr const char* kEnding = "haylen.scriptsEnding";
    static constexpr const char* kHeld = "haylen.heldObjects";

    // Pushes the owner that the `owner` option names, which it checks, and returns its index, or returns 0 and pushes nothing when the options name none.
    static int pushNamedOwner(lua_State* L, const std::optional<Options>& fields);

    struct Scope {
        static constexpr std::size_t kTaskSweep = 64;

        haylen::core::ConnectionScope connections{};
        std::vector<std::shared_ptr<haylen::core::Connection::Link>> links{};
        std::vector<std::weak_ptr<Task>> tasks{};
        std::size_t sweepTasksAt = kTaskSweep;
        haylen::core::FrameQueue* queue = nullptr;
        haylen::core::LifetimeSource lifetime{};
        lua_Integer order = 0;

        // Whether something took the lifetime, which then has to end with the owner even when the scope holds nothing else.
        bool lent = false;

        [[nodiscard]] bool empty() const noexcept {
            return connections.empty() && links.empty() && tasks.empty();
        }
    };

    static void cancelTasks(const std::vector<std::weak_ptr<Task>>& tasks);
    static void disconnectLinks(const std::vector<std::shared_ptr<haylen::core::Connection::Link>>& links);

    // Stops the tasks and then the connections before the links, so no code of the owner resumes or hears a signal while its links end, such as the dismissal of a presentation it presented.
    static void endHeld(std::vector<std::weak_ptr<Task>> tasks, std::vector<std::shared_ptr<haylen::core::Connection::Link>> links, haylen::core::ConnectionScope& connections);

    static void requireRunning(lua_State* L);

    // Pushes the owner of what registers without an owner, which lives as long as the Lua state.
    static void pushScripts(lua_State* L);

    // Pushes a table that keeps every scope that holds something or lent its lifetime while they end, and returns them, the ones made last first.
    static std::vector<Scope*> pushHolding(lua_State* L);

    // Pushes the scope userdata of the owner and returns its scope, creating it on the first use.
    static Scope& pushScope(lua_State* L, int owner);

    // Pushes the owner at index, which it checks, or the scripts of the app with an owner index of 0, and then its scope, which it returns.
    static Scope& pushHolder(lua_State* L, int owner);

    // Returns the scope of the owner without creating one, or null.
    [[nodiscard]] static Scope* findScope(lua_State* L, int owner);

    // Returns the scope of an entry of the table of scopes, or null for an entry without one and for a scope that the collector already ended.
    [[nodiscard]] static Scope* readScope(lua_State* L, int index);

    static int collectScope(lua_State* L);
};

} // namespace haylen::lua
