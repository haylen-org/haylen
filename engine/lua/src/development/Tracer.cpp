#include "development/Tracer.hpp"

#include <limits>
#include <utility>

#include "development/Debugger.hpp"
#include "development/Evaluation.hpp"
#include "development/ExecutionBudget.hpp"
#include "development/HaltedStack.hpp"
#include "development/ThreadWalk.hpp"
#include "haylen/lua/Runtime.hpp"
#include "varn/async/AsyncModule.h"

namespace haylen::lua::development {

Tracer::~Tracer() {
    detach();
}

void Tracer::attach(lua_State* L) {
    state = L;
    main = lua::Runtime::getMainThread(L);
    current = this;
    hooked = false;
    refresh(L);
}

void Tracer::detach() noexcept {
    if (current == this) {
        current = nullptr;
    }

    state = nullptr;
    main = nullptr;
    hooked = false;
    step = Step::None;
    stepThread = nullptr;
    stepAnchor.reset();
}

void Tracer::setErrorsWatched(bool value) {
    errorsWatched = value;
}

void Tracer::setStep(Step value, lua_State* thread, int level) {
    step = value;
    stepThread = thread;
    stepDepth = thread != nullptr ? HaltedStack::getDepth(thread) - level : 0;
    stepAnchor.reset();

    if (thread != nullptr) {
        lua_pushthread(thread);
        stepAnchor = lua::Reference(thread, -1);
        lua_pop(thread, 1);
    }
}

// A coroutine that stops being watched drops its hook at its next event, so ending a watch costs no walk of the heap, while starting one does, and so does the first watch that needs the returns of the functions.
void Tracer::refresh(lua_State* L) {
    if (state == nullptr) {
        return;
    }

    if (!isWatching()) {
        hooked = false;
        return;
    }

    const bool returns = needsReturns();
    if (!hooked || (returns && !returnsHooked)) {
        hookAll(L);
        hooked = true;
        returnsHooked = returns;
        return;
    }

    returnsHooked = returns;

    lua_Debug info{};
    if (lua_getstack(L, 0, &info) != 0 && lua_getinfo(L, "S", &info) != 0) {
        applyMask(L, getMask(L, info));
    }
}

void Tracer::hookAll(lua_State* L) {
    const int base = LUA_MASKCALL | (needsReturns() ? LUA_MASKRET : 0);
    // clang-format off
    const auto hook = [this, base](lua_State* thread) {
        applyMask(thread, base | (needsAllLines(thread) ? LUA_MASKLINE : 0));
    };
    // clang-format on
    hook(main);

    if (L != main) {
        hook(L);
    }

    ThreadWalk::run(L, hook);

    // The coroutine that runs now goes on in its current function, which no call announces.
    lua_Debug info{};
    if (lua_getstack(L, 0, &info) != 0 && lua_getinfo(L, "S", &info) != 0) {
        applyMask(L, getMask(L, info));
    }
}

bool Tracer::needsAllLines(lua_State* L) const noexcept {
    switch (step) {
    case Step::Pause:
    case Step::In:
        return true;
    case Step::Over:
    case Step::Out:
        return L == stepThread;
    case Step::None:
        return false;
    }

    return false;
}

// The main chunk of a file spans the whole file, and the lines of a function span its definition.
int Tracer::getMask(lua_State* L, const lua_Debug& info) {
    const int mask = LUA_MASKCALL | (needsReturns() ? LUA_MASKRET : 0);
    if (needsAllLines(L)) {
        return mask | LUA_MASKLINE;
    }

    if (breakpoints.empty() || info.what[0] == 'C') {
        return mask;
    }

    const Breakpoints::File* file = breakpoints.find(info.source);
    if (file == nullptr) {
        return mask;
    }

    const bool covered = info.what[0] == 'm' || file->covers(info.linedefined, info.lastlinedefined);
    return covered ? mask | LUA_MASKLINE : mask;
}

// The hooks of the tracer carry the count of the execution budget, since a coroutine has one hook for everything.
void Tracer::applyMask(lua_State* L, int mask) {
    const int full = mask | ExecutionBudget::getMask(L);
    if (lua_gethook(L) != &onHook || lua_gethookmask(L) != full) {
        lua_sethook(L, &onHook, full, ExecutionBudget::getCount(L));
    }
}

void Tracer::onHook(lua_State* L, lua_Debug* ar) {
    if (ar->event == LUA_HOOKCOUNT) {
        ExecutionBudget::check(L);
        return;
    }

    Tracer* tracer = current;
    if (tracer == nullptr || !tracer->isWatching()) {
        ExecutionBudget::hook(L);
        return;
    }

    if (tracer->busy) {
        return;
    }

    switch (ar->event) {
    case LUA_HOOKCALL:
    case LUA_HOOKTAILCALL:
        tracer->enter(L, ar);
        break;
    case LUA_HOOKRET:
        tracer->leave(L, ar);
        break;
    case LUA_HOOKLINE:
        tracer->line(L, ar);
        break;
    default:
        break;
    }
}

// The first call after the coroutine of a step ended comes from the engine or from a message handler, so the step goes on there. A call of the engine on the main thread, with no function around it, tells that whatever the step left there ended, also through an error.
void Tracer::followEntry(lua_State* L) {
    if (step == Step::None) {
        return;
    }

    if (hasStepEnded()) {
        setStep(Step::In, L);
        return;
    }

    lua_Debug caller{};
    if (L == main && L == stepThread && lua_getstack(L, 1, &caller) == 0) {
        stepDepth = std::numeric_limits<int>::max();
    }
}

// Lua calls the message handler of a protected call where an error rises, before the stack unwinds, so a call of the handler of the engine or of the tasks of Varn is an error that no protected call of the app caught. The error value is the argument of the handler.
void Tracer::enter(lua_State* L, lua_Debug* ar) {
    followEntry(L);

    if (!errorsWatched || suspended) {
        lua_getinfo(L, "S", ar);
        applyMask(L, getMask(L, *ar));
        return;
    }

    lua_getinfo(L, "Sf", ar);
    const lua_CFunction function = lua_tocfunction(L, -1);
    lua_pop(L, 1);
    applyMask(L, getMask(L, *ar));

    if (function != &lua::Runtime::handleMessage && function != &varn::async::AsyncModule::capture) {
        return;
    }

    std::string text = "An error rose that no protected call of the app catches.";
    if (lua_getlocal(L, ar, 1) != nullptr) {
        text = Evaluation::describeError(L, -1);
        lua_pop(L, 1);
    }

    halt({.thread = L, .level = 1, .reason = Reason::Error, .text = std::move(text)});
}

// The function that resumed a coroutine returns once the coroutine ended, so a step of that coroutine goes on in the code that called it, while the main thread goes back to the engine and halts at its next line of the app, however deep the engine calls it.
void Tracer::leave(lua_State* L, lua_Debug*) {
    lua_Debug caller{};
    if (lua_getstack(L, 1, &caller) == 0) {
        if (step != Step::None && L == stepThread && L == main) {
            stepDepth = std::numeric_limits<int>::max();
        }

        return;
    }

    if (hasStepEnded()) {
        setStep(step == Step::In ? Step::In : Step::Over, L, 1);
    }

    lua_getinfo(L, "S", &caller);
    applyMask(L, getMask(L, caller));
}

void Tracer::line(lua_State* L, lua_Debug* ar) {
    if (suspended) {
        return;
    }

    if (breakpoints.hasLine(ar->currentline)) {
        lua_getinfo(L, "S", ar);

        if (Breakpoints::File* file = breakpoints.find(ar->source)) {
            Breakpoints::Breakpoint* breakpoint = file->find(ar->currentline);
            if (breakpoint != nullptr && takeBreakpoint(L, *breakpoint, ar->source + 1)) {
                halt({.thread = L, .reason = Reason::Breakpoint, .breakpoints = {breakpoint->id}});
                return;
            }
        }
    }

    if (step != Step::None && isStepDone(L)) {
        halt({.thread = L, .reason = step == Step::Pause ? Reason::Pause : Reason::Step});
    }
}

bool Tracer::hasStepEnded() const noexcept {
    if (step == Step::None || stepThread == nullptr || stepThread == main) {
        return false;
    }

    lua_Debug level{};
    const int status = lua_status(stepThread);
    return status > LUA_YIELD || (status == LUA_OK && lua_getstack(stepThread, 0, &level) == 0);
}

bool Tracer::dropEndedStep() {
    if (!hasStepEnded()) {
        return false;
    }

    setStep(Step::None);
    return true;
}

// A step in goes on into a coroutine that the stepping coroutine resumes, which then holds frames of its own without running.
bool Tracer::isStepDone(lua_State* L) {
    switch (step) {
    case Step::Pause:
        return true;
    case Step::In: {
        lua_Debug level{};
        return L == stepThread || (stepThread != nullptr && lua_status(stepThread) == LUA_OK && lua_getstack(stepThread, 0, &level) != 0);
    }
    case Step::Over:
        return L == stepThread && HaltedStack::getDepth(L) <= stepDepth;
    case Step::Out:
        return L == stepThread && HaltedStack::getDepth(L) < stepDepth;
    case Step::None:
        return false;
    }

    return false;
}

// The condition and the message of a log point run in the frame of the line.
bool Tracer::takeBreakpoint(lua_State* L, Breakpoints::Breakpoint& breakpoint, const std::string& path) {
    if (!breakpoint.condition.empty() && !conditionHolds(L, breakpoint, path)) {
        return false;
    }

    ++breakpoint.hits;

    if (!breakpoint.hit.passes(breakpoint.hits)) {
        return false;
    }

    if (breakpoint.logMessage.empty()) {
        return true;
    }

    const Busy guard(*this);
    debugger.output(interpolate(L, breakpoint.logMessage) + "\n", path, breakpoint.line);
    return false;
}

// A condition whose evaluation fails holds, so the app halts with its error and the person sees why.
bool Tracer::conditionHolds(lua_State* L, const Breakpoints::Breakpoint& breakpoint, const std::string& path) {
    const Busy guard(*this);
    int references = 0;
    HaltedStack stack(L, 0, references);
    if (!stack.pushEnvironment(1)) {
        return false;
    }

    const Evaluation::Result result = Evaluation::run(L, -1, breakpoint.condition);
    if (!result.ok) {
        debugger.output("The condition \"" + breakpoint.condition + "\" of the breakpoint at line " + std::to_string(breakpoint.line) + " failed: " + result.error + "\n", path, breakpoint.line);
        lua_pop(L, 1);
        return true;
    }

    const bool holds = result.count > 0 && lua_toboolean(L, -result.count) != 0;
    lua_pop(L, result.count + 1);
    return holds;
}

// Every expression between braces turns into the text of its first value, or of its error.
std::string Tracer::interpolate(lua_State* L, const std::string& message) {
    int references = 0;
    HaltedStack stack(L, 0, references);
    if (!stack.pushEnvironment(1)) {
        return message;
    }

    const int environment = lua_gettop(L);
    std::string text;
    std::size_t position = 0;
    while (position < message.size()) {
        const std::size_t open = message.find('{', position);
        const std::size_t close = open == std::string::npos ? std::string::npos : message.find('}', open);
        if (close == std::string::npos) {
            text += message.substr(position);
            break;
        }

        text += message.substr(position, open - position);
        const Evaluation::Result result = Evaluation::run(L, environment, std::string_view(message).substr(open + 1, close - open - 1));
        if (!result.ok) {
            text += "(" + result.error + ")";
        } else {
            text += result.count > 0 ? HaltedStack::formatValue(L, -result.count) : "nil";
            lua_pop(L, result.count);
        }

        position = close + 1;
    }

    lua_settop(L, environment - 1);
    return text;
}

// The coroutine takes the hooks it needs once the app goes on, which a step or a change of the breakpoints during the halt may have changed.
void Tracer::halt(Halt value) {
    if (busy || suspended) {
        return;
    }

    lua_State* thread = value.thread;
    bool halted = false;
    {
        const Busy guard(*this);
        halted = debugger.halt(value);
    }

    // Only a halt that waited for the person gives the code its whole budget again, so a breakpoint on a page that cannot halt never lets code outlast it.
    if (halted) {
        ExecutionBudget::renew(thread);
    }

    refresh(thread);
}

void Tracer::haltHere(lua_State* L, int level, std::string text) {
    halt({.thread = L, .level = level, .reason = Reason::Pause, .text = std::move(text)});
}

} // namespace haylen::lua::development
