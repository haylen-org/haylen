#pragma once

#include <lua.hpp>

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "development/Breakpoints.hpp"
#include "development/Tracer.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::platform {
class DevelopmentSession;
}

namespace haylen::lua::development {

class HaltedStack;

// The Lua debugger of an app in development, which a client of the Debug Adapter Protocol, such as an editor, drives through the development server, or the editor of a page through its contract: breakpoints with conditions, counts of hits and log messages, pauses, steps, halts on errors that no protected call of the app catches, the stack with its scopes and values, and evaluations. It belongs to the development session, so its client, its breakpoints and the errors it watches outlive every app that restarts under it, and it follows the Lua state of the app that runs from `attach` to `detach`. A halt holds the frame thread inside the code of the app while the host keeps the platform responsive and the requests of the client still arrive, and nothing else of the app runs. A host whose frames cannot halt, such as the web, keeps the log points, refuses the breakpoints that halt, and keeps the stack of the last watched error with its scopes and values, which the client looks at while the app runs on.
class Debugger final {
  public:
    // Hands a message of the protocol to the client.
    using Send = std::function<void(const haylen::core::Json& message)>;

    // Delivers what the client sent since the last call, through `receive`, while the app halts.
    using Pump = std::function<void()>;

    // The time between two looks at the platform and the client while the app halts.
    static constexpr std::chrono::milliseconds kHaltPoll{10};

    // The one thread that the client sees, since the coroutines of Lua take turns on the frame thread.
    static constexpr int kThreadId = 1;

    // The session tells whether the frames of the platform may halt and keeps the platform responsive during a halt.
    Debugger(haylen::platform::DevelopmentSession& developmentSession, Send send, Pump pump);
    ~Debugger();

    Debugger(const Debugger&) = delete;
    Debugger& operator=(const Debugger&) = delete;

    // Queues a message of the client, which the next frame or the halt handles in order, on the frame thread. Where the frames cannot halt, messages arrive only between frames, so each one is handled at once, also while no app runs or the app is paused.
    void receive(haylen::core::Json message);

    // Handles the requests that arrived while the app runs, at the start of a frame of the app whose Lua state is `L`.
    void update(lua_State* L);

    // Tells the client at the end of a frame that the app goes on when the coroutine of a step ended and no code of the app ran after it.
    void endFrame();

    // Follows the Lua state of an app from before its code runs until it closes.
    void attach(lua_State* L);
    void detach() noexcept;

    // Forgets the client with its breakpoints, the errors it watches and its steps, and lets a halted app go on, such as when the client leaves or the connection to it ends.
    void reset();

    [[nodiscard]] bool isHalted() const noexcept {
        return stack != nullptr;
    }

    // Whether a client attached, which a halt needs.
    [[nodiscard]] bool isAttached() const noexcept {
        return attached;
    }

    // Halts the coroutine at the caller of the native function that runs, as `debug.breakpoint` asks, while a client is attached.
    void breakHere(lua_State* L);

    // Shows the text in the console of the client, with the package path and the line it comes from, if any.
    void output(const std::string& text, const std::string& path = {}, int line = 0);

    // Keeps the stack of an error that no protected call of the app catches, from the level of the coroutine on, before it unwinds, where the frames cannot halt and the client watches the errors.
    void keepError(lua_State* thread, int level, const std::string& text);

    // Holds the frame thread at the halt until the client lets the app go on, then sets the step it asked for, and returns whether the app halted, which needs an attached client and a platform whose frames can halt. The tracer calls it.
    [[nodiscard]] bool halt(const Tracer::Halt& value);

    // The debugger that follows the Lua state, or null while none does.
    [[nodiscard]] static Debugger* find(lua_State* L);

  private:
    static constexpr const char* kRegistryKey = "haylen.debugger";

    // The exception filter of the protocol that halts on errors that no protected call of the app catches.
    static constexpr const char* kErrorFilter = "uncaught";

    // What the client asked the halted app to do next.
    enum class Resume : std::uint8_t {
        None,
        Continue,
        In,
        Over,
        Out,
    };

    // Holds the collector while the debugger looks at the values of the app, so no finalizer of the app runs meanwhile.
    class CollectorHold final {
      public:
        explicit CollectorHold(lua_State* L) noexcept : state(L), collecting(lua_gc(L, LUA_GCISRUNNING) != 0) {
            lua_gc(state, LUA_GCSTOP);
        }
        ~CollectorHold() {
            if (collecting) {
                lua_gc(state, LUA_GCRESTART);
            }
        }

        CollectorHold(const CollectorHold&) = delete;
        CollectorHold& operator=(const CollectorHold&) = delete;

      private:
        lua_State* state;
        bool collecting;
    };

    // Handles the requests of the client until it tells the halted app what to do next, and returns whether the platform released the halt instead.
    [[nodiscard]] bool waitForResume(lua_State* thread);
    void handle(const haylen::core::Json& request, lua_State* L);
    void handleBetweenFrames(const haylen::core::Json& request);
    void dispatch(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L);
    void respond(const haylen::core::Json& request, haylen::core::Json body = haylen::core::Json::object());
    void fail(const haylen::core::Json& request, const std::string& message);
    void sendEvent(const std::string& event, haylen::core::Json body = haylen::core::Json::object());

    [[nodiscard]] haylen::core::Json getCapabilities() const;
    void setBreakpoints(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L);
    void setExceptionBreakpoints(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L);
    void describeError(const haylen::core::Json& request);
    void showFrames(const haylen::core::Json& request, const haylen::core::JsonReader& arguments);
    void showValues(const haylen::core::Json& request, const haylen::core::JsonReader& arguments);
    void evaluate(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L);
    void resume(const haylen::core::Json& request, Resume value);
    void pause(const haylen::core::Json& request, lua_State* L);

    // A field of another type than the protocol gives it throws `std::invalid_argument` with a sentence that names it, which fails the request.
    [[nodiscard]] static std::vector<Breakpoints::Request> readBreakpoints(const haylen::core::JsonReader& arguments);

    // The view whose frames the client looks at: the stack of the halt, or else the stack that the last error left, or null without either.
    [[nodiscard]] HaltedStack* getView() const noexcept {
        return stack != nullptr ? stack.get() : keptError.get();
    }
    void forgetValues() noexcept;

    haylen::platform::DevelopmentSession& session;
    Send send;
    Pump pump;
    Tracer tracer{*this};
    lua_State* state = nullptr;
    std::deque<haylen::core::Json> inbox;
    std::int64_t sequence = 0;
    bool attached = false;

    // What exists only while the app halts: the halt, the view of its stack and what the client asked for next.
    Tracer::Halt halted;
    std::unique_ptr<HaltedStack> stack;
    Resume next = Resume::None;

    // The last reference to a value that a view handed out, the text of the error that halted the app or whose stack stays, that stack, and the values of the last evaluation outside a halt, which open until the next one.
    int lastReference = 0;
    std::string errorText;
    std::unique_ptr<HaltedStack> keptError;
    std::unique_ptr<HaltedStack> evaluated;
};

} // namespace haylen::lua::development
