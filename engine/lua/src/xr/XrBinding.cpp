#include "xr/XrBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"
#include "xr/AnchorBinding.hpp"
#include "xr/HitTestBinding.hpp"
#include "xr/LayerBinding.hpp"
#include "xr/RigBinding.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::xr {

haylen::xr::Xr& XrBinding::getXr(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::xr::Xr>();
}

// Resolves `{state, message}`, with `granted`, `prompt`, `denied` or `unsupported`, since a mode that the device lacks is an answer the app shows and no failure.
int XrBinding::sessionSupport(lua_State* L) {
    const auto mode = lua::Stack::read<haylen::xr::Session::Mode>(L, 1);
    lua::Promise::checkOptions(L, 2);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    promise.tie(L, 2, "xr.sessionSupportAsync");
    // clang-format off
    getXr(L).getSupport(mode, {}, [promise](const haylen::platform::SystemAnswer& answer) {
        promise.resolveWith([answer](lua_State* state) {
            lua_createtable(state, 0, 2);
            lua::Stack::push(state, haylen::core::EnumNames<haylen::platform::SystemAnswer::State>::name(answer.state));
            lua_setfield(state, -2, "state");
            lua::Stack::push(state, answer.message);
            lua_setfield(state, -2, "message");
        });
    });
    // clang-format on
    promise.push(L);
    return 1;
}

// The session belongs to the owner of the options, so it ends with the owner, and a session that arrives once the call was given up closes at once.
int XrBinding::requestSession(lua_State* L) {
    lua_settop(L, 1);
    haylen::xr::Session::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kSessionOptions, lua::Promise::kTieOptions});
    if (fields) {
        fields->read("mode", options.mode);
        fields->read("space", options.space);
        fields->read("required", options.required);
        fields->read("optional", options.optional);
    }

    haylen::xr::Xr& xr = getXr(L);
    xr.checkRequest(options);

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    const lua::Promise promise(lua::Runtime::getEngine(L));
    if (!promise.begin(L, 1, "xr.requestSessionAsync")) {
        promise.push(L);
        return 1;
    }

    // clang-format off
    xr.requestSession(std::move(options), lifetime, [promise](haylen::xr::Xr::Opening opening) {
        if (opening.session && promise.isSettled()) {
            opening.session->close();
            return;
        }

        if (opening.session) {
            promise.resolveWith([session = std::move(opening.session)](lua_State* state) { lua::Userdata::emplace<haylen::xr::Session>(state, session); });
            return;
        }

        const haylen::xr::Xr::Refusal refusal = opening.refusal.value_or(haylen::xr::Xr::Refusal::Failed);
        haylen::core::Failure failure{.code = std::string(haylen::core::EnumNames<haylen::xr::Xr::Refusal>::name(refusal)), .message = std::move(opening.message), .data = {}};
        if (refusal == haylen::xr::Xr::Refusal::Failed) {
            promise.reject(std::move(failure));
            return;
        }

        promise.rejectHandled(std::move(failure));
    });
    // clang-format on
    promise.push(L);
    return 1;
}

int XrBinding::sessions(lua_State* L) {
    const std::span<const std::shared_ptr<haylen::xr::Session>> all = getXr(L).getSessions();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua::Userdata::emplace<haylen::xr::Session>(L, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int XrBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"sessionSupportAsync", &lua::Binding::native<&sessionSupport>},
        {"requestSessionAsync", &lua::Binding::native<&requestSession>},
        {"sessions", &lua::Binding::native<&sessions>},
        {"newRig", &lua::Binding::native<&RigBinding::create>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void XrBinding::install(lua_State* L) {
    SessionBinding::install(L);
    LayerBinding::install(L);
    AnchorBinding::install(L);
    HitTestBinding::install(L);
    RigBinding::install(L);
    lua::Binding::preload(L, "haylen.xr", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::xr
