#include "audio/AudioStreamBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>

#include "audio/AudioBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/audio/LiveStream.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "varn/dataview/DataViewModule.h"

namespace haylen::lua::audio {

// A stream plays at 48 kHz in one channel with room for a fifth of a second unless the options say otherwise.
int AudioStreamBinding::newStream(lua_State* L) {
    std::uint32_t sampleRate = 48000;
    std::uint32_t channels = 1;
    std::optional<std::uint64_t> capacity;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kStreamFields})) {
        fields->read("sampleRate", sampleRate);
        fields->read("channels", channels);
        fields->read("capacity", capacity);
    }

    if (sampleRate < 8000 || sampleRate > 192000) {
        throw std::invalid_argument(std::format("An audio stream plays from 8000 to 192000 samples a second, and {} is outside that range.", sampleRate));
    }
    if (channels < 1 || channels > 8) {
        throw std::invalid_argument(std::format("An audio stream has from 1 to 8 channels, and {} is outside that range.", channels));
    }

    const std::uint64_t frames = capacity.value_or(sampleRate / 5);
    if (frames < 1 || frames > kMaxSamples / channels) {
        throw std::invalid_argument(std::format("An audio stream keeps room for at least 1 frame and at most {} frames of {} channels, and a capacity of {} is outside that range.", kMaxSamples / channels, channels, frames));
    }

    lua::Userdata::emplace<haylen::platform::AudioStream>(L, std::make_shared<haylen::platform::AudioStream>(sampleRate, channels, haylen::platform::AudioStream::Format::Float32, static_cast<std::size_t>(frames)));
    return 1;
}

// A data view lends its floats for the call alone, which the view on the stack keeps alive, so its samples never copy into a buffer of their own.
std::span<const float> AudioStreamBinding::readSamples(lua_State* L, int index) {
    if (const auto* view = static_cast<const varn::dataview::DataView*>(luaL_testudata(L, index, varn::dataview::DataViewModule::kMetatable))) {
        const haylen::core::FloatBuffer floats(*view);
        return floats.getValues();
    }

    const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, index);
    if (buffer == nullptr) {
        throw std::invalid_argument("An audio stream takes its samples from a float buffer or a data view of floats.");
    }

    return buffer->getValues();
}

// Plays the stream as a voice with `play(options)` and returns its `Voice`. A new voice of the stream takes it over from the voice that played it before.
int AudioStreamBinding::play(lua_State* L) {
    const std::shared_ptr<haylen::platform::AudioStream>& stream = lua::Userdata::checkShared<haylen::platform::AudioStream>(L, 1);
    AudioBinding::PlayRequest request = AudioBinding::readPlayOptions(L, 2, kPlayFields);
    lua::Stack::push(L, AudioBinding::Voice{AudioBinding::getClient(L).playStream(haylen::audio::LiveStream::lend(stream), AudioBinding::takeEffects(request))});
    return 1;
}

// Pushes the first `frames` frames of a float buffer or a data view of floats with `push(samples, frames)`, interleaved by channel, and returns how many frames fit, while the ring drops the rest. Without `frames` it pushes every whole frame of the samples.
int AudioStreamBinding::push(lua_State* L) {
    haylen::platform::AudioStream& stream = lua::Userdata::check<haylen::platform::AudioStream>(L, 1);
    if (lua::Runtime::getEngine(L).getService<haylen::platform::PlatformPlugin>().getStreams().holdsAudio(stream)) {
        throw std::invalid_argument("The native part of its plugin pushes the samples of this audio stream, so a script only reads it. Make a stream that a script pushes into with \"audio.newStream\".");
    }

    const std::span<const float> samples = readSamples(L, 2);
    const std::size_t whole = samples.size() / stream.getChannels();
    const std::size_t frames = lua_isnoneornil(L, 3) ? whole : lua::Stack::read<std::size_t>(L, 3);
    if (frames > whole) {
        throw std::invalid_argument(std::format("The samples hold {} whole frames of {} channels, so they have no {} frames to push.", whole, stream.getChannels(), frames));
    }

    lua::Stack::push(L, stream.push(samples.first(frames * stream.getChannels())));
    return 1;
}

// Copies the newest samples into a float buffer with `read(buffer)`, interleaved and oldest first from the first value, and returns how many values it wrote.
int AudioStreamBinding::read(lua_State* L) {
    const haylen::platform::AudioStream& stream = lua::Userdata::check<haylen::platform::AudioStream>(L, 1);
    lua::Stack::push(L, stream.copyLatest(lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues()));
    return 1;
}

int AudioStreamBinding::getSampleRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getSampleRate());
    return 1;
}

int AudioStreamBinding::getChannels(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getChannels());
    return 1;
}

int AudioStreamBinding::getCapacity(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getCapacity());
    return 1;
}

int AudioStreamBinding::getBuffered(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getBufferedFrames());
    return 1;
}

int AudioStreamBinding::getUnderruns(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::platform::AudioStream>(L, 1).getUnderrunCount());
    return 1;
}

void AudioStreamBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::platform::AudioStream>(L).function("play", &lua::Binding::native<&play>).function("push", &lua::Binding::native<&push>).function("read", &lua::Binding::native<&read>).property("sampleRate", &lua::Binding::native<&getSampleRate>).property("channels", &lua::Binding::native<&getChannels>).property("capacity", &lua::Binding::native<&getCapacity>).property("buffered", &lua::Binding::native<&getBuffered>).property("underruns", &lua::Binding::native<&getUnderruns>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::platform::AudioStream>>).install();
}

} // namespace haylen::lua::audio
