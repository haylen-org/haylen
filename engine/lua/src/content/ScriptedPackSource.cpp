#include "content/ScriptedPackSource.hpp"

#include <new>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/Result.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Task.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::content {

ScriptedPackSource::ScriptedPackSource(lua_State* L, int functionIndex, int ownerIndex) : main(lua::Runtime::getMainThread(L)), function(std::make_shared<lua::Owners::Function>(L, functionIndex, ownerIndex)), owner(ownerIndex != 0 ? std::make_shared<lua::WeakReference>(L, ownerIndex) : nullptr) {}

void ScriptedPackSource::Answer::deliver(haylen::core::Result<std::optional<std::filesystem::path>, haylen::content::Error> folder) {
    if (!done) {
        return;
    }

    const Delivery finish = std::exchange(done, nullptr);
    finish(std::move(folder));
}

void ScriptedPackSource::acquire(const std::string& pack, std::function<void(const Progress&)> progress, Delivery done) {
    auto answer = std::make_shared<Answer>(Answer{.done = std::move(done)});
    lua_State* L = main;
    const lua::StackScope scope(L);

    // A source whose owner is gone delivers nothing, and its function never runs again.
    int ownerIndex = 0;
    if (owner) {
        if (!owner->push(L)) {
            answer->deliver(std::optional<std::filesystem::path>());
            return;
        }

        ownerIndex = lua_gettop(L);
    }

    new (lua_newuserdatauv(L, sizeof(std::shared_ptr<Answer>), 0)) std::shared_ptr<Answer>(answer);
    if (lua::Userdata::newMetatable(L, kRequestType)) {
        lua_pushcfunction(L, &collect<std::shared_ptr<Answer>>);
        lua_setfield(L, -2, "__gc");
    }

    lua_setmetatable(L, -2);
    lua_pushcclosure(L, &run, 1);
    const int runner = lua_gettop(L);

    if (!function->push(L)) {
        answer->deliver(std::optional<std::filesystem::path>());
        return;
    }

    lua_pushlstring(L, pack.data(), pack.size());
    new (lua_newuserdatauv(L, sizeof(std::function<void(const Progress&)>), 0)) std::function<void(const Progress&)>(std::move(progress));
    if (lua::Userdata::newMetatable(L, kProgressType)) {
        lua_pushcfunction(L, &collect<std::function<void(const Progress&)>>);
        lua_setfield(L, -2, "__gc");
    }

    lua_setmetatable(L, -2);
    lua_pushcclosure(L, &lua::Binding::native<&reportProgress>, 1);

    // clang-format off
    lua::Task::start(L, runner, 3, ownerIndex, [answer, pack](lua_State*, const std::optional<haylen::core::AppError>& error) {
        if (error) {
            answer->deliver(haylen::content::Error(haylen::content::Error::Code::StoreAssetUnavailable, "The source of packs failed to deliver the pack \"" + pack + "\". " + error->getMessage()));
        }
    });
    // clang-format on
}

int ScriptedPackSource::run(lua_State* L) {
    lua_callk(L, 2, 1, kCalled, &continueRun);
    return continueRun(L, LUA_OK, kCalled);
}

// Runs once the function returned, and again once a promise it returned settled, with its value and the reason it failed.
int ScriptedPackSource::continueRun(lua_State* L, int, lua_KContext context) {
    if (context == kCalled && lua::Promise::isPromise(L, -1)) {
        lua_getfield(L, -1, "await");
        lua_insert(L, -2);
        lua_callk(L, 1, 2, kAwaited, &continueRun);
        return continueRun(L, LUA_OK, kAwaited);
    }

    if (context == kAwaited) {
        if (!lua_isnil(L, -1)) {
            return lua_error(L);
        }

        lua_pop(L, 1);
    }

    // clang-format off
    return lua::Binding::guarded(L, [L] {
        if (!lua_isnil(L, -1) && lua_type(L, -1) != LUA_TSTRING) {
            throw std::runtime_error("The source of packs must return the folder of the pack, nil or a promise of either.");
        }

        Answer& answer = **static_cast<std::shared_ptr<Answer>*>(lua_touserdata(L, lua_upvalueindex(1)));
        if (lua_isnil(L, -1)) {
            answer.deliver(std::optional<std::filesystem::path>());
        } else {
            answer.deliver(std::optional(std::filesystem::path(lua_tostring(L, -1))));
        }

        return 0;
    });
    // clang-format on
}

int ScriptedPackSource::reportProgress(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    // clang-format off
    return lua::Binding::guarded(L, [L] {
        const lua::Options fields(L, 1, {kProgressFields});
        Progress value;
        fields.read("receivedBytes", value.receivedBytes);
        fields.read("totalBytes", value.totalBytes);
        (*static_cast<std::function<void(const Progress&)>*>(lua_touserdata(L, lua_upvalueindex(1))))(value);
        return 0;
    });
    // clang-format on
}

template <typename T> int ScriptedPackSource::collect(lua_State* L) {
    static_cast<T*>(lua_touserdata(L, 1))->~T();
    lua_pushnil(L);
    lua_setmetatable(L, 1);
    return 0;
}

} // namespace haylen::lua::content
