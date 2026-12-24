#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "haylen/platform/AudioStream.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::audio {

TEST(AudioStreamTest, PushesWholeFramesOfABufferOrADataViewAndDropsWhatDoesNotFit) {
    test::LuaFixture fixture;
    fixture.runLua("audio = require('haylen.audio') collections = require('haylen.collections') synth = audio.newStream({sampleRate = 24000, channels = 2, capacity = 4})");
    EXPECT_EQ(fixture.lua("return table.concat({getmetatable(synth), synth.sampleRate, synth.channels, synth.capacity, synth.buffered, synth.underruns}, ' ')"), "haylen.AudioStream 24000 2 4 0 0");

    // A count of frames pushes the start of the buffer, which a synthesizer fills as far as the ring has room.
    fixture.runLua("block = collections.newFloatBuffer(6) block:set(1, {0.1, -0.1, 0.2, -0.2, 0.3, -0.3})");
    EXPECT_EQ(fixture.lua("return synth:push(block, 2) .. ' ' .. synth.buffered"), "2 2");
    EXPECT_EQ(fixture.lua("return synth:push(block.view) .. ' ' .. synth.buffered"), "2 4");
    EXPECT_EQ(fixture.lua("return synth:push(block) .. ' ' .. synth.buffered"), "0 4");

    // The samples that arrived last come back oldest first, also those that the full ring dropped.
    EXPECT_EQ(fixture.lua("latest = collections.newFloatBuffer(8) return synth:read(latest) .. string.format(' %.1f %.1f', latest[1], latest[8])"), "8 0.3 -0.3");
    EXPECT_EQ(fixture.lua("voice = synth:play({bus = 'sfx', volume = 0.5, position = {1, 0, 0}}) return tostring(voice.active)"), "true");

    const auto defaults = fixture.lua("plain = audio.newStream() return plain.sampleRate .. ' ' .. plain.channels .. ' ' .. plain.capacity");
    EXPECT_EQ(defaults, "48000 1 9600");
}

TEST(AudioStreamTest, RefusesWrongStreamsAndSamples) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"mic-kit": {}}})"}, {"plugins/mic-kit/plugin.json", R"({"contract": 1, "id": "mic-kit", "version": "1.0.0", "platforms": ["ios"]})"}});
    fixture.runLua("audio = require('haylen.audio') collections = require('haylen.collections') bridge = require('haylen.bridge') synth = audio.newStream({channels = 2})");
    EXPECT_NE(fixture.lua("audio.newStream({sampleRate = 1000})").find("An audio stream plays from 8000 to 192000 samples a second, and 1000 is outside that range."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newStream({channels = 9})").find("An audio stream has from 1 to 8 channels, and 9 is outside that range."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newStream({capacity = 0})").find("An audio stream keeps room for at least 1 frame"), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newStream({rate = 44100})").find("Unknown option \"rate\"."), std::string::npos);
    EXPECT_NE(fixture.lua("synth:push({0.5, 0.5})").find("An audio stream takes its samples from a float buffer or a data view of floats."), std::string::npos);
    EXPECT_NE(fixture.lua("synth:push(collections.newFloatBuffer(5), 3)").find("The samples hold 2 whole frames of 2 channels, so they have no 3 frames to push."), std::string::npos);
    EXPECT_NE(fixture.lua("synth:play({loop = true})").find("Unknown option \"loop\"."), std::string::npos);

    // Only the native code of a plugin pushes into the streams that its native part opens, since a stream takes one producer at a time.
    const std::shared_ptr<haylen::platform::AudioStream> microphone = fixture.engine().getService<haylen::platform::PlatformPlugin>().getStreams().openAudio("mic-kit", "input", 16000, 1, haylen::platform::AudioStream::Format::Float32, 1600);
    EXPECT_NE(fixture.lua("bridge.plugin('mic-kit'):audioStream('input'):push(collections.newFloatBuffer(4))").find("The native part of its plugin pushes the samples of this audio stream"), std::string::npos);
    EXPECT_EQ(microphone->getBufferedFrames(), 0U);
}

} // namespace haylen::lua::audio
