#include "development/Debugger.hpp"

#include <cstdint>
#include <exception>
#include <optional>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "development/Breakpoints.hpp"
#include "development/Evaluation.hpp"
#include "development/ExecutionBudget.hpp"
#include "development/HaltedStack.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/platform/DevelopmentSession.hpp"

namespace haylen::lua::development {

Debugger::Debugger(haylen::platform::DevelopmentSession& developmentSession, Send sender, Pump pumper) : session(developmentSession), send(std::move(sender)), pump(std::move(pumper)) {}

Debugger::~Debugger() = default;

Debugger* Debugger::find(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, kRegistryKey);
    auto* debugger = static_cast<Debugger*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    return debugger;
}

void Debugger::attach(lua_State* L) {
    state = L;
    lua_pushlightuserdata(L, this);
    lua_setfield(L, LUA_REGISTRYINDEX, kRegistryKey);
    tracer.attach(L);
}

void Debugger::detach() noexcept {
    tracer.detach();
    forgetValues();
    state = nullptr;
}

// The values live in the Lua state of the app, so they go while it still exists.
void Debugger::forgetValues() noexcept {
    keptError.reset();
    evaluated.reset();
}

// A message that is no request of the protocol reaches nothing, since the client only ever sends requests.
void Debugger::receive(haylen::core::Json message) {
    const bool request = message.is_object() && message.contains("type") && message.at("type") == "request";
    const bool named = request && message.contains("command") && message.at("command").is_string();
    const bool numbered = request && (!message.contains("seq") || message.at("seq").is_number_integer());
    if (!named || !numbered) {
        haylen::core::Log::warning("The debugger received a message that is no request of the Debug Adapter Protocol.");
        return;
    }

    if (!session.canHaltFrames()) {
        handleBetweenFrames(message);
        return;
    }

    inbox.push_back(std::move(message));
}

// Nothing protects the calls into Lua between two frames, so an app that ran out of memory fails the request instead of ending the process.
void Debugger::handleBetweenFrames(const haylen::core::Json& request) {
    if (state == nullptr) {
        handle(request, nullptr);
        return;
    }

    try {
        lua::Runtime::protectedRun(state, [this, &request](lua_State* L) { handle(request, L); });
    } catch (const std::exception& error) {
        fail(request, std::string("The debugger could not answer the request. ") + haylen::core::ExceptionText::describe(error));
    }
}

void Debugger::update(lua_State* L) {
    tracer.beginFrame();

    while (!inbox.empty()) {
        const haylen::core::Json request = std::move(inbox.front());
        inbox.pop_front();
        handle(request, L);
    }
}

void Debugger::endFrame() {
    if (state == nullptr || !tracer.dropEndedStep()) {
        return;
    }

    tracer.refresh(state);
    output("The coroutine of the step ended and no Lua code of the app ran after it in the frame, so the app goes on.\n");
    sendEvent("continued", {{"threadId", kThreadId}, {"allThreadsContinued", true}});
}

void Debugger::reset() {
    attached = false;
    tracer.getBreakpoints().clear();
    tracer.setErrorsWatched(false);
    tracer.setStep(Tracer::Step::None);
    inbox.clear();
    forgetValues();

    if (state != nullptr) {
        tracer.refresh(state);
    }

    if (isHalted()) {
        next = Resume::Continue;
    }
}

void Debugger::output(const std::string& text, const std::string& path, int line) {
    haylen::core::Json body{{"category", "console"}, {"output", text}};
    if (!path.empty()) {
        body["source"] = {{"name", path.substr(path.rfind('/') + 1)}, {"path", path}};
        body["line"] = line;
    }

    sendEvent("output", std::move(body));
}

void Debugger::keepError(lua_State* thread, int level, const std::string& text) {
    if (state == nullptr || session.canHaltFrames() || !tracer.areErrorsWatched()) {
        return;
    }

    const CollectorHold hold(thread);
    keptError.reset();
    errorText = text;
    auto view = std::make_unique<HaltedStack>(thread, level, lastReference);
    if (view->keep(lua::Runtime::getMainThread(thread))) {
        keptError = std::move(view);
    }
}

void Debugger::breakHere(lua_State* L) {
    if (attached) {
        tracer.haltHere(L, 1, "The app called \"debug.breakpoint\".");
    }
}

// The collector holds while the app halts, so no finalizer of the app runs while the person looks at its values. The platform may ask the frame to finish, such as when the person quits, and then the app goes on without halting until the next frame.
bool Debugger::halt(const Tracer::Halt& value) {
    if (value.reason == Tracer::Reason::Error) {
        keepError(value.thread, value.level, value.text);
    }

    if (!attached || state == nullptr || !session.canHaltFrames()) {
        return false;
    }

    ExecutionBudget::suspend(value.thread);

    const CollectorHold hold(value.thread);
    halted = value;
    errorText = value.text;
    stack = std::make_unique<HaltedStack>(value.thread, value.level, lastReference);
    next = Resume::None;

    haylen::core::Json body{{"reason", Tracer::ProtocolReasons::name(value.reason)}, {"threadId", kThreadId}, {"allThreadsStopped", true}};
    if (!value.text.empty()) {
        body["text"] = value.text;
        body["description"] = value.text;
    }

    if (!value.breakpoints.empty()) {
        body["hitBreakpointIds"] = value.breakpoints;
    }

    sendEvent("stopped", std::move(body));

    const bool released = waitForResume(value.thread) || !attached;
    stack.reset();

    // The stack of an error unwinds once the app goes on, so a step after an error lets it go on.
    const bool steps = next != Resume::Continue && value.reason != Tracer::Reason::Error;
    if (!steps) {
        tracer.setStep(Tracer::Step::None);
    } else {
        tracer.setStep(next == Resume::In ? Tracer::Step::In : next == Resume::Over ? Tracer::Step::Over : Tracer::Step::Out, value.thread, value.level);
    }

    if (released && attached) {
        sendEvent("continued", {{"threadId", kThreadId}, {"allThreadsContinued", true}});
    }

    return true;
}

bool Debugger::waitForResume(lua_State* thread) {
    while (next == Resume::None) {
        if (session.pumpHaltedEvents()) {
            tracer.suspendUntilFrame();
            output("The app goes on to the end of its frame without halting, since the platform asked it to finish.\n");
            next = Resume::Continue;
            return true;
        }

        pump();

        while (!inbox.empty() && next == Resume::None) {
            const haylen::core::Json request = std::move(inbox.front());
            inbox.pop_front();
            handle(request, thread);
        }

        if (next == Resume::None && inbox.empty()) {
            std::this_thread::sleep_for(kHaltPoll);
        }
    }

    return false;
}

// A request whose fields have other types than the protocol gives them fails with a message that names the field, and nothing of it takes effect.
void Debugger::handle(const haylen::core::Json& request, lua_State* L) {
    try {
        const haylen::core::JsonReader reader = haylen::core::JsonReader::fromSubject(request, "request of the debugger");
        dispatch(request, reader.section("arguments"), L);
    } catch (const std::invalid_argument& error) {
        fail(request, error.what());
    }
}

void Debugger::dispatch(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L) {
    const std::string command = request.at("command").get<std::string>();
    if (command == "initialize") {
        respond(request, getCapabilities());
        sendEvent("initialized");
    } else if (command == "attach") {
        attached = true;
        respond(request);
    } else if (command == "launch") {
        fail(request, "The debugger attaches to an app that runs, which \"haylen app run\" starts. Use a configuration whose request is \"attach\".");
    } else if (command == "configurationDone") {
        respond(request);
    } else if (command == "disconnect") {
        reset();
        respond(request);
    } else if (command == "setBreakpoints") {
        setBreakpoints(request, arguments, L);
    } else if (command == "setExceptionBreakpoints") {
        setExceptionBreakpoints(request, arguments, L);
    } else if (command == "threads") {
        respond(request, {{"threads", {{{"id", kThreadId}, {"name", "Lua"}}}}});
    } else if (command == "stackTrace") {
        showFrames(request, arguments);
    } else if (command == "exceptionInfo") {
        describeError(request);
    } else if (command == "scopes" || command == "variables") {
        showValues(request, arguments);
    } else if (command == "evaluate") {
        evaluate(request, arguments, L);
    } else if (command == "continue") {
        resume(request, Resume::Continue);
    } else if (command == "next") {
        resume(request, Resume::Over);
    } else if (command == "stepIn") {
        resume(request, Resume::In);
    } else if (command == "stepOut") {
        resume(request, Resume::Out);
    } else if (command == "pause") {
        pause(request, L);
    } else {
        fail(request, "The debugger does not support the request \"" + command + "\".");
    }
}

// A page of the web runs the app on the thread that delivers every message, so it cannot halt, and only log points and the errors it reports work there. The editor of a page watches the errors without the filter, which is not offered, since a client that knows it waits for a halt.
haylen::core::Json Debugger::getCapabilities() const {
    const bool halts = session.canHaltFrames();
    haylen::core::Json filters = haylen::core::Json::array();
    if (halts) {
        filters.push_back({{"filter", kErrorFilter}, {"label", "Uncaught errors"}, {"description", "Halts where an error rises that no pcall or xpcall of the app catches, before its stack unwinds."}, {"default", true}});
    }

    return {{"supportsConfigurationDoneRequest", true}, {"supportsConditionalBreakpoints", true}, {"supportsHitConditionalBreakpoints", true}, {"supportsLogPoints", true}, {"supportsEvaluateForHovers", true}, {"supportsExceptionInfoRequest", true}, {"exceptionBreakpointFilters", std::move(filters)}};
}

// The development server turns the paths of the client into package paths, such as `source/main.lua`, which name the chunks of the app.
void Debugger::setBreakpoints(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L) {
    const std::string path = arguments.section("source").readText("path", "");
    if (path.empty()) {
        fail(request, "The breakpoints name no source path.");
        return;
    }

    const bool halts = session.canHaltFrames();
    std::vector<Breakpoints::Request> requests;
    std::vector<std::size_t> kept;
    const std::vector<Breakpoints::Request> asked = readBreakpoints(arguments);
    for (std::size_t index = 0; index < asked.size(); ++index) {
        const Breakpoints::Request& entry = asked[index];
        if (!halts && entry.logMessage.empty()) {
            continue;
        }

        kept.push_back(index);
        requests.push_back(entry);
    }

    const std::vector<Breakpoints::Result> results = tracer.getBreakpoints().set(path, requests);
    haylen::core::Json breakpoints = haylen::core::Json::array();
    std::size_t position = 0;
    for (std::size_t index = 0; index < asked.size(); ++index) {
        if (position < kept.size() && kept[position] == index) {
            const Breakpoints::Result& result = results[position++];
            haylen::core::Json item{{"id", result.id}, {"line", result.line}, {"verified", result.verified}};
            if (!result.message.empty()) {
                item["message"] = result.message;
            }

            breakpoints.push_back(std::move(item));
            continue;
        }

        breakpoints.push_back({{"verified", false}, {"line", asked[index].line}, {"message", "A web page cannot halt, since it runs the app on the thread that delivers every message, so only log points work there."}});
    }

    if (state != nullptr) {
        tracer.refresh(L);
    }

    respond(request, {{"breakpoints", std::move(breakpoints)}});
}

void Debugger::setExceptionBreakpoints(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L) {
    bool errors = false;
    if (const std::optional<haylen::core::JsonReader> filters = arguments.find("filters")) {
        filters->requireList();
        for (std::size_t index = 0; index < filters->size(); ++index) {
            errors = errors || filters->item(index).readText() == kErrorFilter;
        }
    }

    tracer.setErrorsWatched(errors);
    if (!errors) {
        keptError.reset();
    }

    if (state != nullptr) {
        tracer.refresh(L);
    }

    respond(request);
}

void Debugger::showFrames(const haylen::core::Json& request, const haylen::core::JsonReader& arguments) {
    const HaltedStack* view = getView();
    if (view == nullptr) {
        fail(request, session.canHaltFrames() ? "The app runs, so it has no stack to show. Pause it first." : "No error left a stack to show.");
        return;
    }

    respond(request, view->getFrames(arguments.readWhole("startFrame", 0), arguments.readWhole("levels", 0)));
}

void Debugger::describeError(const haylen::core::Json& request) {
    if (getView() == nullptr || (isHalted() && halted.reason != Tracer::Reason::Error)) {
        fail(request, "No error stopped the app.");
        return;
    }

    respond(request, {{"exceptionId", kErrorFilter}, {"description", errorText}, {"breakMode", "unhandled"}});
}

// A value of the last evaluation outside a halt belongs to a view of its own, whose references the other view never handed out.
void Debugger::showValues(const haylen::core::Json& request, const haylen::core::JsonReader& arguments) {
    HaltedStack* view = getView();
    haylen::core::Json body;
    if (request.at("command") == "scopes") {
        const int frameId = arguments.readWhole("frameId", 0);
        body = view != nullptr ? view->getScopes(frameId) : haylen::core::Json();
    } else {
        const int reference = arguments.readWhole("variablesReference", 0);
        const int start = arguments.readWhole("start", 0);
        const int count = arguments.readWhole("count", 0);
        body = view != nullptr ? view->getVariables(reference, start, count) : haylen::core::Json();
        if (body.is_null() && evaluated != nullptr) {
            body = evaluated->getVariables(reference, start, count);
        }
    }

    if (body.is_null()) {
        const bool runs = view == nullptr && evaluated == nullptr && session.canHaltFrames();
        fail(request, runs ? "The app runs, so it has no values to show. Pause it first." : "The frame or the variable no longer exists.");
        return;
    }

    respond(request, std::move(body));
}

// An evaluation while the app runs sees the globals, and one in a frame of a halt or of the last error sees that frame. Its value opens in the client until the halt ends, or outside a halt until the next evaluation.
void Debugger::evaluate(const haylen::core::Json& request, const haylen::core::JsonReader& arguments, lua_State* L) {
    if (state == nullptr) {
        fail(request, "No app runs, so nothing can be evaluated.");
        return;
    }

    const std::string expression = arguments.readText("expression", "");
    const int top = lua_gettop(L);
    const int frameId = arguments.readWhole("frameId", 0);
    if (HaltedStack* frames = getView(); frames != nullptr && frameId > 0) {
        if (!frames->pushEnvironment(frameId)) {
            fail(request, "The frame no longer exists.");
            return;
        }
    } else {
        lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    }

    const Evaluation::Result result = Evaluation::run(L, -1, expression);
    if (!result.ok) {
        lua_settop(L, top);
        fail(request, result.error);
        return;
    }

    if (!isHalted()) {
        evaluated = std::make_unique<HaltedStack>(L, 0, lastReference);
    }

    HaltedStack& view = isHalted() ? *stack : *evaluated;
    haylen::core::Json body{{"result", ""}, {"variablesReference", 0}};
    for (int index = 0; index < result.count; ++index) {
        const int value = lua_gettop(L) - result.count + 1 + index;
        if (result.count == 1) {
            const haylen::core::Json variable = view.describe("", value);
            body = {{"result", variable.at("value")}, {"type", variable.at("type")}, {"variablesReference", variable.at("variablesReference")}};
            break;
        }

        body["result"] = body.at("result").get<std::string>() + (index > 0 ? ", " : "") + HaltedStack::formatValue(L, value);
    }

    lua_settop(L, top);
    respond(request, std::move(body));
}

void Debugger::resume(const haylen::core::Json& request, Resume value) {
    if (!isHalted()) {
        if (value == Resume::Continue) {
            respond(request, {{"allThreadsContinued", true}});
            return;
        }

        fail(request, "The app runs, so it cannot step. Pause it first.");
        return;
    }

    next = value;
    respond(request, value == Resume::Continue ? haylen::core::Json{{"allThreadsContinued", true}} : haylen::core::Json::object());
}

// A pause halts at the next line of the app that runs, in any coroutine.
void Debugger::pause(const haylen::core::Json& request, lua_State* L) {
    if (!session.canHaltFrames()) {
        fail(request, "A web page cannot halt, since it runs the app on the thread that delivers every message.");
        return;
    }

    if (!isHalted()) {
        tracer.setStep(Tracer::Step::Pause);
        if (state != nullptr) {
            tracer.refresh(L);
        }
    }

    respond(request);
}

void Debugger::respond(const haylen::core::Json& request, haylen::core::Json body) {
    send({{"seq", ++sequence}, {"type", "response"}, {"request_seq", request.value("seq", 0)}, {"success", true}, {"command", request.at("command")}, {"body", std::move(body)}});
}

void Debugger::fail(const haylen::core::Json& request, const std::string& message) {
    send({{"seq", ++sequence}, {"type", "response"}, {"request_seq", request.value("seq", 0)}, {"success", false}, {"command", request.at("command")}, {"message", message}, {"body", {{"error", {{"id", 1}, {"format", message}}}}}});
}

void Debugger::sendEvent(const std::string& event, haylen::core::Json body) {
    send({{"seq", ++sequence}, {"type", "event"}, {"event", event}, {"body", std::move(body)}});
}

// The breakpoints of a request, each with its line and the condition, the count of hits and the log message it may have.
std::vector<Breakpoints::Request> Debugger::readBreakpoints(const haylen::core::JsonReader& arguments) {
    std::vector<Breakpoints::Request> asked;
    const std::optional<haylen::core::JsonReader> list = arguments.find("breakpoints");
    if (!list) {
        return asked;
    }

    list->requireList();
    for (std::size_t index = 0; index < list->size(); ++index) {
        const haylen::core::JsonReader item = list->item(index);
        item.requireObject();
        asked.push_back({.line = item.readWhole("line", 0), .condition = item.readText("condition", ""), .hitCondition = item.readText("hitCondition", ""), .logMessage = item.readText("logMessage", "")});
    }

    return asked;
}

} // namespace haylen::lua::development
