#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/AudioSessionClient.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/test/FakePlatformAudioSession.hpp"
#include "support/LuaFixture.hpp"
#include "support/ProcessServices.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::audio {

class AudioSessionTest : public haylen::audio::MixerFixture {};

// A script asks for a session with an owner, hears it change and leaves its request with the connection, while a bus that leaves the session plays without holding it.
TEST_F(AudioSessionTest, ScriptsRequestTheAudioSession) {
    const std::vector<std::uint8_t> loop = test::TestFiles::wav(kRate, 1, makeSignal(48000, 1, 0.5F));
    test::LuaFixture fixture({{"haylen.json", R"({"audio": {"session": "soloAmbient"}})"}, {"content/sfx/loop.wav", std::string(loop.begin(), loop.end())}});
    fixture.runLua("audio = require('haylen.audio') heard = {} require('haylen.events').on('audioSessionChanged', function(event) heard[#heard + 1] = event.category .. ' ' .. tostring(event.record) .. ' ' .. event.yield end)");
    EXPECT_EQ(fixture.lua("local state = audio.session() return tostring(state.active) .. ' ' .. state.category .. ' ' .. tostring(state.mixWithOthers) .. ' ' .. state.yield"), "false ambient true none");

    fixture.runLua("audio.setBusSession('ui', 'leave') click = audio.play(require('haylen.assets').load('sfx/loop.wav'), {bus = 'ui', loop = true})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return audio.busSession('ui') .. ' ' .. audio.busSession('sfx') .. ' ' .. tostring(audio.session().active)"), "leave hold false");

    fixture.runLua("call = audio.addSessionRequest({category = 'playback', record = true, voice = true, yield = 'duck'})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local state = audio.session() return state.category .. ' ' .. tostring(state.record) .. ' ' .. tostring(state.voice) .. ' ' .. tostring(state.mixWithOthers) .. ' ' .. state.yield"), "playback true true false duck");

    fixture.runLua("call:disconnect()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(audio.session().active) .. ' ' .. table.concat(heard, ',')"), "false playback true duck,ambient false none");

    EXPECT_NE(fixture.lua("audio.addSessionRequest({category = 'ambient', mixWithOthers = true})").find("mixes with other apps only in the category \"playback\""), std::string::npos);
    EXPECT_NE(fixture.lua("audio.addSessionRequest({loud = true})").find("Unknown option \"loud\"."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.setBusSession('ui', 'keep')").find("keep"), std::string::npos);
}

// A script asks for the sound that another app took, whose promise rejects while the system keeps it and resolves once the voices play on.
TEST_F(AudioSessionTest, ScriptsAskForTheSoundThatAnInterruptionTook) {
    test::FakePlatformAudioSession session;
    haylen::platform::SystemAnswer system{.state = haylen::platform::SystemAnswer::State::Denied, .message = "A call keeps the sound."};
    session.answers.endInterruption = [&system](HaylenCallback answer) { haylen::platform::ContractAnswers::hold(answer)(system); };
    test::LuaFixture fixture({}, nullptr, {.processPlugins = test::ProcessServices::provide(haylen::platform::AudioSessionClient::kName, session.getObject())});
    // clang-format off
    fixture.runLua(R"(
        audio = require('haylen.audio')
        async = require('async')
        answers = {}
        function ask()
            async.spawn(function()
                local _, message, failure = audio.endInterruptionAsync():await()
                answers[#answers + 1] = (failure and failure.code .. ': ' .. message or 'granted') .. ' ' .. tostring(audio.interrupted())
            end)
        end
    )");
    // clang-format on
    fixture.engine().getService<haylen::audio::Audio>().getMixer().beginInterruption();
    fixture.runLua("ask()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "1"; }));

    system = {.state = haylen::platform::SystemAnswer::State::Granted};
    fixture.runLua("ask()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "2"; }));
    EXPECT_EQ(fixture.lua("return table.concat(answers, ' | ')"), "denied: A call keeps the sound. true | granted false");

    // A session that takes no such request refuses it at once, which the promise tells too.
    // clang-format off
    session.answers.endInterruption = [](HaylenCallback answer) {
        const haylen::core::ContractCallback held(answer);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This session keeps its sound.");
    };
    // clang-format on
    fixture.engine().getService<haylen::audio::Audio>().getMixer().beginInterruption();
    fixture.runLua("ask()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "3"; }));
    EXPECT_NE(fixture.lua("return answers[3]").find("unsupported: "), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::audio
