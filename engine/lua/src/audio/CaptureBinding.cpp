#include "audio/CaptureBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <utility>

#include "audio/AudioStreamBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::audio {

int CaptureBinding::openInput(lua_State* L) {
    haylen::audio::Capture::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kInputFields});
    if (fields) {
        fields->read("sampleRate", options.sampleRate);
        fields->read("channels", options.channels);
        fields->read("processing", options.processing);
        fields->read("seconds", options.seconds);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    std::shared_ptr<haylen::audio::Capture> capture = haylen::audio::Capture::open(lua::Runtime::getEngine(L), options, lifetime);
    lua::Userdata::emplace<haylen::audio::Capture>(L, std::move(capture));
    lua::Owners::hold(L, owner);
    return 1;
}

int CaptureBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::audio::Capture>(L, 1).close();
    return 0;
}

// The stream outlives the input, so a script that keeps it reads what arrived before the input closed.
int CaptureBinding::getStream(lua_State* L) {
    lua::Userdata::emplace<haylen::platform::AudioStream>(L, lua::Userdata::check<haylen::audio::Capture>(L, 1).getStream());
    return 1;
}

int CaptureBinding::getSampleRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Capture>(L, 1).getStream()->getSampleRate());
    return 1;
}

int CaptureBinding::getChannels(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Capture>(L, 1).getStream()->getChannels());
    return 1;
}

int CaptureBinding::getFailure(lua_State* L) {
    const std::optional<haylen::core::Failure> failure = lua::Userdata::check<haylen::audio::Capture>(L, 1).getFailure();
    if (failure) {
        lua::CodedError::push(L, failure->code, failure->message, failure->data);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int CaptureBinding::isClosed(lua_State* L) {
    lua::Stack::push(L, !lua::Userdata::check<haylen::audio::Capture>(L, 1).isOpen());
    return 1;
}

void CaptureBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::audio::Capture>(L).function("close", &lua::Binding::native<&close>).property("stream", &lua::Binding::native<&getStream>).property("sampleRate", &lua::Binding::native<&getSampleRate>).property("channels", &lua::Binding::native<&getChannels>).property("failure", &lua::Binding::native<&getFailure>).property("closed", &lua::Binding::native<&isClosed>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Capture>>).install();
}

} // namespace haylen::lua::audio
