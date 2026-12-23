#include "debug/TraceBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/TraceRecorder.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::lua::debug {

// Starts a trace with `startTrace({frames, capacity})`, which records every frame until it stops without `frames`.
int TraceBinding::startTrace(lua_State* L) {
    std::optional<int> frames;
    lua_Integer capacity = static_cast<lua_Integer>(haylen::debug::TraceRecorder::kDefaultCapacity);
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kTraceFields});
        if (lua_getfield(L, 1, "frames") != LUA_TNIL) {
            frames = static_cast<int>(luaL_checkinteger(L, -1));
        }

        if (lua_getfield(L, 1, "capacity") != LUA_TNIL) {
            capacity = luaL_checkinteger(L, -1);
            if (capacity < 1) {
                throw std::invalid_argument("A trace holds at least 1 span.");
            }
        }
    }

    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().startTrace(frames, static_cast<std::size_t>(capacity));
    return 0;
}

int TraceBinding::tracing(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().isTracing());
    return 1;
}

// Stops the trace with `stopTraceAsync(path, {owner, cancel})` and writes it to user storage on the I/O pool, resolving with `{path, spans, dropped}`. A call that the owner or the cancellation gives up before the write starts writes nothing, and a write that already runs completes without reaching the app.
int TraceBinding::stopTraceAsync(lua_State* L) {
    std::string path = lua::Stack::read<std::string>(L, 1);
    lua::Promise::checkOptions(L, 2);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::shared_ptr<haylen::debug::TraceRecorder> trace = engine.getService<haylen::debug::DebugPlugin>().stopTrace();
    if (!trace) {
        throw std::logic_error("No trace is recording. Start one with \"debug.startTrace\".");
    }

    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    haylen::storage::UserStorage& files = engine.getStorage();
    // clang-format off
    engine.getJobs().run([&files, path = std::move(path), trace = std::move(trace)] {
        files.writeText(path, trace->toJson());
        return haylen::core::Json{{"path", path}, {"spans", trace->size()}, {"dropped", trace->getDropped()}};
    }, [promise](haylen::core::JobSystem::Result<haylen::core::Json> result) {
        if (!result.isOk()) {
            promise.reject(result.error);
            return;
        }

        promise.resolve(std::move(*result.value));
    }, {.owner = cancellation->getLifetime(), .pool = haylen::core::JobSystem::Pool::Io});
    // clang-format on
    promise.tie(L, 2, "debug.stopTraceAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

void TraceBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"startTrace", &lua::Binding::native<&startTrace>},
        {"tracing", &lua::Binding::native<&tracing>},
        {"stopTraceAsync", &lua::Binding::native<&stopTraceAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::debug
