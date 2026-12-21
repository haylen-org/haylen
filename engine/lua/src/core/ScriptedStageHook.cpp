#include "core/ScriptedStageHook.hpp"

#include <lua.hpp>

#include <utility>

#include "haylen/core/Names.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

ScriptedStageHook::ScriptedStageHook(lua_State* L, std::shared_ptr<Owners::Function> callback, haylen::core::StageHooksClient registry) : state(Runtime::getMainThread(L)), function(std::move(callback)), hooks(registry), fixedUpdate(haylen::core::Names::intern(haylen::core::Stages::kFixedUpdate)) {}

void ScriptedStageHook::attach(HaylenHandle value) noexcept {
    handle = value;
}

// The function receives the fixed step in `haylen.stage.fixedUpdate` and the seconds since the last frame in every other stage. A hook whose function went with its owner leaves its stage, and the hook stays alive while its function runs, also when the function disconnects it.
void ScriptedStageHook::run(const haylen::core::StageHookClient::Context& context) {
    if (blocked) {
        return;
    }

    const std::shared_ptr<ScriptedStageHook> running = shared_from_this();
    const double seconds = context.stage == fixedUpdate ? context.step : context.delta;
    // clang-format off
    Runtime::runReporting(state, [this, seconds] {
        if (!function->push(state)) {
            disconnect();
            return;
        }

        Stack::push(state, seconds);
        Runtime::protectedCall(state, 1, 0);
    });
    // clang-format on
}

void ScriptedStageHook::disconnect() {
    const HaylenHandle leaving = std::exchange(handle, 0);
    if (leaving != 0) {
        hooks.remove(leaving);
    }
}

bool ScriptedStageHook::isConnected() const noexcept {
    return handle != 0;
}

void ScriptedStageHook::setBlocked(bool value) {
    blocked = value;
}

bool ScriptedStageHook::isBlocked() const noexcept {
    return blocked;
}

} // namespace haylen::lua::core
