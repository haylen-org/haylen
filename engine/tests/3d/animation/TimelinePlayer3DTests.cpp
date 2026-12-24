#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/animation/TimelinePlayer3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::animation3d {

// Plays sequences on a stage of nodes: a door whose animator holds a clip of one second that lifts its hinge one meter, a lamp, a speaker and two cameras.
class TimelinePlayer3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        animator.addClip(rise());
    }

    [[nodiscard]] static std::shared_ptr<Timeline3D> read(std::string_view text) {
        const core::Json document = core::JsonReader::parse(text, "scene.timeline");
        return std::make_shared<Timeline3D>(Timeline3D::read(core::JsonReader(document, "scene.timeline")));
    }

    // A clip of one second that holds the hinge at its place.
    [[nodiscard]] static std::shared_ptr<const Clip3D> shut() {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hinge", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = "shut", .tracks = std::move(tracks)}));
    }

    [[nodiscard]] static std::shared_ptr<const Clip3D> rise() {
        std::vector<Track3D> tracks;
        tracks.push_back(Track3D({.target = "Hinge", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}}));
        return std::make_shared<const Clip3D>(Clip3D({.name = "open", .tracks = std::move(tracks)}));
    }

    [[nodiscard]] const nodes::ComponentTypes& types() {
        return app.engine().getService<nodes::NodesPlugin>().getComponentTypes();
    }

    [[nodiscard]] std::shared_ptr<TimelinePlayer3D> play(std::shared_ptr<const Timeline3D> timeline, const TimelinePlayer3D::Options& options = {}) {
        return std::make_shared<TimelinePlayer3D>(std::move(timeline), stage, types(), options);
    }

    // Connects a player to the record of its events and its end.
    void listen(TimelinePlayer3D& player) {
        player.eventFired.connect([this](const animation::Event& event) { reported.push_back(event.name); });
        player.completed.connect([this](const animation::Event& event) { reported.push_back("complete " + event.name); });
    }

    // Expects a player of the sequence to fail with a sentence that holds the text.
    void expectRefused(std::string_view text, std::string_view expected) {
        try {
            static_cast<void>(play(read(text)));
            ADD_FAILURE() << "The player took: " << text;
        } catch (const std::invalid_argument& error) {
            EXPECT_NE(std::string(error.what()).find(expected), std::string::npos) << error.what();
        }
    }

    // A door that opens over two seconds, a lamp that moves and lights up, two camera cuts and two events.
    // clang-format off
    static constexpr std::string_view kScene = R"({
    "name": "entrance", "duration": 4,
    "clips": [{"node": "Door", "segments": [{"start": 0, "duration": 2, "clip": "open", "speed": 0.5}]}],
    "cameras": [{"time": 0, "node": "Cameras/Wide"}, {"time": 2.5, "node": "Cameras/Close"}],
    "events": [{"time": 1, "name": "knock"}, {"time": 3.5, "name": "bell"}],
    "properties": [
        {"node": "Lamp", "property": "position", "keys": [{"time": 0, "value": [0, 0, 0]}, {"time": 2, "value": [2, 0, 0]}]},
        {"node": "Lamp", "property": "visible", "keys": [{"time": 0, "value": false}, {"time": 3, "value": true}]}
    ]
})";
    // clang-format on

    // The sounds that the segments of a sequence and the speaker name.
    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> tone = test::TestFiles::wav(48000, 1, std::vector<float>(4800, 0.5F));
        const std::string bytes(tone.begin(), tone.end());
        return {{"content/audio/steps.wav", bytes}, {"content/audio/door.wav", bytes}, {"content/audio/hum.wav", bytes}};
    }

    test::EngineFixture app{makeFiles()};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    nodes3d::Node3D stage = world->getTree<nodes3d::NodeTree3D>()->add({.name = "Stage"});
    nodes3d::Node3D door = stage.add({.name = "Door"});
    nodes3d::Node3D hinge = door.add({.name = "Hinge"});
    nodes3d::Node3D lamp = stage.add({.name = "Lamp"});
    nodes3d::Node3D speaker = stage.add({.name = "Speaker"});
    nodes3d::Node3D cameras = stage.add({.name = "Cameras"});
    nodes3d::Node3D wide = cameras.add({.name = "Wide"});
    nodes3d::Node3D close = cameras.add({.name = "Close"});
    Animator3D animator{door.addComponent(app.engine().getService<Animation3DPlugin>().getAnimatorType())};
    nodes::Component sound = speaker.addComponent(types().find("sound3d"), core::Json{{"playing", false}});
    std::vector<std::string> reported;
};

TEST_F(TimelinePlayer3DTest, ShowsTheSequenceAtItsTimeAndReportsWhatItPasses) {
    const std::shared_ptr<TimelinePlayer3D> player = play(read(kScene));
    listen(*player);
    EXPECT_FLOAT_EQ(lamp.getPosition().x, 0.0F);
    EXPECT_FALSE(lamp.isVisible());
    EXPECT_EQ(animator.getClip(), "open");
    EXPECT_TRUE(animator.isPaused());
    EXPECT_EQ(player->getCamera(), wide);

    // The animator shows the clip at half the time of the sequence, which its segment plays at half speed.
    player->update(1.0F);
    EXPECT_FLOAT_EQ(player->getTime(), 1.0F);
    EXPECT_FLOAT_EQ(lamp.getPosition().x, 1.0F);
    EXPECT_FLOAT_EQ(animator.getTime(), 0.5F);
    EXPECT_EQ(reported, (std::vector<std::string>{"knock"}));
    app.frames(1);
    EXPECT_NEAR(hinge.getPosition().y, 0.5F, 1e-4F);

    // A time set shows the sequence there without the events between, holding the last pose of the segment that ended.
    player->setTime(3.0F);
    EXPECT_FLOAT_EQ(lamp.getPosition().x, 2.0F);
    EXPECT_TRUE(lamp.isVisible());
    EXPECT_EQ(player->getCamera(), close);
    EXPECT_FLOAT_EQ(animator.getTime(), 1.0F);
    EXPECT_EQ(reported.size(), 1U);

    // A sequence that plays once ends there, and plays again from its start.
    player->update(2.0F);
    EXPECT_EQ(reported, (std::vector<std::string>{"knock", "bell", "complete entrance"}));
    EXPECT_TRUE(player->isFinished());
    EXPECT_FALSE(player->isMoving());
    player->play();
    EXPECT_FLOAT_EQ(player->getTime(), 0.0F);
    EXPECT_FALSE(lamp.isVisible());
    EXPECT_TRUE(player->isMoving());

    EXPECT_THROW(player->setTime(5.0F), std::invalid_argument);
    EXPECT_THROW(player->update(-1.0F), std::invalid_argument);
}

// A listener that stops the player at the first event still leaves the others of the update and its end to report.
TEST_F(TimelinePlayer3DTest, ReportsAnUpdateWholeWhenAListenerMovesThePlayer) {
    const std::shared_ptr<TimelinePlayer3D> player = play(read(kScene), {.loop = animation::Loop::Once});
    listen(*player);
    std::vector<float> ends;
    player->eventFired.connect([&player](const animation::Event&) { player->stop(); });
    player->completed.connect([&ends](const animation::Event& event) { ends.push_back(event.time); });
    player->update(5.0F);
    EXPECT_EQ(reported, (std::vector<std::string>{"knock", "bell", "complete entrance"}));
    EXPECT_EQ(ends, (std::vector<float>{4.0F}));
    EXPECT_FLOAT_EQ(player->getTime(), 0.0F);
}

// The time of a clip wraps around its ends and shows its end on an end, and the clip holds the start of the first segment before it and the end of the last segment after it.
TEST_F(TimelinePlayer3DTest, WrapsTheClipOfASegmentAroundItsEnds) {
    const std::shared_ptr<TimelinePlayer3D> player = play(read(R"({"duration": 5, "clips": [{"node": "Door", "segments": [{"start": 1, "duration": 3, "clip": "open", "offset": 0.25}]}]})"), {.loop = animation::Loop::Loop});
    EXPECT_FLOAT_EQ(animator.getTime(), 0.25F);
    player->setTime(1.75F);
    EXPECT_FLOAT_EQ(animator.getTime(), 1.0F);
    player->setTime(2.5F);
    EXPECT_FLOAT_EQ(animator.getTime(), 0.75F);
    player->setTime(4.5F);
    EXPECT_FLOAT_EQ(animator.getTime(), 0.25F);

    // A sequence that loops wraps its own time too.
    player->setTime(4.0F);
    player->update(2.0F);
    EXPECT_FLOAT_EQ(player->getTime(), 1.0F);
}

// Two segments that overlap crossfade over their overlap along the curve of the second one, at any time that the player shows, and the second clip shows alone after it.
TEST_F(TimelinePlayer3DTest, CrossfadesOverTheOverlapOfTwoSegments) {
    animator.addClip(shut());
    const std::shared_ptr<TimelinePlayer3D> player = play(read(R"({"duration": 4, "clips": [{"node": "Door", "segments": [{"start": 0, "duration": 2, "clip": "open", "speed": 0.5}, {"start": 1, "duration": 2, "clip": "shut", "ease": "quadIn"}]}]})"));
    player->setTime(1.5F);
    app.frames(1);
    EXPECT_EQ(animator.getClip(), "shut");
    EXPECT_TRUE(animator.isCrossfading());
    EXPECT_NEAR(hinge.getPosition().y, 0.75F * 0.75F, 1e-4F);

    player->setTime(1.0F);
    app.frames(1);
    EXPECT_NEAR(hinge.getPosition().y, 0.5F, 1e-4F);

    player->setTime(2.5F);
    app.frames(1);
    EXPECT_FALSE(animator.isCrossfading());
    EXPECT_NEAR(hinge.getPosition().y, 0.0F, 1e-4F);

    player->setTime(0.5F);
    app.frames(1);
    EXPECT_EQ(animator.getClip(), "open");
    EXPECT_NEAR(hinge.getPosition().y, 0.25F, 1e-4F);

    // Within one overlap an update moves the crossfade without allocating.
    player->setTime(1.1F);
    const test::AllocationTracker tracker;
    player->update(0.1F);
    player->update(0.1F);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A sound plays from the offset of its segment when the time plays past its start, from the matching point when a time set or a pause left the time inside it, and stops when the time leaves it, moves backward or waits.
TEST_F(TimelinePlayer3DTest, PlaysTheSoundsOfTheSegmentsFromTheMatchingPoint) {
    const std::shared_ptr<TimelinePlayer3D> player = play(read(R"({"duration": 4, "sounds": [{"start": 1, "duration": 1, "node": "Speaker", "offset": 0.25}]})"));
    sound.set("pitch", core::Variant::fromNumber(2.0));
    const auto playing = [this] { return sound.get("playing").getBool(); };
    const auto startAt = [this] { return sound.get("startAt").getNumber(); };
    player->update(0.5F);
    EXPECT_FALSE(playing());
    player->update(0.6F);
    EXPECT_TRUE(playing());
    EXPECT_NEAR(startAt(), 0.25, 1e-5);

    player->setTime(1.5F);
    EXPECT_FALSE(playing());
    player->update(0.2F);
    EXPECT_TRUE(playing());
    EXPECT_NEAR(startAt(), 0.25 + (0.7 * 2.0), 1e-5);
    player->update(0.5F);
    EXPECT_FALSE(playing());
    EXPECT_NEAR(startAt(), 0.0, 1e-5);

    player->setTime(1.1F);
    player->update(0.1F);
    player->pause();
    EXPECT_FALSE(playing());
    player->play();
    EXPECT_FALSE(playing());
    player->update(0.1F);
    EXPECT_TRUE(playing());
    EXPECT_NEAR(startAt(), 0.25 + (0.3 * 2.0), 1e-5);

    player->setSpeed(-1.0F);
    player->update(0.1F);
    EXPECT_FALSE(playing());
}

// A sound loops until something stops it, so a player that goes takes its sound along, and leaves the sound that a later player or the app began. The sound keeps the start and the file that the app gave it, whichever player and segments played it, and what the app sets while one plays stays.
TEST_F(TimelinePlayer3DTest, StopsItsSoundsAsItEnds) {
    const std::shared_ptr<Timeline3D> timeline = read(R"({"duration": 4, "sounds": [{"start": 0, "duration": 4, "node": "Speaker", "offset": 0.25}]})");
    const auto playing = [this] { return sound.get("playing").getBool(); };
    const auto startAt = [this] { return sound.get("startAt").getNumber(); };
    sound.set("startAt", core::Variant::fromNumber(0.5));
    std::shared_ptr<TimelinePlayer3D> first = play(timeline);
    first->update(0.1F);
    std::shared_ptr<TimelinePlayer3D> second = play(timeline);
    second->update(0.1F);
    first.reset();
    EXPECT_TRUE(playing());
    second.reset();
    EXPECT_FALSE(playing());
    EXPECT_EQ(startAt(), 0.5);

    std::shared_ptr<TimelinePlayer3D> third = play(timeline);
    third->update(0.1F);
    sound.set("playing", core::Variant::fromBool(false));
    EXPECT_EQ(startAt(), 0.5);
    sound.set("playing", core::Variant::fromBool(true));
    third.reset();
    EXPECT_TRUE(playing());
    EXPECT_EQ(startAt(), 0.5);

    const std::shared_ptr<Timeline3D> files = read(R"({"duration": 2, "sounds": [{"start": 0, "duration": 1, "node": "Speaker", "sound": "audio/steps.wav"}, {"start": 1, "duration": 1, "node": "Speaker", "sound": "audio/door.wav", "offset": 0.25}]})");
    const auto file = [this] { return sound.get("sound").getString(); };
    sound.set("sound", core::Variant::fromString("audio/hum.wav"));
    const std::shared_ptr<TimelinePlayer3D> fourth = play(files);
    fourth->update(0.5F);
    EXPECT_EQ(file(), "audio/steps.wav");
    fourth->update(1.0F);
    EXPECT_EQ(file(), "audio/door.wav");
    fourth->pause();
    EXPECT_EQ(file(), "audio/hum.wav");
    EXPECT_EQ(startAt(), 0.5);

    fourth->play();
    fourth->update(0.1F);
    sound.set("sound", core::Variant::fromString("audio/steps.wav"));
    fourth->pause();
    EXPECT_EQ(file(), "audio/steps.wav");
    EXPECT_EQ(startAt(), 0.5);
}

// The segments of one node share its component, so the sound that ends never stops the one that starts, also where the time wraps to a segment before it.
TEST_F(TimelinePlayer3DTest, HandsTheSoundOfANodeFromOneSegmentToTheNext) {
    const std::shared_ptr<TimelinePlayer3D> player = play(read(R"({"duration": 2, "sounds": [{"start": 0, "duration": 1, "node": "Speaker", "offset": 0.1}, {"start": 1, "duration": 1, "node": "Speaker", "offset": 0.2}]})"), {.loop = animation::Loop::Loop});
    for (const double expected : {0.1, 0.2, 0.1}) {
        player->update(expected == 0.1 && player->getTime() == 0.0F ? 0.5F : 1.0F);
        EXPECT_TRUE(sound.get("playing").getBool());
        EXPECT_NEAR(sound.get("startAt").getNumber(), expected, 1e-5);
    }
}

// The camera reports each change once with its node, also after a time set, and a listener that moves the time hears the change that it makes once it returned.
TEST_F(TimelinePlayer3DTest, ReportsTheCutsWithTheirCameras) {
    const std::shared_ptr<TimelinePlayer3D> player = play(read(kScene));
    std::vector<std::string> cuts;
    core::Connection connection = player->cameraCut.connect([&cuts](const TimelinePlayer3D::CameraCut& cut) { cuts.push_back(cut.camera.getName()); });
    player->update(1.0F);
    EXPECT_TRUE(cuts.empty());
    player->update(2.0F);
    player->update(0.1F);
    EXPECT_EQ(cuts, (std::vector<std::string>{"Close"}));
    player->setTime(0.0F);
    EXPECT_EQ(cuts, (std::vector<std::string>{"Close", "Wide"}));

    connection.disconnect();
    cuts.clear();
    // clang-format off
    player->cameraCut.connect([&cuts, &player](const TimelinePlayer3D::CameraCut& cut) {
        cuts.push_back(cut.camera.getName());
        if (cuts.size() == 1) {
            player->setTime(0.0F);
        }
        cuts.emplace_back("returned");
    });
    // clang-format on
    player->setTime(3.0F);
    EXPECT_EQ(cuts, (std::vector<std::string>{"Close", "returned", "Wide", "returned"}));
}

// A track of a component reads its keys for the kind of its property and travels along the curve of each key.
TEST_F(TimelinePlayer3DTest, WritesThePropertiesOfComponentsByTheirKinds) {
    // clang-format off
    const std::shared_ptr<TimelinePlayer3D> player = play(read(R"({"duration": 2, "properties": [
        {"node": "Speaker", "property": "sound3d.volume", "keys": [{"time": 0, "value": 0, "ease": "quadIn"}, {"time": 2, "value": 1}]},
        {"node": "Speaker", "property": "sound3d.loop", "keys": [{"time": 0, "value": false, "interpolation": "step"}, {"time": 1, "value": true, "interpolation": "step"}]}
    ]})"));
    // clang-format on
    player->update(1.0F);
    EXPECT_NEAR(sound.get("volume").getNumber(), 0.25, 1e-5);
    EXPECT_TRUE(sound.get("loop").getBool());

    expectRefused(R"({"duration": 2, "properties": [{"node": "Speaker", "property": "sound3d.bus", "keys": [{"time": 0, "value": "music"}]}]})", "interpolation \"step\"");
    expectRefused(R"({"duration": 2, "properties": [{"node": "Speaker", "property": "sound3d.volume", "keys": [{"time": 0, "value": "loud"}]}]})", "\"volume\"");
    expectRefused(R"({"duration": 2, "properties": [{"node": "Speaker", "property": "sound3d.echo", "keys": [{"time": 0, "value": 1}]}]})", "no property \"echo\"");
    expectRefused(R"({"duration": 2, "properties": [{"node": "Lamp", "property": "sound3d.volume", "keys": [{"time": 0, "value": 1}]}]})", "holds no \"sound3d\" component");
    expectRefused(R"({"duration": 2, "properties": [{"node": "Lamp", "property": "glow3d.power", "keys": [{"time": 0, "value": 1}]}]})", "no plugin of the app adds");
}

// The angles of a cone hold together before and after a jump, though the inner angle of the later key passes the outer one of the earlier key.
TEST_F(TimelinePlayer3DTest, WritesThePropertiesOfAComponentTogether) {
    const nodes::Component light = lamp.addComponent(types().find("light3d"), core::Json{{"type", "spot"}});
    // clang-format off
    const std::shared_ptr<TimelinePlayer3D> player = play(read(R"({"duration": 2, "properties": [
        {"node": "Lamp", "property": "light3d.innerConeAngle", "keys": [{"time": 0, "value": 0.2}, {"time": 2, "value": 0.6}]},
        {"node": "Lamp", "property": "light3d.outerConeAngle", "keys": [{"time": 0, "value": 0.5}, {"time": 2, "value": 0.9}]}
    ]})"));
    // clang-format on

    for (const auto& [time, inner, outer] : {std::tuple(2.0F, 0.6, 0.9), std::tuple(0.0F, 0.2, 0.5)}) {
        player->setTime(time);
        EXPECT_NEAR(light.get("innerConeAngle").getNumber(), inner, 1e-5);
        EXPECT_NEAR(light.get("outerConeAngle").getNumber(), outer, 1e-5);
    }
}

TEST_F(TimelinePlayer3DTest, RefusesASequenceThatNamesWhatTheStageLacks) {
    expectRefused(R"({"duration": 2, "cameras": [{"time": 0, "node": "Cameras/Top"}]})", "\"Stage\" lacks under it");
    expectRefused(R"({"duration": 2, "clips": [{"node": "Lamp", "segments": []}]})", "holds no \"animator3d\" component");
    expectRefused(R"({"duration": 2, "clips": [{"node": "Door", "segments": [{"start": 0, "duration": 1, "clip": "close"}]}]})", "no clip named \"close\"");
    expectRefused(R"({"duration": 2, "sounds": [{"start": 0, "duration": 1, "node": "Lamp"}]})", "holds no \"sound3d\" component");
    EXPECT_THROW(static_cast<void>(play(read(kScene), {.speed = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(play(read(kScene), {.time = 9.0F})), std::invalid_argument);
}

// A replaced sequence reaches its players at the time they reached, and a sequence that one of them cannot play leaves every one as it was.
TEST_F(TimelinePlayer3DTest, FollowsAReplacedSequenceAndRefusesOneItCannotPlay) {
    const std::shared_ptr<Timeline3D> timeline = read(kScene);
    const std::shared_ptr<TimelinePlayer3D> player = play(timeline);
    player->update(1.0F);

    EXPECT_THROW(timeline->replace(Timeline3D::read(core::JsonReader(core::Json::parse(R"({"duration": 2, "cameras": [{"time": 0, "node": "Gone"}]})"), "scene.timeline"))), std::invalid_argument);
    EXPECT_FLOAT_EQ(timeline->getDuration(), 4.0F);
    player->update(0.5F);
    EXPECT_FLOAT_EQ(lamp.getPosition().x, 1.5F);

    timeline->replace(Timeline3D::read(core::JsonReader(core::Json::parse(R"({"duration": 1, "properties": [{"node": "Lamp", "property": "position", "keys": [{"time": 0, "value": [0, 3, 0]}]}]})"), "scene.timeline")));
    EXPECT_FLOAT_EQ(player->getTime(), 1.0F);
    EXPECT_FLOAT_EQ(lamp.getPosition().y, 3.0F);
    EXPECT_FALSE(player->getCamera().isValid());
}

// The player of a finished scene stays until the script lets go of it, and holds back no change of the sequence for the player of the next scene.
TEST_F(TimelinePlayer3DTest, ReplacesASequenceWhosePlayerLostItsRoot) {
    const std::shared_ptr<Timeline3D> timeline = read(R"({"duration": 2, "properties": [{"node": "", "property": "position", "keys": [{"time": 0, "value": [0, 1, 0]}]}]})");
    nodes3d::Node3D finished = world->getTree<nodes3d::NodeTree3D>()->add({.name = "Finished"});
    TimelinePlayer3D over(timeline, finished, types(), {});
    const std::shared_ptr<TimelinePlayer3D> player = play(timeline);
    finished.destroy();

    timeline->replace(std::move(*read(R"({"duration": 1, "cameras": [{"time": 0, "node": "Lamp"}], "properties": [{"node": "Lamp", "property": "position", "keys": [{"time": 0, "value": [0, 3, 0]}]}]})")));
    EXPECT_FLOAT_EQ(lamp.getPosition().y, 3.0F);
    EXPECT_FALSE(over.getCamera().isValid());
    EXPECT_THROW(over.update(0.1F), std::logic_error);
}

// An editor may replace the sequence as it hears an event, so the listeners still hear the events and the end of the sequence that the update played.
TEST_F(TimelinePlayer3DTest, ReportsAnUpdateWholeWhenAListenerReplacesTheSequence) {
    const std::shared_ptr<Timeline3D> timeline = read(kScene);
    const std::shared_ptr<TimelinePlayer3D> player = play(timeline, {.loop = animation::Loop::Once});
    player->eventFired.connect([&timeline](const animation::Event&) { timeline->replace(std::move(*read(R"({"name": "empty", "duration": 1})"))); });
    listen(*player);
    player->update(5.0F);
    EXPECT_EQ(reported, (std::vector<std::string>{"knock", "bell", "complete entrance"}));
    EXPECT_EQ(timeline->getName(), "empty");
    EXPECT_FLOAT_EQ(player->getTime(), 1.0F);
}

// The cuts of a replaced sequence come once every player follows it, so a listener of a cut moves another player of the sequence and replaces the sequence again.
TEST_F(TimelinePlayer3DTest, MovesEveryPlayerBeforeItReportsTheCutsOfAReplacedSequence) {
    const std::shared_ptr<Timeline3D> timeline = read(kScene);
    const std::shared_ptr<TimelinePlayer3D> first = play(timeline);
    const std::shared_ptr<TimelinePlayer3D> second = play(timeline);
    int cuts = 0;
    // clang-format off
    first->cameraCut.connect([&](const TimelinePlayer3D::CameraCut& cut) {
        ++cuts;
        if (cuts > 1) {
            return;
        }

        EXPECT_EQ(cut.camera, close);
        EXPECT_EQ(second->getCamera(), close);
        second->setTime(1.0F);
        timeline->replace(std::move(*read(R"({"duration": 1, "properties": [{"node": "Lamp", "property": "position", "keys": [{"time": 0, "value": [0, 3, 0]}]}]})")));
    });
    // clang-format on
    timeline->replace(std::move(*read(R"({"duration": 2, "cameras": [{"time": 0, "node": "Cameras/Close"}]})")));
    EXPECT_EQ(cuts, 2);
    EXPECT_FALSE(first->getCamera().isValid());
    EXPECT_FALSE(second->getCamera().isValid());
    EXPECT_FLOAT_EQ(lamp.getPosition().y, 3.0F);
}

// Once every animator shows the clip of its segment, an update writes the sequence without allocating.
TEST_F(TimelinePlayer3DTest, PlaysWithoutAllocating) {
    const std::shared_ptr<TimelinePlayer3D> player = play(read(kScene), {.loop = animation::Loop::Loop});
    for (int update = 0; update < 40; ++update) {
        player->update(0.1F);
    }

    const test::AllocationTracker tracker;
    for (int update = 0; update < 10; ++update) {
        player->update(0.1F);
    }
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::animation3d
