#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

#include "3d/graphics/KeptImages3D.hpp"
#include "haylen/3d/graphics/EffectImages3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Asks for the images of the effects of one view on the headless platform, whose device counts the images that it holds.
class KeptImages3DTest : public ::testing::Test {
  protected:
    // The images of an effect in a frame of the view, which the frame starts.
    [[nodiscard]] EffectImages3D start(std::string_view effect = "glow", bool continues = true) {
        kept.startFrame();
        return ask(effect, 0, continues);
    }

    [[nodiscard]] EffectImages3D ask(std::string_view effect, std::size_t place = 0, bool continues = true) {
        return {fixture.engine().getGraphics(), kept, {.name = effect, .place = place, .continues = continues}};
    }

    test::EngineFixture fixture;
    KeptImages3D kept;
};

// An image tells whether it holds the frame before of the view, which a cut, a frame without the effect and another shape take from it.
TEST_F(KeptImages3DTest, TellsWhetherAnImageHoldsTheFrameBefore) {
    const EffectImages3D::Shape shape{.width = 8, .height = 4};
    const EffectImages3D::Image first = start().get("half", shape);
    EXPECT_TRUE(first.image.isValid());
    EXPECT_FALSE(first.filled);

    const EffectImages3D::Image second = start().get("half", shape);
    EXPECT_EQ(second.image, first.image);
    EXPECT_TRUE(second.filled);
    EXPECT_FALSE(start("glow", false).get("half", shape).filled) << "The camera cut.";

    kept.startFrame();
    EXPECT_FALSE(start().get("half", shape).filled) << "The effect left a frame out.";
    const EffectImages3D::Image wider = start().get("half", {.width = 16, .height = 4});
    EXPECT_NE(wider.image, first.image);
    EXPECT_FALSE(wider.filled);
}

// Two images take turns from frame to frame and stay in place inside one, and each effect, each place among the effects of one name and each name has images of its own.
TEST_F(KeptImages3DTest, TakesTurnsOnceInAFrameForEachEffect) {
    const EffectImages3D::Shape shape{.width = 8, .height = 4};
    const EffectImages3D::Turns first = start().getTurns("history", shape);
    EXPECT_NE(first.current, first.previous);
    EXPECT_FALSE(first.filled);

    const EffectImages3D images = start();
    const EffectImages3D::Turns second = images.getTurns("history", shape);
    EXPECT_EQ(second.previous, first.current);
    EXPECT_EQ(second.current, first.previous);
    EXPECT_TRUE(second.filled);
    EXPECT_EQ(images.getTurns("history", shape).current, second.current);

    EXPECT_NE(images.getTurns("other", shape).current, second.current);
    EXPECT_NE(ask("glow", 1).getTurns("history", shape).current, second.current);
    EXPECT_NE(ask("haze").getTurns("history", shape).current, second.current);
}

// An effect that shows the image of the frame before again keeps it in place, and a turn after that reads it.
TEST_F(KeptImages3DTest, HoldsTheLastImageUntilTheNextTurn) {
    const EffectImages3D::Shape shape{.width = 8, .height = 4};
    EXPECT_FALSE(start().getLast("history", shape).filled);
    const EffectImages3D::Turns drawn = ask("glow").getTurns("history", shape);
    for (int frame = 0; frame < 3; ++frame) {
        const EffectImages3D::Image last = start().getLast("history", shape);
        EXPECT_TRUE(last.filled);
        EXPECT_EQ(last.image, drawn.current);
    }

    const EffectImages3D images = start();
    EXPECT_EQ(images.getLast("history", shape).image, drawn.current);
    const EffectImages3D::Turns next = images.getTurns("history", shape);
    EXPECT_EQ(next.previous, drawn.current);
    EXPECT_TRUE(next.filled);
    EXPECT_FALSE(start("glow", false).getLast("history", shape).filled) << "The camera cut.";
}

// A frame that held the last image tells nothing about the frames after it, so a cut or a gap after that frame leaves no history to read.
TEST_F(KeptImages3DTest, ForgetsAHeldImageAfterACutOrAGap) {
    const EffectImages3D::Shape shape{.width = 8, .height = 4};
    for (const bool cuts : {true, false}) {
        SCOPED_TRACE(cuts ? "A cut" : "A gap");
        static_cast<void>(start().getTurns("history", shape));
        ASSERT_TRUE(start().getLast("history", shape).filled);
        for (int frame = 0; frame < 10 && !cuts; ++frame) {
            kept.startFrame();
        }

        EXPECT_FALSE(start("glow", !cuts).getTurns("history", shape).filled);
    }
}

// One name means one image in a frame, so a request that would make it again in every frame fails with a sentence that names it, and the next frame may change its shape.
TEST_F(KeptImages3DTest, RefusesOneNameInTwoShapesInOneFrame) {
    const EffectImages3D::Shape shape{.width = 8, .height = 4};
    const EffectImages3D images = start();
    static_cast<void>(images.get("half", shape));
    EXPECT_THROW(static_cast<void>(images.getTurns("half", shape)), std::invalid_argument);
    try {
        static_cast<void>(images.get("half", {.width = 4, .height = 4}));
        ADD_FAILURE() << "The second shape was taken.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("asks for its image \"half\" twice in one frame"), std::string::npos) << error.what();
    }

    EXPECT_TRUE(start().get("half", {.width = 4, .height = 4}).image.isValid());
}

// An image that no effect asks for leaves after the frames that a view keeps it, however long the view did not draw, and a repeated frame allocates nothing.
TEST_F(KeptImages3DTest, LetsGoOfWhatNoEffectAsksFor) {
    const EffectImages3D::Shape shape{.width = 8, .height = 4};
    static_cast<void>(start().getTurns("a history with a name longer than a short string", shape));
    static_cast<void>(ask("haze").get("half", shape));
    ASSERT_EQ(kept.getEntries().size(), 2U);

    std::size_t allocations = 0;
    for (std::uint64_t frame = 0; frame < EffectImages3D::kKeptFrames; ++frame) {
        const test::AllocationTracker tracker;
        static_cast<void>(start().getTurns("a history with a name longer than a short string", shape));
        allocations += tracker.getAllocations();
    }

    EXPECT_EQ(allocations, 0U);
    EXPECT_EQ(kept.getEntries().size(), 2U);
    kept.startFrame();
    ASSERT_EQ(kept.getEntries().size(), 1U);
    EXPECT_EQ(kept.getEntries().front().effect, "glow");
}

} // namespace haylen::graphics3d
