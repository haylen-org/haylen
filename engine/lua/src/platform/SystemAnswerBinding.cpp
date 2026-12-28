#include "platform/SystemAnswerBinding.hpp"

#include <lua.hpp>

#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/System.hpp"

namespace haylen::lua::platform {

std::unordered_set<std::string> SystemAnswerBinding::loggedRefusals;

int SystemAnswerBinding::ask(lua_State* L, int options, std::string_view function, const std::function<void(Answer answer)>& call) {
    using State = haylen::platform::SystemAnswer::State;
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    if (promise.begin(L, options, function)) {
        const Answer answer = engine.getSystem().awaitAnswer([&engine, promise](const haylen::platform::SystemAnswer& given) { settle(engine, promise, given); });
        try {
            call(answer);
        } catch (const haylen::core::ContractError& failure) {
            const HaylenResult result = failure.getResult();
            if (result == HAYLEN_RESULT_UNSUPPORTED || result == HAYLEN_RESULT_DENIED) {
                answer({.state = result == HAYLEN_RESULT_DENIED ? State::Denied : State::Unsupported, .message = failure.what()});
            } else {
                promise.reject(haylen::core::Failure::from(failure));
            }
        }
    }

    promise.push(L);
    return 1;
}

void SystemAnswerBinding::settle(haylen::core::Engine& engine, const lua::Promise& promise, const haylen::platform::SystemAnswer& answer, std::optional<std::string> value) {
    if (answer.state == haylen::platform::SystemAnswer::State::Granted) {
        promise.resolve(value ? haylen::core::Json(std::move(*value)) : haylen::core::Json());
        return;
    }

    if (loggedRefusals.insert(answer.message).second) {
        haylen::core::Log::warning("{}", answer.message);
    }

    reject(engine, promise, answer);
}

void SystemAnswerBinding::reject(haylen::core::Engine& engine, const lua::Promise& promise, const haylen::platform::SystemAnswer& answer) {
    lua_State* main = engine.getService<lua::ScriptPlugin>().getState();
    lua_createtable(main, 0, 3);
    lua::Stack::push(main, answer.message);
    lua_setfield(main, -2, "message");
    lua::Stack::push(main, answer.state == haylen::platform::SystemAnswer::State::Denied ? "denied" : "unsupported");
    lua_setfield(main, -2, "code");

    if (!answer.missing.empty()) {
        lua_createtable(main, 0, 1);
        lua::JsonConverter::push(main, answer.missingToJson());
        lua_setfield(main, -2, "missing");
        lua_setfield(main, -2, "data");
    }

    promise.rejectHandledFailure(main);
}

} // namespace haylen::lua::platform
