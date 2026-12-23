#pragma once

#include <exception>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"

struct lua_State;

namespace haylen::lua {

// The base of the providers of the services and interfaces of the plugin contract that a Lua table gives, which `haylen engine contract` generates for every service and interface whose functions all run on the frame thread: the services that the plugin file of a plugin provides or wraps, and the objects that scripts hand to the C++ layer as tables. Each function calls the method of the same name of the table, with the arguments of the call as Lua values and its result read back from the value that the method returns.
class ScriptedProvider {
  public:
    virtual ~ScriptedProvider() = default;

    ScriptedProvider(const ScriptedProvider&) = delete;
    ScriptedProvider& operator=(const ScriptedProvider&) = delete;

    // The object of the provider, which the plugin set hands to the plugins that require the service, or which the C++ layer receives in place of the table.
    [[nodiscard]] virtual HaylenObject getProvidedObject() noexcept = 0;

    // Takes the table whose methods the provider calls, from the start of the plugin until it stops.
    void bindTable(Reference value) noexcept;
    void unbindTable() noexcept;

  protected:
    explicit ScriptedProvider(std::string_view service) noexcept : serviceName(service) {}

    // Calls the method `function` of the table in a protected call on the main thread of its state, where `body` pushes the arguments, calls `callMethod` and reads the result, so a failure of the method or of the reading of its result throws `core::AppError` with its stack. A table without the method throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED`, so a caller that can do without it goes on.
    template <typename Body> void runMethod(const char* function, Body&& body) const {
        lua_State* L = requireState(function);
        bool given = false;

        // clang-format off
        Runtime::protectedRun(L, [this, function, &body, &given](lua_State* running) {
            given = pushMethod(running, function);
            if (given) {
                body(running);
            }
        });
        // clang-format on
        if (!given) {
            failMissing(function);
        }
    }

    // Calls the method that `runMethod` pushed, with the table as its first argument before the arguments that the body pushed.
    static void callMethod(lua_State* L, int arguments, int results);

    // Calls the method like `callMethod` when its last argument is the completion of the call, which what the method returns completes: a table at once, a promise once it resolves, while `nil` leaves the completion to the method.
    static void callCompleting(lua_State* L, int arguments);

    // Reports the failure of a function that answers its caller no error, which the error screen shows as a failure of the plugin, while the function answers the empty value of its result.
    void reportFailure(const std::exception& failure) const noexcept;

  private:
    // Completes the completion of its upvalue with the value that a promise resolved with.
    static int complete(lua_State* L);

    [[nodiscard]] lua_State* requireState(const char* function) const;

    // Pushes the method and the table, or answers `false` for a table without the method.
    [[nodiscard]] bool pushMethod(lua_State* L, const char* function) const;
    [[noreturn]] void failMissing(const char* function) const;

    std::string_view serviceName;
    Reference table;
    lua_State* mainState = nullptr;
};

} // namespace haylen::lua
