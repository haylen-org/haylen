#include "audio/HrtfSetBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::audio {

int HrtfSetBinding::newHrtfSet(lua_State* L) {
    haylen::audio::Mixer& mixer = lua::Runtime::getEngine(L).getService<haylen::audio::Audio>().getMixer();
    const lua::Options fields(L, 1, {kSetFields});
    std::uint32_t sampleRate = mixer.getSampleRate();
    fields.read("sampleRate", sampleRate);
    if (!fields.push("responses")) {
        throw std::invalid_argument("The option \"responses\" of \"audio.newHrtfSet\" needs the list of the responses of the head.");
    }

    luaL_checktype(L, -1, LUA_TTABLE);
    const int list = lua_gettop(L);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, list));
    std::vector<haylen::audio::HrtfSet::Response> responses;
    responses.reserve(count);
    for (std::size_t index = 1; index <= count; ++index) {
        lua_rawgeti(L, list, static_cast<lua_Integer>(index));
        responses.push_back(readResponse(L, lua_gettop(L)));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    lua::Userdata::emplace<const haylen::audio::HrtfSet>(L, std::make_shared<const haylen::audio::HrtfSet>(sampleRate, std::move(responses)));
    return 1;
}

haylen::audio::HrtfSet::Response HrtfSetBinding::readResponse(lua_State* L, int index) {
    haylen::audio::HrtfSet::Response response;
    const lua::Options fields(L, index, {kResponseFields});
    fields.read("azimuth", response.azimuth);
    fields.read("elevation", response.elevation);
    readEar(L, fields, "left", "samples of the left ear", response.left);
    readEar(L, fields, "right", "samples of the right ear", response.right);
    return response;
}

void HrtfSetBinding::readEar(lua_State* L, const lua::Options& fields, const char* field, std::string_view what, std::vector<float>& samples) {
    if (!fields.push(field)) {
        throw std::invalid_argument("Each response of \"audio.newHrtfSet\" needs the samples of both ears in \"left\" and \"right\".");
    }

    core::FloatBufferBinding::readNumbers(L, lua_gettop(L), what, samples);
    lua_pop(L, 1);
}

int HrtfSetBinding::setHrtfSet(lua_State* L) {
    haylen::audio::Mixer& mixer = lua::Runtime::getEngine(L).getService<haylen::audio::Audio>().getMixer();
    mixer.setHrtfSet(lua_isnoneornil(L, 1) ? nullptr : lua::Userdata::checkShared<const haylen::audio::HrtfSet>(L, 1));
    return 0;
}

int HrtfSetBinding::hrtfSet(lua_State* L) {
    const std::shared_ptr<const haylen::audio::HrtfSet>& set = lua::Runtime::getEngine(L).getService<haylen::audio::Audio>().getMixer().getHrtfSet();
    if (!set) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<const haylen::audio::HrtfSet>(L, set);
    return 1;
}

int HrtfSetBinding::getSampleRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::audio::HrtfSet>(L, 1).getSampleRate());
    return 1;
}

int HrtfSetBinding::getLength(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::audio::HrtfSet>(L, 1).getLength());
    return 1;
}

int HrtfSetBinding::getResponseCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const haylen::audio::HrtfSet>(L, 1).getResponseCount());
    return 1;
}

void HrtfSetBinding::install(lua_State* L) {
    lua::ClassBuilder<const haylen::audio::HrtfSet>(L).property("sampleRate", &getSampleRate).property("length", &getLength).property("responseCount", &getResponseCount).meta("__eq", &lua::Userdata::equal<const haylen::audio::HrtfSet>).install();
}

} // namespace haylen::lua::audio
