#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "audio/SoundData.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/Spatializer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::nodes3d {

// Plays an app with a tone in its package, whose 3D nodes hold the listener and the sounds of its audio.
class AudioComponents3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> tone = test::TestFiles::wav(48000, 1, std::vector<float>(4800, 0.5F));
        return {{"content/audio/tone.wav", std::string(tone.begin(), tone.end())}};
    }

    [[nodiscard]] audio::Mixer& mixer() {
        return fixture.engine().getService<audio::Audio>().getMixer();
    }

    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> findType(std::string_view name) {
        return fixture.engine().getService<nodes::NodesPlugin>().getComponentTypes().find(name);
    }

    test::EngineFixture fixture{makeFiles()};
    std::shared_ptr<nodes::World> world = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<NodeTree3D> tree = world->getTree<NodeTree3D>();
};

// The listener stands at the first node that holds one and faces the `-z` of the node, and it measures its velocity from the motion of the node over the frame.
TEST_F(AudioComponents3DTest, PlacesTheListenerAtItsNode) {
    Node3D head = tree->add({.position = {1.0F, 2.0F, 3.0F}, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kHalfPi)});
    static_cast<void>(head.addComponent(findType("listener3d")));
    fixture.frames(1);

    const audio::Listener& placed = mixer().getListener();
    test::VectorExpectations::expectNear(placed.position, {1.0F, 2.0F, 3.0F});
    test::VectorExpectations::expectNear(placed.forward, {-1.0F, 0.0F, 0.0F});
    test::VectorExpectations::expectNear(placed.up, {0.0F, 1.0F, 0.0F});

    head.setPosition({1.0F, 2.0F, 5.0F});
    fixture.frames(1);
    const auto seconds = static_cast<float>(fixture.engine().getClock().getDelta());
    test::VectorExpectations::expectNear(mixer().getListener().velocity, {0.0F, 0.0F, 2.0F / seconds});
}

// A sound plays while its node is active and it is on, from the start each time it begins, and stops with its component.
TEST_F(AudioComponents3DTest, PlaysASoundWhileItsNodeRuns) {
    Node3D radio = tree->add({.position = {2.0F, 0.0F, -1.0F}});
    nodes::Component speaker = radio.addComponent(findType("sound3d"), core::Json{{"sound", "audio/tone.wav"}, {"outerGain", 0.5}, {"outerHighGain", 0.25}});
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 1U);
    EXPECT_DOUBLE_EQ(speaker.get("outerHighGain").getNumber(), 0.25);

    // The components stop their voices after the mixer played the frame, so the next frame plays the short fade that ends the voice without a click.
    radio.setEnabled(false);
    fixture.frames(2);
    EXPECT_EQ(mixer().getVoiceCount(), 0U);

    radio.setEnabled(true);
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 1U);

    speaker.set("playing", core::Variant::fromBool(false));
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 0U);

    speaker.set("playing", core::Variant::fromBool(true));
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 1U);

    speaker.remove();
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 0U);
}

// A sound begins at its start time, which wraps around the end of a sound that loops, while one that does not loop has nothing to play past its end.
TEST_F(AudioComponents3DTest, BeginsASoundAtItsStartTime) {
    nodes::Component speaker = tree->add({}).addComponent(findType("sound3d"), core::Json{{"sound", "audio/tone.wav"}, {"startAt", 0.25}});
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 1U);

    speaker.set("loop", core::Variant::fromBool(false));
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 0U);

    speaker.set("playing", core::Variant::fromBool(false));
    speaker.set("startAt", core::Variant::fromNumber(0.0));
    speaker.set("playing", core::Variant::fromBool(true));
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 1U);
}

// The listener, the sounds of nodes and the voices at a point of the world stay where they were in it, so none of them moves for the Doppler effect.
TEST_F(AudioComponents3DTest, HearsNoMotionAsTheOriginMoves) {
    static_cast<void>(tree->add({.position = {1000.0F, 1.0F, 0.0F}}).addComponent(findType("listener3d")));
    static_cast<void>(tree->add({.position = {1003.0F, 1.0F, 0.0F}}).addComponent(findType("sound3d"), core::Json{{"sound", "audio/tone.wav"}, {"loop", true}}));
    const audio::Sound tone(fixture.engine().getAssets().load<std::shared_ptr<audio::SoundData>>("sound", "audio/tone.wav"));
    const audio::Mixer::VoiceId point = mixer().play(tone, {.loop = true, .emitter = audio::Emitter{.position = {1000.0F, 1.0F, -4.0F}}});
    fixture.frames(3);

    tree->shiftOrigin({1000.0, 0.0, 0.0});
    test::VectorExpectations::expectNear(mixer().getListener().position, {0.0F, 1.0F, 0.0F});
    fixture.frames(2);

    test::VectorExpectations::expectNear(mixer().getListener().position, {0.0F, 1.0F, 0.0F});
    test::VectorExpectations::expectNear(mixer().getListener().velocity, {0.0F, 0.0F, 0.0F});

    const std::optional<audio::Spatializer::Mix> mix = mixer().getSpatialMix(point);
    ASSERT_TRUE(mix.has_value());
    EXPECT_NEAR(mix->pitch, 1.0F, 1e-4F);
    EXPECT_NEAR(mix->distance, 4.0F, 1e-3F);
}

// The world of the fixture lives on past the app, as one in a global of a script does, so its sound has to end while the mixer still runs.
TEST_F(AudioComponents3DTest, EndsAWorldThatTheAppStillHoldsWhenItStops) {
    static_cast<void>(tree->add({}).addComponent(findType("sound3d"), core::Json{{"sound", "audio/tone.wav"}}));
    fixture.frames(1);
    EXPECT_EQ(mixer().getVoiceCount(), 1U);

    fixture.engine().stop();
    EXPECT_TRUE(world->isDestroyed());
}

TEST_F(AudioComponents3DTest, RefusesSoundsThatCannotPlay) {
    Node3D radio = tree->add({});
    EXPECT_THROW(static_cast<void>(radio.addComponent(findType("sound3d"), core::Json{{"bus", "radio"}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(radio.addComponent(findType("sound3d"), core::Json{{"outerGain", 2.0}})), std::invalid_argument);
}

} // namespace haylen::nodes3d
