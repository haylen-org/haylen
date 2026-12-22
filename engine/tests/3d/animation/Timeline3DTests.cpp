#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::animation3d {

class Timeline3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static Timeline3D read(std::string_view text) {
        const core::Json document = core::JsonReader::parse(text, "scene.timeline");
        return Timeline3D::read(core::JsonReader(document, "scene.timeline"));
    }

    // Expects the description to fail with a sentence that holds the text.
    static void expectRefused(std::string_view text, std::string_view expected) {
        try {
            static_cast<void>(read(text));
            ADD_FAILURE() << "The timeline read: " << text;
        } catch (const std::invalid_argument& error) {
            EXPECT_NE(std::string(error.what()).find(expected), std::string::npos) << error.what();
        }
    }
};

TEST_F(Timeline3DTest, ReadsTheClipsCutsSoundsEventsAndKeysOfASequence) {
    // clang-format off
    const Timeline3D timeline = read(R"({
        "name": "intro", "duration": 6,
        "clips": [{"node": "hero", "segments": [{"start": 0, "duration": 2, "clip": "walk"}, {"start": 1.5, "duration": 3.5, "clip": "wave", "offset": 0.5, "speed": -1, "ease": "sineInOut"}]}],
        "cameras": [{"time": 0, "node": "cameras/wide"}, {"time": 4, "node": "cameras/close"}],
        "sounds": [{"start": 1, "duration": 2, "node": "hero", "sound": "audio/step.ogg", "offset": 0.25}],
        "events": [{"time": 5, "name": "end"}, {"time": 1, "name": "door", "data": {"open": true}}],
        "properties": [
            {"node": "", "property": "rotation", "keys": [{"time": 0, "value": [0, 0, 0, 2]}]},
            {"node": "lamp", "property": "visible", "keys": [{"time": 0, "value": false}, {"time": 3, "value": true}]},
            {"node": "hero", "property": "sound3d.volume", "keys": [{"time": 0, "value": 0}, {"time": 2, "value": 1, "ease": "quadIn"}]}
        ]
    })");
    // clang-format on

    EXPECT_EQ(timeline.getName(), "intro");
    EXPECT_FLOAT_EQ(timeline.getDuration(), 6.0F);
    ASSERT_EQ(timeline.getClips().size(), 1U);
    ASSERT_EQ(timeline.getClips()[0].segments.size(), 2U);
    EXPECT_EQ(timeline.getClips()[0].segments[1].clip, "wave");
    EXPECT_FLOAT_EQ(timeline.getClips()[0].segments[1].offset, 0.5F);
    EXPECT_FLOAT_EQ(timeline.getClips()[0].segments[1].speed, -1.0F);
    EXPECT_EQ(timeline.getClips()[0].segments[0].ease, math::Easing::Type::Linear);
    EXPECT_EQ(timeline.getClips()[0].segments[1].ease, math::Easing::Type::SineInOut);
    ASSERT_EQ(timeline.getCameras().size(), 2U);
    EXPECT_EQ(timeline.getCameras()[1].node, "cameras/close");
    ASSERT_EQ(timeline.getSounds().size(), 1U);
    EXPECT_EQ(timeline.getSounds()[0].sound, "audio/step.ogg");
    EXPECT_FLOAT_EQ(timeline.getSounds()[0].offset, 0.25F);

    // The events come in order of their times.
    ASSERT_EQ(timeline.getEvents().size(), 2U);
    EXPECT_EQ(timeline.getEvents()[0].name, "door");
    EXPECT_TRUE(timeline.getEvents()[0].data.at("open").get<bool>());

    // A track of the visibility holds its keys, a property of a component keeps its type and name, and an empty node is the root.
    ASSERT_EQ(timeline.getProperties().size(), 3U);
    EXPECT_EQ(timeline.getProperties()[0].node, "");
    EXPECT_EQ(timeline.getProperties()[1].keys[0].interpolation, animation::Interpolation::Step);
    const Timeline3D::PropertyTrack& volume = timeline.getProperties()[2];
    EXPECT_EQ(volume.target, Timeline3D::Target::Component);
    EXPECT_EQ(volume.component, "sound3d");
    EXPECT_EQ(volume.property, "volume");
    EXPECT_EQ(volume.keys[1].ease, math::Easing::Type::QuadIn);
    EXPECT_EQ(volume.keys[0].interpolation, animation::Interpolation::Linear);

    // A rotation reads normalized.
    const core::Json rotation = timeline.getProperties()[0].keys[0].value;
    EXPECT_TRUE(math::Quat::approximately(Timeline3D::readNodeValue(Timeline3D::Target::Rotation, core::JsonReader(rotation, "key")).getQuat(), math::Quat::identity()));
}

TEST_F(Timeline3DTest, RefusesWhatASequenceCannotPlay) {
    expectRefused(R"({"duration": 0})", "above 0");
    expectRefused(R"({"duration": 4000})", "3600");
    expectRefused(R"({"duration": 2, "tracks": []})", "\"tracks\"");
    expectRefused(R"({"duration": 2, "events": [{"time": 3, "name": "late"}]})", "from 0 to 2");
    expectRefused(R"({"duration": 4, "clips": [{"node": "a", "segments": [{"start": 0, "duration": 2, "clip": "x"}, {"start": 1, "duration": 1, "clip": "y"}]}]})", "End a segment after the segment that it takes over from.");
    expectRefused(R"({"duration": 4, "clips": [{"node": "a", "segments": [{"start": 1, "duration": 2, "clip": "x"}, {"start": 1, "duration": 3, "clip": "y"}]}]})", "in order of their starts");
    expectRefused(R"({"duration": 4, "clips": [{"node": "a", "segments": [{"start": 0, "duration": 2, "clip": "x"}, {"start": 1, "duration": 2, "clip": "y"}, {"start": 1.5, "duration": 2, "clip": "z"}]}]})", "At most two segments");
    expectRefused(R"({"duration": 4, "clips": [{"node": "a", "segments": [{"start": 3, "duration": 2, "clip": "x"}]}]})", "from 0 to 1");
    expectRefused(R"({"duration": 4, "clips": [{"node": "a", "segments": []}, {"node": "a", "segments": []}]})", "another clip track");
    expectRefused(R"({"duration": 4, "cameras": [{"time": 2, "node": "a"}, {"time": 1, "node": "b"}]})", "in order of their times");
    expectRefused(R"({"duration": 4, "sounds": [{"start": 0, "duration": 3, "node": "a"}, {"start": 2, "duration": 1, "node": "a"}]})", "one sound at a time");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "position", "keys": []}]})", "one key or more");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "position", "keys": [{"time": 1, "value": [0, 0, 0]}, {"time": 1, "value": [1, 0, 0]}]}]})", "in order of their times");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "position", "keys": [{"time": 0, "value": [0, 0]}]}]})", "three numbers");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "rotation", "keys": [{"time": 0, "value": [0, 0, 0, 0]}]}]})", "length above 0");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "visible", "keys": [{"time": 0, "value": true, "interpolation": "linear"}]}]})", "holds until the next key");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "position", "keys": [{"time": 0, "value": [0, 0, 0], "interpolation": "bezier"}]}]})", "\"step\" or \"linear\"");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "component", "keys": [{"time": 0, "value": 1}]}]})", "joined by a dot");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": ".volume", "keys": [{"time": 0, "value": 1}]}]})", "joined by a dot");
    expectRefused(R"({"duration": 4, "properties": [{"node": "a", "property": "scale", "keys": [{"time": 0, "value": [1, 1, 1]}]}, {"node": "a", "property": "scale", "keys": [{"time": 0, "value": [2, 2, 2]}]}]})", "another track");

    std::string many = R"({"duration": 4, "events": [)";
    for (std::size_t index = 0; index <= Timeline3D::kMaxEntries; ++index) {
        many += std::string(index == 0 ? "" : ",") + R"({"time": 0, "name": "e"})";
    }
    expectRefused(many + "]}", "at most 4096");
}

} // namespace haylen::animation3d
