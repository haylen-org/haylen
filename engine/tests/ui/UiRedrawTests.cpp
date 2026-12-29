#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/ProfileSample.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "runtime/Player.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// An app that redraws on change draws the frames in which its UI moves or waits for time, and none once it rests.
class UiRedrawTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr std::uint64_t kSettle = core::Engine::kSettleFrames;

    UiRedrawTest() : UiFixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}) {
        frames(10);
    }

    // Runs frames and returns how many of them the device committed.
    [[nodiscard]] std::uint64_t drawn(int count) {
        const gpu::NullDevice& device = getFixture().device().getGpu();
        const std::uint64_t before = device.getCommittedFrames();
        frames(count);
        return device.getCommittedFrames() - before;
    }

    [[nodiscard]] bool isShown(std::string_view text) {
        const DrawListPlayer::Drawn shown = inspect(getUi());
        return std::ranges::any_of(shown.texts, [text](const DrawListPlayer::DrawnText& drawnText) { return drawnText.content == text; });
    }
};

// A device may leave a frame out by the question of the player alone, as the one of Metal does, so the player asks once for each frame, also for the frames in which nothing changed and nothing draws.
TEST_F(UiRedrawTest, AsksTheDeviceOnceForAFrameThatDrawsNothing) {
    const gpu::NullDevice& device = getFixture().device().getGpu();
    const std::uint64_t asked = device.getFrameQuestions();
    const std::uint64_t committed = device.getCommittedFrames();
    for (int frame = 0; frame < 20; ++frame) {
        // The fixture asks the device by itself before the frames that it plays, so the player plays these alone.
        platform::Player::frame(1.0 / 60.0);
    }

    EXPECT_EQ(device.getCommittedFrames(), committed);
    EXPECT_EQ(device.getFrameQuestions() - asked, 20U);
}

TEST_F(UiRedrawTest, GuiAtRestDrawsAndAllocatesNothing) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "text": "Rest"}, {"kind": "button", "id": "press", "text": "Press"}, {"kind": "toggle", "id": "sound", "checked": true}]})");
    frames(10);

    const test::AllocationTracker tracker;
    EXPECT_EQ(drawn(60), 0U);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A frame that draws measures the layout and drawing of its GUIs in the scope "ui" under "render".
TEST_F(UiRedrawTest, FrameThatDrawsMeasuresItsGuisUnderRender) {
    auto gui = mount(R"({"kind": "label", "text": "Measured"})");
    frames(1);
    const std::span<const debug::ProfileSample> scopes = getFixture().engine().getProfiler().getLastFrame();
    const auto ui = std::ranges::find(scopes, std::string_view("ui"), &debug::ProfileSample::name);
    ASSERT_NE(ui, scopes.end());
    ASSERT_GE(ui->parent, 0);
    EXPECT_EQ(scopes[static_cast<std::size_t>(ui->parent)].name, "render");
    EXPECT_EQ(ui->depth, 1);
    EXPECT_GE(ui->calls, 1U);
}

// A GUI that comes or goes changes the screen, whatever code mounted it, and a new GUI draws until it laid out complete.
TEST_F(UiRedrawTest, GuiThatMountsOrUnmountsDraws) {
    auto gui = mount(R"({"kind": "label", "text": "Arrived"})");
    EXPECT_GE(drawn(10), kSettle);
    EXPECT_EQ(drawn(10), 0U);

    ASSERT_TRUE(getUi().unmount(*gui));
    EXPECT_EQ(drawn(10), 1U + kSettle);
}

// The content glides after the wheel, so the frames keep drawing until it rests at its place.
TEST_F(UiRedrawTest, ScrollThatGlidesDrawsUntilItRests) {
    auto gui = mount(R"({"kind": "scroll", "id": "area", "width": 300, "height": 240, "children": [{"kind": "column", "children": [)" + labels(80) + "]}]}");
    frames(10);
    ASSERT_EQ(drawn(10), 0U);

    wheel(getBounds(*gui, "area").getCenter(), -3.0F);
    EXPECT_GT(drawn(120), 1U + kSettle);
    EXPECT_EQ(drawn(60), 0U);
}

// The knob asks for frames of its own, past those that the press alone draws.
TEST_F(UiRedrawTest, ToggleDrawsWhileItsKnobSlides) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "toggle", "id": "sound", "checked": true}]})");
    frames(10);
    click(*gui, "sound");
    EXPECT_GT(drawn(getTransitionFrames()), 1U + kSettle);
    frames(getTransitionFrames());
    EXPECT_EQ(drawn(30), 0U);
}

// A transition of a style asks for every frame until it settles, so an app that redraws on change draws the whole motion and then rests.
TEST_F(UiRedrawTest, StyleTransitionDrawsUntilItSettles) {
    auto gui = mount(R"({"kind": "column", "padding": 200, "children": [{"kind": "button", "id": "play", "text": "Play", "style": {"transition": {"duration": 0.5, "ease": [0, 0, 1, 1]}, "hovered": {"background": "#2E7D32"}}}]})");
    frames(10);
    ASSERT_EQ(drawn(10), 0U);

    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "play").getCenter());
    EXPECT_EQ(drawn(25), 25U);
    frames(30);
    EXPECT_EQ(gui->getMotionCount(), 0U);
    EXPECT_EQ(drawn(30), 0U);
}

// A message draws while it comes in and leaves, rests while it waits for the end of its time, and leaves on time though no frame drew meanwhile.
TEST_F(UiRedrawTest, MessageRestsUntilItsTimeEnds) {
    static_cast<void>(getUi().getNavigation().showMessage({{"text", "Saved"}, {"duration", 2.0}}));
    EXPECT_GT(drawn(60), 0U);
    EXPECT_EQ(drawn(30), 0U);
    EXPECT_TRUE(isShown("Saved"));

    EXPECT_GT(drawn(120), 0U);
    EXPECT_FALSE(isShown("Saved"));
    EXPECT_EQ(drawn(30), 0U);
}

// The caret blinks with the time of the frames, so a field that edits draws only the frames where its caret shows or hides, and the screen rests once it stops and the last blink that it waited for passed.
TEST_F(UiRedrawTest, FieldThatEditsDrawsTheBlinksOfItsCaret) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "textField", "id": "name", "placeholder": "Name"}]})");
    frames(10);
    click(*gui, "name");
    frames(10);
    const std::uint64_t blinking = drawn(240);
    EXPECT_GT(blinking, 0U);
    EXPECT_LT(blinking, 60U);

    key(input::Key::Escape);
    frames(120);
    EXPECT_EQ(drawn(120), 0U);
}

} // namespace haylen::ui
