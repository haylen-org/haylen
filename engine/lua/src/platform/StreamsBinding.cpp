#include "platform/StreamsBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <utility>

#include "audio/AudioBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "graphics/ExternalTextureBinding.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"

namespace haylen::lua::platform {

void StreamsBinding::pushVideoStream(lua_State* L, const std::string& plugin, const std::string& name) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::shared_ptr<haylen::platform::VideoStream> stream = engine.getService<haylen::platform::PlatformPlugin>().getStreams().findVideo(plugin, name);
    if (!stream) {
        lua_pushnil(L);
        return;
    }

    engine.getService<haylen::platform::PlatformPlugin>().watch(engine, stream);
    lua::Userdata::emplace<haylen::graphics::ExternalTexture>(L, stream->getExternalTexture());
}

void StreamsBinding::pushAudioStream(lua_State* L, const std::string& plugin, const std::string& name) {
    std::shared_ptr<haylen::platform::AudioStream> stream = lua::Runtime::getEngine(L).getService<haylen::platform::PlatformPlugin>().getStreams().findAudio(plugin, name);
    if (!stream) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<haylen::platform::AudioStream>(L, std::move(stream));
}

// Plays the stream as a voice with `play({bus, volume, pan, fadeIn, x, y, position, velocity, direction, cone, processMode, effects})` and returns its `Voice`. A new voice of the stream takes it over from the voice that played it before.
int StreamsBinding::play(lua_State* L) {
    const std::shared_ptr<haylen::platform::AudioStream>& stream = lua::Userdata::checkShared<haylen::platform::AudioStream>(L, 1);
    haylen::audio::Mixer& mixer = lua::Runtime::getEngine(L).getService<haylen::audio::Audio>().getMixer();
    lua::Stack::push(L, lua::audio::AudioBinding::Voice{mixer.play(stream, lua::audio::AudioBinding::readPlayOptions(L, 2, kPlayFields))});
    return 1;
}

// Copies the newest samples into a float buffer of `haylen.collections` with `read(buffer)`, interleaved and oldest first from the first value, and returns how many values it wrote.
int StreamsBinding::read(lua_State* L) {
    const haylen::platform::AudioStream& stream = lua::Userdata::check<haylen::platform::AudioStream>(L, 1);
    lua::Stack::push(L, stream.copyLatest(lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues()));
    return 1;
}

int StreamsBinding::getSampleRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getSampleRate());
    return 1;
}

int StreamsBinding::getChannels(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getChannels());
    return 1;
}

int StreamsBinding::getUnderruns(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getUnderrunCount());
    return 1;
}

void StreamsBinding::install(lua_State* L) {
    lua::graphics::ExternalTextureBinding::install(L);
    lua::ClassBuilder<haylen::platform::AudioStream>(L).function("play", &lua::Binding::native<&play>).function("read", &lua::Binding::native<&read>).property("sampleRate", &getSampleRate).property("channels", &getChannels).property("underruns", &getUnderruns).meta("__eq", &lua::Userdata::equal<haylen::platform::AudioStream>).install();
}

} // namespace haylen::lua::platform
