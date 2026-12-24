#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/audio/SessionClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::audio {

class AudioSessionTest : public MixerFixture {};

// Recording wins over the category, the strongest category and yield win, any request turns the voice mode on and the session mixes only when every request mixes.
TEST_F(AudioSessionTest, CombinesTheRequestsOfItsOwners) {
    EXPECT_FALSE(Session::combine({}).active);
    EXPECT_TRUE(Session::combine({}).mixWithOthers);

    const std::vector<Session::Request> requests{
        {.category = Session::Category::Playback, .mixWithOthers = true, .record = false, .voice = false, .yield = Session::Yield::None},
        {.category = Session::Category::Ambient, .mixWithOthers = false, .record = true, .voice = true, .yield = Session::Yield::Duck},
    };
    const Session::State state = Session::combine(requests);
    EXPECT_TRUE(state.active);
    EXPECT_EQ(state.category, Session::Category::Playback);
    EXPECT_TRUE(state.record);
    EXPECT_TRUE(state.voice);
    EXPECT_TRUE(state.mixWithOthers);
    EXPECT_EQ(Session::combineYield(requests), Session::Yield::Duck);

    const std::vector<Session::Request> solo{requests.front(), {.category = Session::Category::SoloAmbient, .mixWithOthers = false, .record = false, .voice = false, .yield = Session::Yield::Pause}};
    EXPECT_FALSE(Session::combine(solo).mixWithOthers);
    EXPECT_EQ(Session::combineYield(solo), Session::Yield::Pause);

    EXPECT_THROW(Session::require({.category = Session::Category::Ambient, .mixWithOthers = true, .record = false, .voice = false, .yield = Session::Yield::None}), std::invalid_argument);
    EXPECT_NO_THROW(Session::require(requests.front()));
}

// A duck lowers the whole mix while a player of a plugin speaks over it, and a pause holds every voice, the ones that start under it too, until the yield ends.
TEST_F(AudioSessionTest, TheMixerYieldsToThePlayerOfAPlugin) {
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(4.0F), 0.5F), {.loop = true});
    EXPECT_NEAR(settledPeak(256), 0.5F, 0.01F);

    mixer.setYield(Session::Yield::Duck);
    static_cast<void>(peak(toFrames(Mixer::kDuckSeconds + 0.05F)));
    EXPECT_NEAR(settledPeak(256), 0.5F * Mixer::kDuckVolume, 0.01F);

    mixer.setYield(Session::Yield::Pause);
    const Mixer::VoiceId later = mixer.play(makeTone(toFrames(4.0F), 0.5F), {.loop = true});
    static_cast<void>(peak(toFrames(Mixer::kDuckSeconds + 0.05F)));
    EXPECT_EQ(settledPeak(256), 0.0F);
    EXPECT_FALSE(mixer.isPaused(voice));

    mixer.setYield(Session::Yield::None);
    EXPECT_EQ(mixer.getYield(), Session::Yield::None);
    static_cast<void>(peak(toFrames(Mixer::kDuckSeconds + 0.05F)));
    EXPECT_GT(settledPeak(256), 0.9F);
    EXPECT_TRUE(mixer.isActive(later));
}

// The request of the app counts only while a voice of a bus that holds the session plays, and the request of another owner ends with its owner.
TEST_F(AudioSessionTest, TheSessionFollowsItsRequests) {
    test::EngineFixture fixture({{"haylen.json", R"({"audio": {"session": "playback"}})"}});
    core::Engine& engine = fixture.engine();
    const auto session = engine.getClient<SessionClient>();
    const auto lifetimes = engine.getClient<core::LifetimesClient>();
    Mixer& target = engine.getService<Audio>().getMixer();
    EXPECT_FALSE(session.getState().active);

    target.setBusSession(Mixer::kUi, Mixer::BusSession::Leave);
    const Mixer::VoiceId click = target.play(makeTone(toFrames(4.0F)), {.bus = Mixer::kUi, .loop = true});
    fixture.frames(1);
    EXPECT_FALSE(session.getState().active);

    const Mixer::VoiceId music = target.play(makeTone(toFrames(4.0F)), {.bus = Mixer::kMusic, .loop = true});
    fixture.frames(1);
    EXPECT_TRUE(session.getState().active);
    EXPECT_EQ(session.getState().category, Session::Category::Playback);
    EXPECT_FALSE(session.getState().mixWithOthers);

    const HaylenOwner owner = lifetimes.create({});
    static_cast<void>(session.addRequest({.category = Session::Category::Ambient, .mixWithOthers = false, .record = true, .voice = true, .yield = Session::Yield::Duck}, owner));
    EXPECT_TRUE(session.getState().record);
    EXPECT_TRUE(session.getState().voice);
    EXPECT_EQ(session.getYield(), Session::Yield::Duck);
    EXPECT_EQ(target.getYield(), Session::Yield::Duck);

    lifetimes.end(owner);
    EXPECT_THROW(static_cast<void>(session.addRequest({.category = Session::Category::Ambient, .mixWithOthers = false, .record = true, .voice = true, .yield = Session::Yield::Duck}, owner)), core::ContractError);
    EXPECT_FALSE(session.getState().record);
    EXPECT_EQ(target.getYield(), Session::Yield::None);

    target.stop(music);
    target.stop(click);
    fixture.frames(2);
    EXPECT_FALSE(session.getState().active);
    EXPECT_THROW(session.removeRequest(99), core::ContractError);
    EXPECT_THROW(static_cast<void>(session.addRequest({.category = Session::Category::Ambient, .mixWithOthers = true, .record = false, .voice = false, .yield = Session::Yield::None}, 0)), core::ContractError);
}

} // namespace haylen::audio
