#include "audio/HrtfSetBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/audio/HrtfSet.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::audio {

int HrtfSetBinding::newHrtfSet(lua_State* L) {
    const lua::Options fields(L, 1, {kSetFields});
    std::uint32_t sampleRate = getClient(L).getFormat().sampleRate;
    fields.read("sampleRate", sampleRate);
    if (!fields.push("responses")) {
        throw std::invalid_argument("The option \"responses\" of \"audio.newHrtfSet\" needs the list of the responses of the head.");
    }

    lua::Table::requireType(L, "responses", LUA_TTABLE);
    const int list = lua_gettop(L);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, list));
    std::vector<haylen::audio::HrtfSet::Response> responses;
    responses.reserve(count);
    for (std::size_t index = 1; index <= count; ++index) {
        lua_rawgeti(L, list, static_cast<lua_Integer>(index));
        lua::Table::requireItemType(L, "responses", static_cast<lua_Integer>(index), LUA_TTABLE);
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

// The set reaches the mixer of the contract as the file of its responses, so a plugin that provides the mixer of the app takes it too.
int HrtfSetBinding::setHrtfSet(lua_State* L) {
    if (lua_isnoneornil(L, 1)) {
        getClient(L).setHrtfSet({});
        return 0;
    }

    const haylen::audio::HrtfSet& set = lua::Userdata::check<const haylen::audio::HrtfSet>(L, 1);
    getClient(L).setHrtfSet(set.getFile());
    return 0;
}

// Reads the set back from the file that the mixer keeps, which equals the set that made it.
int HrtfSetBinding::hrtfSet(lua_State* L) {
    const std::span<const std::byte> file = getClient(L).getHrtfSet();
    if (file.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<const haylen::audio::HrtfSet>(L, std::make_shared<const haylen::audio::HrtfSet>(haylen::audio::HrtfSet::decode(file, "audio.hrtfSet")));
    return 1;
}

// Two sets are equal when they hold the same responses, as a set that the mixer hands back holds those of the set it received.
int HrtfSetBinding::equal(lua_State* L) {
    const auto* first = lua::Userdata::test<const haylen::audio::HrtfSet>(L, 1);
    const auto* second = lua::Userdata::test<const haylen::audio::HrtfSet>(L, 2);
    lua_pushboolean(L, first != nullptr && second != nullptr && std::ranges::equal(first->getFile(), second->getFile()) ? 1 : 0);
    return 1;
}

haylen::audio::MixerClient HrtfSetBinding::getClient(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>();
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
    lua::ClassBuilder<const haylen::audio::HrtfSet>(L).property("sampleRate", &lua::Binding::native<&getSampleRate>).property("length", &lua::Binding::native<&getLength>).property("responseCount", &lua::Binding::native<&getResponseCount>).meta("__eq", &lua::Binding::native<&equal>).install();
}

} // namespace haylen::lua::audio
