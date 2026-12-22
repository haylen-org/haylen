#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::audio {

class AudioInputTest : public ::testing::Test {};

// A script learns that an app whose plugins bring no microphone has no input, and that an input holds a bounded span of samples.
TEST_F(AudioInputTest, ScriptsLearnThatAnAppWithoutAMicrophoneHasNoInput) {
    test::LuaFixture fixture;
    fixture.runLua("audio = require('haylen.audio')");
    EXPECT_NE(fixture.lua("audio.openInput({processing = 'voice'})").find("The app has no audio input. Add a plugin of the microphone, which provides it with its permission."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.openInput({seconds = 90})").find("An audio input holds more than 0 and at most 60 seconds of samples between two reads."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.openInput({processing = 'loud'})").find("loud"), std::string::npos);
    EXPECT_NE(fixture.lua("audio.openInput({gain = 2})").find("Unknown option \"gain\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("return audio.session().active"), "false");
}

} // namespace haylen::lua::audio
