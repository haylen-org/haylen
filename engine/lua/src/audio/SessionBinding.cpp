#include "audio/SessionBinding.hpp"

#include <lua.hpp>

#include <functional>
#include <utility>

#include "audio/AudioBus.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "platform/SystemAnswerBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::audio {

haylen::audio::SessionClient SessionBinding::getClient(lua_State* L) {
    static const HaylenName name = haylen::core::Names::intern(haylen::audio::SessionClient::kName);
    return haylen::audio::SessionClient(lua::Runtime::getEngine(L).findObject(name));
}

int SessionBinding::addSessionRequest(lua_State* L) {
    const lua::Options fields(L, 1, {kRequestFields});
    haylen::audio::Session::Request request{.category = haylen::audio::Session::Category::Ambient, .mixWithOthers = false, .record = false, .voice = false, .yield = haylen::audio::Session::Yield::None};
    fields.read("category", request.category);
    fields.read("mixWithOthers", request.mixWithOthers);
    fields.read("record", request.record);
    fields.read("voice", request.voice);
    fields.read("yield", request.yield);
    haylen::audio::Session::require(request);

    // The request ends with an owner of the kernel, which the owner of scripts ends, and the connection that the script receives ends it as well.
    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    HaylenOwner owner = 0;
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, listener.owner, owner);
    try {
        getClient(L).addRequest(request, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Owners::pushConnection(L, 0, std::move(connection));
    lua::Owners::hold(L, listener.owner);
    return 1;
}

int SessionBinding::endInterruptionAsync(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    if (promise.begin(L, 1, "audio.endInterruptionAsync")) {
        // clang-format off
        std::function<void(haylen::platform::SystemAnswer)> settled = engine.getSystem().awaitAnswer([&engine, promise](const haylen::platform::SystemAnswer& answer) {
            platform::SystemAnswerBinding::settle(engine, promise, answer);
        });
        // clang-format on
        getClient(L).endInterruption(haylen::platform::ContractAnswers::make(std::move(settled)));
    }

    promise.push(L);
    return 1;
}

int SessionBinding::session(lua_State* L) {
    const haylen::audio::SessionClient client = getClient(L);
    const haylen::audio::Session::State state = client.getState();
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, state.active);
    lua_setfield(L, -2, "active");
    lua::Stack::push(L, state.category);
    lua_setfield(L, -2, "category");
    lua::Stack::push(L, state.record);
    lua_setfield(L, -2, "record");
    lua::Stack::push(L, state.voice);
    lua_setfield(L, -2, "voice");
    lua::Stack::push(L, state.mixWithOthers);
    lua_setfield(L, -2, "mixWithOthers");
    lua::Stack::push(L, client.getYield());
    lua_setfield(L, -2, "yield");
    return 1;
}

int SessionBinding::setBusSession(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 1).handle;
    lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>().setBusSession(bus, lua::Stack::read<haylen::audio::MixerClient::BusSession>(L, 2));
    return 0;
}

int SessionBinding::busSession(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 1).handle;
    lua::Stack::push(L, lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>().getBusSession(bus));
    return 1;
}

} // namespace haylen::lua::audio
