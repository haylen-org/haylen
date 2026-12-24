#pragma once

#include <lua.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::lua::development {

// What the Lua code of an app in development, or of an app that another app embeds, may use: the time it may run each time the host enters the engine, such as for a frame, the start of the app or an event, so code that never ends stops the app instead of freezing the platform, and the memory of its Lua state. A count hook on every coroutine reads the clock every few hundred instructions, and the allocator of the state refuses memory past the budget, which runs the budget out unless an emergency collection of Lua makes room for the growth. Once the time or the memory ran out, the budget cancels the app through the engine with an error that names the code that ran out of it, and from then on every instruction of the app raises that error again. So no `pcall`, `xpcall` or coroutine of the app keeps it, and only a restart runs the app again. Only the host sets the time, and the app has no way to reach it. Only an app in development and an embedded app have a budget, so an app that ships on its own never hooks its Lua for it. Each Lua state reaches its own budget through its allocator, so the app of the window and the apps it embeds keep budgets of their own, and the time of an entry of an embedded app, which runs inside an entry of the app around it, never counts against the app around it.
class ExecutionBudget final : public haylen::core::Engine::EntryObserver {
  public:
    // Cancels the app with the error of the budget that ran out.
    using Cancel = std::function<void(const haylen::core::AppError& error)>;

    // Names the step of the engine that runs now, such as `update` or `reload`, or answers an empty text where the step of the host names it.
    using StageReader = std::function<std::string_view()>;

    // The instructions between two looks at the clock, few enough that a look comes well within a millisecond and many enough that the clock costs nothing that shows.
    static constexpr int kCheckInstructions = 400;

    ExecutionBudget() = default;
    ~ExecutionBudget() override;

    ExecutionBudget(const ExecutionBudget&) = delete;
    ExecutionBudget& operator=(const ExecutionBudget&) = delete;

    // What the budget allows: the time of each entry and the bytes of the Lua state.
    struct Limits {
        std::chrono::milliseconds time{};
        std::uint64_t memory = 0;
    };

    // Times a call of the host into the engine from its start to its end under the name of its step. A call inside another one keeps the time of the outer one, and the entry of another budget that runs inside it holds its clock until that entry ends.
    void enter(std::string_view stage) noexcept override;
    void leave() noexcept override;

    // Starts timing the Lua state of an app with the limits, hooks every coroutine it holds, while new coroutines take the hook of the one that creates them, and counts its memory from what it holds already. A new app starts with a whole budget.
    void attach(lua_State* L, Limits value, Cancel cancel, StageReader stage);
    void detach() noexcept;

    // Keeps timing the Lua state while the app stops and its state closes, but cancels no app any more. The code that stops the app gets its whole time again and, beyond what the state holds, room for a share of the memory budget, so an app whose memory ran out can still end what it holds.
    void finishApp() noexcept;

    // The share of the memory budget that the code that stops an app may take beyond what the state holds, as a divisor of the budget.
    static constexpr std::size_t kStopMemoryShare = 4;

    // The share of the memory budget that the state may take past it until the app is cancelled, as a divisor of the budget. The code of the engine that hands the app a value, such as the table of an event, runs outside any protected call, where a refusal of memory would end the process.
    static constexpr std::size_t kReserveMemoryShare = 4;

    [[nodiscard]] bool isExhausted() const noexcept {
        return exhausted;
    }

    // The hook mask and count that every coroutine of a state with a budget needs, which the tracer of the debugger adds to its own hooks, or none for a state without one.
    [[nodiscard]] static int getMask(lua_State* L) noexcept;
    [[nodiscard]] static int getCount(lua_State* L) noexcept;

    // Gives the coroutine the hook of the budget of its state alone, or no hook for a state without one, such as once the tracer no longer watches it.
    static void hook(lua_State* L);

    // Looks at the clock on a count event of any hook of the coroutine, and raises the error of the budget once it ran out.
    static void check(lua_State* L);

    // Stops the clock of the entry of the budget of the state while the debugger halts the app, since a halt waits for the person, so code of the app that an evaluation runs meanwhile never finds the budget spent.
    static void suspend(lua_State* L) noexcept;

    // Gives the entry of the budget of the state that runs its whole time again, such as once a halt of the debugger ended.
    static void renew(lua_State* L) noexcept;

    // Replaces `xpcall` with one whose message handler of the app no longer runs once the budget ran out. Lua calls a message handler with the hooks off when the error rises inside a hook, so a handler that never ends would otherwise escape the budget.
    static void guardMessageHandlers(lua_State* L);

    // Replaces `setmetatable` and `debug.setmetatable` with versions that wrap the `__gc` function of the metatable they set in a function that runs it in a coroutine of its own. Lua turns the hooks of a thread off while it runs a finalizer, and a new coroutine starts with them on, so the budget stops a finalizer that never ends like any other code.
    static void guardFinalizers(lua_State* L);

  private:
    using Clock = std::chrono::steady_clock;

    // The budget whose entry runs on the thread now, which an entry of another budget inside it holds until it ends.
    static inline thread_local ExecutionBudget* running = nullptr;

    // The budget attached to the state, whose allocator it is, or none.
    [[nodiscard]] static ExecutionBudget* find(lua_State* L) noexcept;
    void hold() noexcept;
    void resume() noexcept;

    static void onHook(lua_State* L, lua_Debug* ar);

    // Adds the count of the budget to the hooks of the coroutine, or gives it the hook of the budget alone where it has none.
    static void watch(lua_State* thread);

    // Makes every coroutine of the state look at the budget on every instruction once it ran out, so a coroutine that waited meanwhile raises the error before it runs code of the cancelled app.
    void watchEveryInstruction(lua_State* L) noexcept;
    static int watchCoroutines(lua_State* L);
    void keepError(lua_State* L);
    static int callGuarded(lua_State* L);
    static int finishGuarded(lua_State* L, int status, lua_KContext context);
    static int handleGuarded(lua_State* L);
    static void guardMetatableFunction(lua_State* L, int table, const char* name);
    static int setGuardedMetatable(lua_State* L);
    static int runFinalizer(lua_State* L);
    static void* allocate(void* data, void* block, std::size_t oldSize, std::size_t newSize);
    void exhaust(lua_State* L, const std::string& reason, haylen::core::AppError::Code code);
    [[nodiscard]] std::string readCurrentStage() const;
    [[nodiscard]] std::string describeMemory() const;
    [[nodiscard]] static std::string describe(const std::string& reason, const std::string& stage);

    // Cancels an app whose memory ran out where no code of the app ran again to raise it, such as when the failed allocation ended the call of the host.
    void cancelForMemory() noexcept;

    lua_State* state = nullptr;
    Limits limits;
    lua_Alloc baseAllocator = nullptr;
    void* baseData = nullptr;
    std::size_t used = 0;

    // A growth that the allocator refused. Lua asks for it again right after an emergency collection when it can, so the next growth tells whether the collection made room.
    struct Refusal {
        void* block = nullptr;
        std::size_t oldSize = 0;
        std::size_t newSize = 0;

        friend bool operator==(const Refusal&, const Refusal&) = default;
    };

    // Whether the state needs more memory than its budget, also after an emergency collection, and the refusal whose retry the next growth may be.
    bool memoryExhausted = false;
    std::optional<Refusal> refusal;
    std::string memoryStage;
    Cancel cancelApp;
    StageReader readStage;
    Clock::time_point deadline = Clock::time_point::max();
    std::optional<Clock::duration> held;
    ExecutionBudget* outer = nullptr;
    std::string_view entryStage;
    int entries = 0;
    bool exhausted = false;
    bool walking = false;
    std::string message;
};

} // namespace haylen::lua::development
