#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class PaintTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The nodes of the GUI that `mountControls` mounts.
    static constexpr std::array<std::string_view, 4> kControls{"title", "play", "sound", "loading"};

    // Mounts a label, a button, a check box and a progress bar away from the corner the pointer rests in.
    std::shared_ptr<Gui> mountControls() {
        // clang-format off
        return mount(R"({"kind": "column", "padding": 200, "gap": 20, "children": [
            {"kind": "label", "id": "title", "text": "Harbor", "width": 400},
            {"kind": "button", "id": "play", "text": "Play"},
            {"kind": "checkbox", "id": "sound", "text": "Sound", "checked": true},
            {"kind": "progress", "id": "loading", "value": 0.5, "width": 400}
        ]})");
        // clang-format on
    }

    // Runs frames and returns what they allocated.
    [[nodiscard]] std::size_t trackFrames(int count) {
        const test::AllocationTracker tracker;
        frames(count);
        return tracker.getTotal();
    }

    // How many times the controls of the GUI recorded their paint, all together.
    [[nodiscard]] static std::uint64_t countRecords(const Gui& gui) {
        std::uint64_t records = 0;
        for (const std::string_view id : kControls) {
            records += getComponent(gui, id).getPaintRecords();
        }

        return records;
    }

    // The colors of the shapes a list paints, in the order it paints them.
    [[nodiscard]] static std::vector<std::uint32_t> getShapeColors(const DrawList& list) {
        std::vector<std::uint32_t> colors;
        for (const graphics2d::DrawList2D::Command& command : list.getDraws().getCommands()) {
            if (const auto* const shape = std::get_if<graphics2d::DrawList2D::Shape>(&command)) {
                colors.push_back(shape->shape.color.toRgba8());
            }
        }

        return colors;
    }

    // The characters of the first text a list paints, empty when it paints none.
    [[nodiscard]] static std::string findPaintedText(const DrawList& list) {
        for (const graphics2d::DrawList2D::Command& command : list.getDraws().getCommands()) {
            if (const auto* const text = std::get_if<graphics2d::DrawList2D::Text>(&command)) {
                return text->content;
            }
        }

        return {};
    }
};

// A node whose properties stay the same keeps its paint list from frame to frame, and a property that changes records it again once.
TEST_F(PaintTest, KeepsThePaintListOfANodeUntilAPropertyChanges) {
    auto gui = mountControls();
    frames(2);
    const Component& title = getComponent(*gui, "title");
    const std::uint64_t records = title.getPaintRecords();
    const std::size_t size = title.getPaint().size();
    const graphics2d::DrawList2D::Command* const storage = title.getPaint().getDraws().getCommands().data();
    ASSERT_GT(records, 0U);
    ASSERT_EQ(findPaintedText(title.getPaint()), "Harbor");

    frames(5);
    EXPECT_EQ(title.getPaintRecords(), records);
    EXPECT_EQ(title.getPaint().size(), size);
    EXPECT_EQ(title.getPaint().getDraws().getCommands().data(), storage);

    gui->set("title", {{"text", "Lighthouse"}});
    frames(5);
    EXPECT_EQ(title.getPaintRecords(), records + 1U);
    EXPECT_EQ(findPaintedText(title.getPaint()), "Lighthouse");
}

// A frame that draws what the frame before it drew records no paint and allocates nothing more than a frame without the GUI.
TEST_F(PaintTest, RecordsAndAllocatesNothingInARepeatedFrame) {
    frames(5);
    const std::size_t empty = trackFrames(10);

    auto gui = mountControls();
    frames(5);
    const std::uint64_t records = countRecords(*gui);
    EXPECT_EQ(trackFrames(10), empty);
    EXPECT_EQ(countRecords(*gui), records);
}

// A page in an area that scrolls sends what the area shows alone, so a page of hundreds of controls costs the GPU what a short one does.
TEST_F(PaintTest, SendsOnlyWhatAnAreaThatScrollsShows) {
    // clang-format off
    const auto count = [this](int rows) {
        auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 300, "children": [{"kind": "column", "gap": 8, "children": [)" + labels(rows) + R"(]}]})");
        gui->command(getUi().getContext(), "page", "scrollTo", core::Json{{"offset", 200}, {"animated", false}});
        frames(4);
        const std::size_t sent = getEngine().getService<graphics2d::Renderer2D>().getStats().instances;
        getUi().unmount(*gui);
        return sent;
    };
    // clang-format on

    const std::size_t instances = count(60);
    EXPECT_GT(instances, 0U);
    EXPECT_EQ(count(99), instances);
}

// A GUI that arranges, records or moves more than plain controls allocates nothing more than a frame without it once it rests.
TEST_F(PaintTest, AllocatesNothingForAnyKindOfGuiAtRest) {
    // clang-format off
    static constexpr std::array<std::string_view, 6> kGuis{
        R"({"kind": "chart", "width": 400, "height": 200, "axes": true, "legend": true, "series": [{"id": "visits", "values": [0, 5, 10, 3, 8]}, {"id": "sales", "type": "bar", "values": [4, 2, 6, 1, 7]}]})",
        R"({"kind": "splitter", "width": 420, "height": 100, "handle": "grip", "children": [{"kind": "spacer", "id": "a"}, {"kind": "spacer", "id": "b"}, {"kind": "spacer", "id": "c"}]})",
        R"({"kind": "timeline", "width": 520, "duration": 10, "labelWidth": 120, "tracks": [{"id": "music", "text": "Music", "clips": [{"id": "intro", "start": 2, "length": 3, "text": "Intro"}]}, {"id": "lights", "text": "Lights", "keys": [{"id": "flash", "time": 6, "text": "Flash"}]}]})",
        R"({"kind": "treeTable", "width": 400, "height": 300, "columns": [{"key": "name", "text": "Name"}, {"key": "size", "text": "Size", "width": 100}], "expanded": ["docs"], "items": [{"id": "docs", "name": "Docs", "size": 3, "children": [{"id": "a", "name": "Alpha", "size": 1}, {"id": "b", "name": "Beta", "size": 2}]}]})",
        R"({"kind": "button", "text": "Play", "style": {"transition": {"duration": 0.2}, "hovered": {"background": "#2E7D32"}}})",
        R"({"kind": "scroll", "width": 400, "height": 120, "children": [{"kind": "column", "children": [{"kind": "label", "text": "One"}, {"kind": "label", "text": "Two"}, {"kind": "label", "text": "Three"}, {"kind": "label", "text": "Four"}, {"kind": "label", "text": "Five"}]}]})",
    };
    // clang-format on
    frames(10);
    const std::size_t empty = trackFrames(30);
    for (const std::string_view source : kGuis) {
        auto gui = mount(R"({"kind": "column", "padding": 200, "children": [)" + std::string(source) + "]}");
        frames(10);
        EXPECT_EQ(trackFrames(30), empty) << source;
        getUi().unmount(*gui);
    }
}

// The pointer over a default button records its highlight alone, so the label of the button never records its text again.
TEST_F(PaintTest, RecordsOnlyTheHighlightOfAHoveredButton) {
    auto gui = mountControls();
    frames(2);
    const Component& play = getComponent(*gui, "play");
    const std::uint64_t records = play.getPaintRecords();
    const std::vector<std::uint32_t> resting = getShapeColors(play.getLayer(PaintLayer::Highlight));
    ASSERT_FALSE(resting.empty());

    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "play").getCenter());
    frames(getTransitionFrames());
    EXPECT_EQ(play.getPaintRecords(), records);
    EXPECT_NE(getShapeColors(play.getLayer(PaintLayer::Highlight)), resting);
    EXPECT_EQ(play.getLayer(PaintLayer::Highlight).getDraws().count<graphics2d::DrawList2D::Text>(), 0U);
    EXPECT_EQ(findPaintedText(play.getPaint()), "Play");
}

// The focus ring records its own layer alone, so a ring that moves from one control to the next never records the paint of either control again.
TEST_F(PaintTest, MovesTheFocusRingWithoutRecordingTheControls) {
    auto gui = mountControls();
    gui->command(getUi().getContext(), "play", "focus", core::Json::object());
    frames(2);

    // A key shows the ring, which a focus that the app moves leaves hidden.
    key(input::Key::Down);
    frames(2);
    key(input::Key::Up);
    frames(getTransitionFrames());
    const Component& play = getComponent(*gui, "play");
    const Component& sound = getComponent(*gui, "sound");
    const std::uint64_t records = countRecords(*gui);
    ASSERT_TRUE(isFocused(*gui, "play"));
    ASSERT_GT(play.getLayer(PaintLayer::Focus).getDraws().count<graphics2d::DrawList2D::Shape>(), 0U);

    key(input::Key::Down);
    frames(getTransitionFrames());
    ASSERT_TRUE(isFocused(*gui, "sound"));
    EXPECT_GT(sound.getLayer(PaintLayer::Focus).getDraws().count<graphics2d::DrawList2D::Shape>(), 0U);
    EXPECT_EQ(sound.getLayer(PaintLayer::Focus).getDraws().count<graphics2d::DrawList2D::Text>(), 0U);
    EXPECT_EQ(play.getLayer(PaintLayer::Focus).getDraws().count<graphics2d::DrawList2D::Shape>(), 0U);
    EXPECT_EQ(countRecords(*gui), records);
}

// Once the pointer went over a button and away from it, the frames of every later hover allocate nothing more than frames without one.
TEST_F(PaintTest, HoversWithoutAllocatingOnceWarmedUp) {
    auto gui = mountControls();
    frames(2);
    const math::Vec2 over = getBounds(*gui, "play").getCenter();
    const math::Vec2 away{20.0F, 20.0F};
    for (int cycle = 0; cycle < 2; ++cycle) {
        pointer(platform::Event::Type::MouseMove, over);
        frames(getTransitionFrames());
        pointer(platform::Event::Type::MouseMove, away);
        frames(getTransitionFrames());
    }

    const int count = getTransitionFrames();
    const std::size_t idle = trackFrames(count * 4);
    const std::uint64_t records = countRecords(*gui);
    std::size_t hovering = 0;
    for (int cycle = 0; cycle < 2; ++cycle) {
        pointer(platform::Event::Type::MouseMove, over);
        hovering += trackFrames(count);
        pointer(platform::Event::Type::MouseMove, away);
        hovering += trackFrames(count);
    }

    EXPECT_EQ(hovering, idle);
    EXPECT_EQ(countRecords(*gui), records);
}

// A scale that changes every frame, as a tween gives it, replays the paint of the node with a new transform, so it records nothing and allocates nothing more than still frames.
TEST_F(PaintTest, ScalesANodeEveryFrameWithoutRecordingOrAllocating) {
    auto gui = mountControls();
    Transform& transform = *getComponent(*gui, "play").getTransform();
    transform.scale = {1.05F, 1.05F};
    frames(5);

    constexpr int kFrames = 20;
    const std::size_t idle = trackFrames(kFrames);
    const std::uint64_t records = countRecords(*gui);
    std::size_t scaling = 0;
    for (int frame = 0; frame < kFrames; ++frame) {
        const float scale = 1.0F + 0.05F * static_cast<float>(frame % 10);
        transform.scale = {scale, scale};
        scaling += trackFrames(1);
    }

    EXPECT_EQ(scaling, idle);
    EXPECT_EQ(countRecords(*gui), records);
}

TEST_F(PaintTest, RecordsAPolylineOnlyWithTwoPointsAWidthAndAColor) {
    DrawList list;
    Painter painter(list);
    const std::vector<math::Vec2> one{{0.0F, 0.0F}};
    const std::vector<math::Vec2> two{{0.0F, 0.0F}, {10.0F, 10.0F}};
    painter.drawPolyline(one, {});
    painter.drawPolyline(two, {.width = 0.0F});
    painter.drawPolyline(two, {.color = math::Color::transparent()});
    EXPECT_TRUE(list.empty());

    painter.drawPolyline(two, {.width = 2.0F});
    EXPECT_EQ(list.size(), 1U);
}

// The line under the header of a table lies inside the header, so the highlight of a selected first row, which paints under the content, shows whole and the line never cuts into it.
TEST_F(PaintTest, KeepsTheHeaderLineOfATableOutOfItsRows) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [
        {"kind": "table", "id": "scores", "width": 400, "columns": [{"text": "Captain"}], "rows": [{"id": "ana", "cells": ["Ana"]}], "selected": "ana"}
    ]})");
    // clang-format on
    frames(2);
    const math::Rect2D table = getBounds(*gui, "scores");
    const float rowTop = table.y + getMetric(Theme::Metric::ListRowHeight) * 0.75F;
    const float border = getMetric(Theme::Metric::BorderWidth);
    const DrawListPlayer::Drawn frame = inspect(getUi());
    int lines = 0;
    int highlights = 0;
    for (const graphics2d::Shape2D& shape : frame.shapes) {
        if (std::abs(shape.bounds.width - table.width) > 0.5F) {
            continue;
        }

        if (std::abs(shape.bounds.height - border) < 0.01F) {
            EXPECT_LE(shape.bounds.getBottom(), rowTop + 0.001F);
            ++lines;
        } else if (std::abs(shape.bounds.y - rowTop) < 0.01F) {
            ++highlights;
        }
    }

    EXPECT_EQ(lines, 1);
    EXPECT_EQ(highlights, 1);
}

} // namespace haylen::ui
