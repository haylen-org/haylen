#pragma once

#include <lua.hpp>

#include <cstdint>
#include <exception>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua {

class Task;

// The base of the providers of the services and interfaces of the plugin contract that a Lua table gives, which `haylen engine contract` generates for every service and interface whose functions all run on the frame thread: the services that the plugin file of a plugin provides or wraps, and the objects that scripts hand to the C++ layer as tables. Each function calls the method of the same name of the table, with the arguments of the call as Lua values and its result read back from the value that the method returns.
class ScriptedProvider : public std::enable_shared_from_this<ScriptedProvider> {
  public:
    // How the table of an answer says that its call failed, by the names of its fields, as the key `failure` of its struct in the description of the contract tells, where a name is null for what the answer does not hold.
    struct FailedAnswer {
        // The field with the answer that holds the other fields, for an answer that wraps another one.
        const char* holder;
        // The field with the state of the call and the states of a failure, the first one for every code that names none of them.
        const char* state;
        std::span<const std::string_view> states;
        const char* code;
        const char* message;
        // The field that takes the value of the same name from the data of the failure.
        const char* data;
    };

    virtual ~ScriptedProvider();

    ScriptedProvider(const ScriptedProvider&) = delete;
    ScriptedProvider& operator=(const ScriptedProvider&) = delete;

    // The object of the provider, which the plugin set hands to the plugins that require the service, or which the C++ layer receives in place of the table.
    [[nodiscard]] virtual HaylenObject getProvidedObject() noexcept = 0;

    // Where the host writes the object that the provider of a service stands in front of when its plugin wraps the service, or null for the provider of an interface, which wraps nothing.
    [[nodiscard]] virtual HaylenObject* findProvidedInner() noexcept {
        return nullptr;
    }

    // What the table at the index lacks of the functions that the service or the interface needs, as a sentence names it, such as `the function "make"`, or an empty text for a table that is whole. Whoever takes a table asks before it binds it.
    [[nodiscard]] virtual std::string findMissing(lua_State* L, int index) const;

    // Takes the table whose methods the provider calls, from the start of the plugin until it stops.
    void bindTable(Reference value) noexcept;

    // Lets go of the table, and of the tables that its methods returned as objects, before their Lua state closes.
    void unbindTable() noexcept;

    // Makes the provider live until its caller releases its object, also once whoever made it is gone, since a caller lets go of an object when it is done with it, such as a tween that ends after the plugin of its motion stopped.
    static void holdUntilRelease(const std::shared_ptr<ScriptedProvider>& provider) noexcept;

    // Whether the provider gives the interface from this table, which `lua_topointer` tells apart, so a table that a script returns again keeps its one provider.
    [[nodiscard]] bool gives(std::string_view service, const void* value) const noexcept;

    // Whether the caller released the object and nothing of the provider runs or waits any more, so what keeps the provider may end it.
    [[nodiscard]] bool isFinished() const noexcept;

  protected:
    explicit ScriptedProvider(std::string_view service) noexcept : serviceName(service) {}

    // Calls the method `function` of the table in a protected call on the main thread of its state, where `body` pushes the arguments, calls `callMethod` and reads the result, so a failure of the method or of the reading of its result throws `core::AppError` with its stack. A table without the method throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED`, so a caller that can do without it goes on.
    template <typename Body> void runMethod(const char* function, Body&& body) const {
        if (!tryMethod(function, std::forward<Body>(body))) {
            failMissing(function);
        }
    }

    // Calls the method like `runMethod` and returns whether the table has it, for a function that the interface lets a provider leave out.
    template <typename Body> [[nodiscard]] bool tryMethod(const char* function, Body&& body) const {
        lua_State* L = requireState(function);
        const Call call(*this);
        bool given = false;

        // clang-format off
        Runtime::protectedRun(L, [this, function, &body, &given](lua_State* running) {
            given = pushMethod(running, function);
            if (given) {
                ValueCheck::inFunction(function, [&body, running] { body(running); });
            }
        });
        // clang-format on
        return given;
    }

    // Names the first of the functions that the table at the index lacks as `findMissing` does.
    [[nodiscard]] static std::string nameMissing(lua_State* L, int index, std::initializer_list<const char*> functions);

    // Whether the table at the index has the method.
    [[nodiscard]] static bool hasMethod(lua_State* L, int index, const char* function);

    // Calls the method that `runMethod` pushed, with the table as its first argument before the arguments that the body pushed.
    static void callMethod(lua_State* L, int arguments, int results);

    // Calls the method `function` like `callMethod` when its last argument is the completion of the call, which what the method returns completes: a table at once, a promise once it settles, while `nil` leaves the completion to the method. A promise that rejects completes the call with the failed answer that `failure` describes. An answer that cannot say that it failed completes empty, and the rejection becomes an error of the app like an error that the method raises, unless it is a cancellation. The wait ends when the provider lets its table go.
    void callCompleting(lua_State* L, const char* function, int arguments, const FailedAnswer& failure = {});

    // Whether the provider has its table, without which a release has no method to call, since the table went with its plugin.
    [[nodiscard]] bool isBound() const noexcept {
        return table.isValid();
    }

    // Lets go of the tables of the objects that the methods of the table returned, for a provider that keeps such objects.
    virtual void unbindObjects() noexcept {}

    // Reports the failure of a function that answers its caller no error, which the error screen shows as a failure of the plugin, while the function answers the empty value of its result.
    void reportFailure(const std::exception& failure) const noexcept;

    // Lets go of the table once the caller released the object, after which no call reaches the provider. The provider may end inside this call, so nothing of it is used afterwards.
    void finish() noexcept;

  private:
    // Counts the calls into the table that run, so a provider that a script ends from inside one of its own methods stays for them.
    class Call final {
      public:
        explicit Call(const ScriptedProvider& value) noexcept : provider(value) {
            ++provider.runningCalls;
        }
        ~Call() {
            --provider.runningCalls;
        }

        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;

      private:
        const ScriptedProvider& provider;
    };

    // What a call that waits for a promise knows of its answer.
    struct PendingAnswer {
        FailedAnswer failure;
        const char* function = nullptr;
        std::string_view service;
    };

    // The body of the task that waits for the promise at index 1 and hands its answer to the completion at index 2, with the `PendingAnswer` at index 3.
    static int awaitAnswer(lua_State* L);
    static int finishAnswer(lua_State* L, int status, lua_KContext context);

    // Pushes the answer of a promise that rejected with the sentence and the failure at index `reason`.
    static void pushFailedAnswer(lua_State* L, const FailedAnswer& failure, std::string_view sentence, int reason);
    [[noreturn]] static void failAnswer(lua_State* L, int index);

    [[nodiscard]] lua_State* requireState(const char* function) const;

    // Pushes the method and the table, or answers `false` for a table without the method.
    [[nodiscard]] bool pushMethod(lua_State* L, const char* function) const;
    [[noreturn]] void failMissing(const char* function) const;

    void releaseTable() noexcept;

    // Keeps the provider until the end of the frame while one of its methods runs, since a method may end the registration or release the object that kept the provider, whose caller still reads the result out of it once the method returned.
    void keepForRunningCalls() noexcept;

    std::string_view serviceName;
    Reference table;
    // The provider itself while its caller holds its object.
    std::shared_ptr<ScriptedProvider> held;
    lua_State* mainState = nullptr;
    // The tasks that wait for the promises of the calls, which end with the table.
    std::vector<std::weak_ptr<Task>> answers;
    mutable std::uint32_t runningCalls = 0;
    bool ended = false;
};

} // namespace haylen::lua
