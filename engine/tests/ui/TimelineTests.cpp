#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class TimelineKindTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A timeline of ten seconds whose lanes take 400 units beside labels of 120, so a second takes 40 units, with a clip from 2 to 5 seconds on the first track and a key at 6 seconds on the second, whose moves snap to half seconds.
    // clang-format off
    static constexpr const char* kTimeline = R"({"kind": "timeline", "id": "timeline", "width": 520, "duration": 10, "snapStep": 0.5, "labelWidth": 120, "tracks": [
        {"id": "a", "text": "Music", "clips": [{"id": "intro", "start": 2, "length": 3, "text": "Intro", "color": "#FF2E7D32"}]},
        {"id": "b", "text": "Lights", "keys": [{"id": "flash", "time": 6, "text": "Flash"}]}
    ]})";
    // clang-format on

    // The color of the clip of the tests, which no part of the theme paints.
    static constexpr const char* kClipColor = "#FF2E7D32";

    std::shared_ptr<Gui> mountTimeline(const std::string& timeline = kTimeline) {
        auto gui = mount(R"({"kind": "column", "children": [)" + timeline + "]}");
        frames(3);
        return gui;
    }

    // Where a time lies along the lanes and the middle of a track, or of the ruler for the track -1.
    [[nodiscard]] math::Vec2 at(const Gui& gui, double seconds, int track) {
        const math::Rect2D area = getBounds(gui, "timeline");
        const float row = getMetric(Theme::Metric::ListRowHeight);
        const float ruler = row * 0.75F;
        const float y = track < 0 ? area.y + ruler * 0.5F : area.y + ruler + row * (static_cast<float>(track) + 0.5F);
        return {area.x + 120.0F + static_cast<float>(seconds) * 40.0F, y};
    }

    [[nodiscard]] math::Rect2D getClip() {
        const std::optional<math::Color> color = math::Color::parse(kClipColor);
        if (!color) {
            throw std::logic_error("The color of the clip does not parse.");
        }

        for (const graphics2d::Shape2D& shape : inspect(getUi()).shapes) {
            if (shape.color == *color) {
                return shape.bounds;
            }
        }

        throw std::logic_error("The UI drew no clip.");
    }

    [[nodiscard]] core::Json getTracks(const Gui& gui) {
        const std::optional<core::Json> properties = gui.getProperties("timeline");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at("tracks") : core::Json();
    }

    [[nodiscard]] std::string problem(const std::string& properties) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(R"({"kind": "timeline", )" + properties + "}")));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

TEST_F(TimelineKindTest, LaysTheClipsAlongTheLanesBesideTheLabelsOfTheTracks) {
    auto gui = mountTimeline();
    const math::Rect2D clip = getClip();
    EXPECT_NEAR(clip.x, at(*gui, 2.0, 0).x, 0.5F);
    EXPECT_NEAR(clip.width, 120.0F, 0.5F);
    EXPECT_NEAR(clip.getCenter().y, at(*gui, 2.0, 0).y, 0.5F);
    EXPECT_NEAR(findDrawnText(getUi(), "Music").origin.x, getBounds(*gui, "timeline").x + getUi().getTheme().getLength(Theme::Length::SpaceMedium), 0.5F);

    // A timeline twice as long scrolls its lanes sideways under the trackpad, while the labels stay.
    gui->set("timeline", {{"zoom", 2}});
    frames(2);
    EXPECT_NEAR(getClip().x, at(*gui, 4.0, 0).x, 0.5F);
    wheel(at(*gui, 5.0, 0), 0.0F, -100.0F, true);
    frames(2);
    EXPECT_NEAR(getClip().x, at(*gui, 4.0, 0).x - 100.0F, 0.5F);
    EXPECT_NEAR(findDrawnText(getUi(), "Music").origin.x, getBounds(*gui, "timeline").x + getUi().getTheme().getLength(Theme::Length::SpaceMedium), 0.5F);
}

// Time runs from left to right in every interface, unless the app mirrors the timeline itself.
TEST_F(TimelineKindTest, KeepsTimeFromLeftToRight) {
    getUi().setDirection(text::Direction::RightToLeft);
    auto gui = mountTimeline();
    EXPECT_NEAR(getClip().x, at(*gui, 2.0, 0).x, 0.5F);

    gui->set("timeline", {{"direction", "inherit"}});
    frames(2);
    const math::Rect2D area = getBounds(*gui, "timeline");
    EXPECT_NEAR(getClip().getRight(), area.x + area.getRight() - at(*gui, 2.0, 0).x, 0.5F);
}

TEST_F(TimelineKindTest, ScrubsThePlayheadAlongTheRulerToTheStepsOfTheSnap) {
    auto gui = mountTimeline(R"({"kind": "timeline", "id": "timeline", "width": 520, "duration": 10, "snapStep": 0.5, "labelWidth": 120, "tracks": [{"id": "a"}]})");
    drag(at(*gui, 1.0, -1), at(*gui, 4.3, -1));
    frames();
    EXPECT_EQ(findLastEvent("seek").value, (core::Json{{"time", 4.5}}));
    EXPECT_EQ(gui->getProperties("timeline")->at("time"), 4.5);

    // A tap on an empty place of a lane moves the playhead there too.
    click(at(*gui, 7.1, 0));
    frames();
    EXPECT_EQ(findLastEvent("seek").value, (core::Json{{"time", 7.0}}));
}

TEST_F(TimelineKindTest, MovesAClipAlongItsTrackAndOntoAnother) {
    auto gui = mountTimeline();
    drag(at(*gui, 3.5, 0), at(*gui, 5.0, 0));
    frames();
    EXPECT_EQ(findLastEvent("moveClip").value, (core::Json{{"clip", "intro"}, {"track", "a"}, {"start", 3.5}}));
    EXPECT_NEAR(getClip().x, at(*gui, 3.5, 0).x, 0.5F);
    EXPECT_EQ(getTracks(*gui).at(0).at("clips").at(0).at("start"), 3.5);

    drag(at(*gui, 5.0, 0), at(*gui, 5.0, 1));
    frames();
    EXPECT_EQ(findLastEvent("moveClip").value, (core::Json{{"clip", "intro"}, {"track", "b"}, {"start", 3.5}}));
    EXPECT_TRUE(getTracks(*gui).at(0).at("clips").empty());
    EXPECT_NEAR(getClip().getCenter().y, at(*gui, 3.5, 1).y, 0.5F);
}

TEST_F(TimelineKindTest, ResizesAClipFromEitherEndAndMovesAKey) {
    auto gui = mountTimeline();
    const math::Vec2 end = at(*gui, 5.0, 0) - math::Vec2{2.0F, 0.0F};
    drag(end, end + math::Vec2{40.0F, 0.0F});
    frames();
    EXPECT_EQ(findLastEvent("resizeClip").value, (core::Json{{"clip", "intro"}, {"start", 2.0}, {"length", 4.0}}));

    const math::Vec2 start = at(*gui, 2.0, 0) + math::Vec2{2.0F, 0.0F};
    drag(start, start + math::Vec2{40.0F, 0.0F});
    frames();
    EXPECT_EQ(findLastEvent("resizeClip").value, (core::Json{{"clip", "intro"}, {"start", 3.0}, {"length", 3.0}}));

    drag(at(*gui, 6.0, 1), at(*gui, 8.0, 1));
    frames();
    EXPECT_EQ(findLastEvent("moveKey").value, (core::Json{{"key", "flash"}, {"track", "b"}, {"time", 8.0}}));
    EXPECT_EQ(countEvents("timeline:moveClip"), 0U);
}

// An app that plays sets the time in every frame, and one that saves sets the tracks again, while the person drags a clip.
TEST_F(TimelineKindTest, KeepsAClipInTheHandWhileTheAppChangesTheTimeAndTheTracks) {
    auto gui = mountTimeline();
    pointer(platform::Event::Type::MouseMove, at(*gui, 3.5, 0));
    frames();
    pointer(platform::Event::Type::MouseDown, at(*gui, 3.5, 0));
    frames();
    pointer(platform::Event::Type::MouseMove, at(*gui, 4.5, 0));
    frames();
    gui->set("timeline", {{"time", 1.0}});
    pointer(platform::Event::Type::MouseMove, at(*gui, 5.0, 0));
    frames();
    gui->set("timeline", {{"tracks", {{{"id", "b"}}, {{"id", "a"}, {"clips", {{{"id", "intro"}, {"start", 2.0}, {"length", 3.0}}}}}}}});
    pointer(platform::Event::Type::MouseMove, at(*gui, 5.5, 1));
    frames();
    pointer(platform::Event::Type::MouseUp, at(*gui, 5.5, 1));
    frames(2);
    EXPECT_EQ(findLastEvent("moveClip").value, (core::Json{{"clip", "intro"}, {"track", "a"}, {"start", 4.0}}));

    // The clip that the drag picked leaves with new tracks, so the arrows move the playhead again.
    gui->set("timeline", {{"tracks", core::Json::array({{{"id", "a"}}, {{"id", "b"}}})}});
    gui->command(getUi().getContext(), "timeline", "focus", core::Json::object());
    frames(3);
    key(input::Key::Right);
    key(input::Key::Right);
    EXPECT_EQ(countEvents("timeline:moveClip"), 1U);
    EXPECT_GE(countEvents("timeline:seek"), 1U);
}

// A clip shorter than a step of the snap keeps its start and its length when the person pulls an end over the other.
TEST_F(TimelineKindTest, KeepsAClipShorterThanAStepWithinTheDuration) {
    auto gui = mountTimeline(R"({"kind": "timeline", "id": "timeline", "width": 520, "duration": 10, "snapStep": 2, "labelWidth": 120, "tracks": [{"id": "a", "clips": [{"id": "hit", "start": 0, "length": 1}]}]})");
    const math::Vec2 start = at(*gui, 0.0, 0) + math::Vec2{2.0F, 0.0F};
    drag(start, start + math::Vec2{80.0F, 0.0F});
    frames();

    const core::Json clip = getTracks(*gui).at(0).at("clips").at(0);
    EXPECT_EQ(clip.at("start"), 0.0);
    EXPECT_EQ(clip.at("length"), 1.0);
}

TEST_F(TimelineKindTest, PicksAndMovesWithTheArrowsOnceFocused) {
    auto gui = mountTimeline();
    gui->set("timeline", {{"snapStep", 0}});
    gui->command(getUi().getContext(), "timeline", "focus", core::Json::object());
    frames(3);

    // The first arrow only shows the ring, and without a snap or a pick the next ones move the playhead by a hundredth of the duration.
    key(input::Key::Right);
    EXPECT_EQ(countEvents("timeline:seek"), 0U);
    key(input::Key::Right);
    EXPECT_DOUBLE_EQ(findLastEvent("seek").value.at("time").get<double>(), 0.1);

    // Down picks the clip, and the arrows move it.
    key(input::Key::Down);
    key(input::Key::Right);
    const core::Json& moved = findLastEvent("moveClip").value;
    EXPECT_EQ(moved.at("clip"), "intro");
    EXPECT_EQ(moved.at("track"), "a");
    EXPECT_DOUBLE_EQ(moved.at("start").get<double>(), 2.1);

    // Down again picks the key of the next track.
    key(input::Key::Down);
    key(input::Key::Left);
    const core::Json& keyed = findLastEvent("moveKey").value;
    EXPECT_EQ(keyed.at("key"), "flash");
    EXPECT_EQ(keyed.at("track"), "b");
    EXPECT_DOUBLE_EQ(keyed.at("time").get<double>(), 5.9);
    EXPECT_FALSE(getComponent(*gui, "timeline").usesFocusDirection(FocusDirection::Down));
    EXPECT_TRUE(getComponent(*gui, "timeline").usesFocusDirection(FocusDirection::Up));
}

TEST_F(TimelineKindTest, ReportsProblemsOfTheTracks) {
    EXPECT_EQ(problem(R"("duration": 0)"), "The property \"duration\" of a \"timeline\" must be from 0.001 to 1000000.");
    EXPECT_EQ(problem(R"("tracks": 3)"), "The property \"tracks\" of a \"timeline\" must be a list.");
    EXPECT_EQ(problem(R"("tracks": [{"text": "A"}])"), "The property \"tracks\" of a \"timeline\" must hold objects with a non-empty string id.");
    EXPECT_EQ(problem(R"("tracks": [{"id": "a"}, {"id": "a"}])"), "The property \"tracks\" of a \"timeline\" uses the track id \"a\" more than once.");
    EXPECT_EQ(problem(R"("tracks": [{"id": "a", "clips": [{"id": "c", "start": 1}]}])"), "The property \"tracks\" of a \"timeline\" gives the track \"a\" a clip without a non-empty string id, a start and a length.");
    EXPECT_EQ(problem(R"("tracks": [{"id": "a", "clips": [{"id": "c", "start": 1, "length": 0}]}])"), "The property \"tracks\" of a \"timeline\" gives the clip \"c\" a start below zero or a length that is not above zero.");
    EXPECT_EQ(problem(R"("tracks": [{"id": "a", "clips": [{"id": "c", "start": 1, "length": 1}], "keys": [{"id": "c", "time": 1}]}])"), "The property \"tracks\" of a \"timeline\" uses the id \"c\" for more than one clip or key.");
    EXPECT_EQ(problem(R"("tracks": [{"id": "a", "keys": [{"id": "k"}]}])"), "The property \"tracks\" of a \"timeline\" gives the track \"a\" a key without a non-empty string id and a time.");
    EXPECT_EQ(problem(R"("duration": 4, "tracks": [{"id": "a", "clips": [{"id": "c", "start": 3, "length": 2}]}])"), "The property \"tracks\" of a \"timeline\" leaves the clip \"c\" past the end of \"duration\".");
    EXPECT_EQ(problem(R"("tracks": [{"id": "a", "clips": [{"id": "c", "start": 1, "length": 1, "color": "red"}]}])"), "The property \"tracks\" of a \"timeline\" gives the clip \"c\" a color that is not a color such as \"#FF2E7D32\".");
    EXPECT_EQ(problem(R"("tracks": [{"id": "a", "size": 3}])"), "Unknown key \"size\" in \"timeline.tracks\".");
}

} // namespace haylen::ui
