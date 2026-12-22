#include "audio/SessionBinding.hpp"

#include <lua.hpp>

#include <utility>

#include "audio/BusConverter.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::audio {

haylen::audio::SessionClient SessionBinding::getClient(lua_State* L) {
    static const HaylenName name = haylen::core::Names::intern(haylen::audio::SessionClient::kName);
    return haylen::audio::SessionClient(lua::Runtime::getEngine(L).findObject(name));
}

haylen::audio::Mixer& SessionBinding::getMixer(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::audio::Audio>().getMixer();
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
        (void)getClient(L).addRequest(request, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Owners::pushConnection(L, {}, std::move(connection));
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
    getMixer(L).setBusSession(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1), lua::Stack::read<haylen::audio::Mixer::BusSession>(L, 2));
    return 0;
}

int SessionBinding::busSession(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getBusSession(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1)));
    return 1;
}

} // namespace haylen::lua::audio
