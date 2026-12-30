#include <gtest/gtest.h>

#include <algorithm>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class PopupTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr const char* kCombo = R"({"kind": "combo", "id": "mode", "width": 300, "selected": "easy", "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}]})";

    [[nodiscard]] OverlayCollector& getOverlays() {
        return getUi().getFocus().getOverlays();
    }

    [[nodiscard]] bool hasEvent(const std::string& name) const {
        return countEvents(name) > 0;
    }

    [[nodiscard]] math::Rect2D getOpenFrame() {
        const std::span<const OverlayCollector::Entry> open = getOverlays().getEntries();
        if (open.size() != 1) {
            throw std::runtime_error("The UI does not show exactly one overlay.");
        }

        return open.front().frame;
    }

    [[nodiscard]] float getRowHeight() {
        return std::max(getMetric(Theme::Metric::ListRowHeight) * 0.75F, getMetric(Theme::Metric::ControlHeight));
    }

    // The opacity the last frame drew a text with, or -1 when it drew no such text.
    [[nodiscard]] float getTextAlpha(std::string_view content) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        for (const DrawListPlayer::DrawnText& text : drawn.texts) {
            if (text.content == content) {
                return text.style.color.a;
            }
        }

        return -1.0F;
    }
};

// A press outside an open list closes it and presses nothing under it, so the next press reaches the control.
TEST_F(PopupTest, ClosesWithAPressOutsideThatPressesNothingUnderIt) {
    auto gui = mount(std::string(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "play", "text": "Play"}, )") + kCombo + "]}");
    frames(2);
    click(*gui, "mode");
    frames(2);
    ASSERT_EQ(getOverlays().getEntries().size(), 1U);

    clearEvents();
    click(*gui, "play");
    frames(2);
    EXPECT_TRUE(getOverlays().isEmpty());
    EXPECT_FALSE(hasEvent("play:click"));

    click(*gui, "play");
    EXPECT_TRUE(hasEvent("play:click"));
}

// The focus goes to a row of the open list, cancel closes the overlay on top, and the focus goes back to the control that opened it.
TEST_F(PopupTest, ClosesWithCancelAndGivesTheFocusBack) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "combo", "id": "mode", "width": 300, "autofocus": true, "selected": "easy", "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}]}]})");
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "mode"));
    const TargetId control = getUi().getFocus().getFocusedTarget();
    key(input::Key::Enter);
    frames(2);
    ASSERT_EQ(getOverlays().getEntries().size(), 1U);
    EXPECT_NE(getUi().getFocus().getFocusedTarget(), control);
    EXPECT_TRUE(getEngine().isBackCaptured());

    key(input::Key::Escape);
    frames(2);
    EXPECT_TRUE(getOverlays().isEmpty());
    EXPECT_EQ(getUi().getFocus().getFocusedTarget(), control);
    EXPECT_TRUE(isFocused(*gui, "mode"));
    EXPECT_FALSE(getEngine().isBackCaptured());
}

// The shadow of an open menu shows past its frame, where the pane of the menu takes no pointer.
TEST_F(PopupTest, TakesNoPointerInItsShadow) {
    auto gui = mount(R"({"kind": "menuButton", "id": "file", "text": "File", "items": [{"id": "new", "text": "New"}, {"id": "open", "text": "Open"}]})");
    frames(2);
    click(*gui, "file");
    frames(getTransitionFrames());
    const math::Rect2D frame = getOpenFrame();
    const Backend& backend = getUi().getBackend();
    const float size = getMetric(Theme::Metric::ShadowSize);
    EXPECT_TRUE(hasClip(getUi(), frame.expanded(size * 1.5F).translated({0.0F, getMetric(Theme::Metric::ShadowOffset)}), 0.01F));
    EXPECT_NE(backend.findPointerPane(frame.getCenter()), backend.findPointerPane({frame.getCenter().x, frame.getBottom() + 2.0F}));
}

// The rows of a menu are touch targets at least as tall as a button.
TEST_F(PopupTest, KeepsTheRowsOfAMenuAsTallAsAButton) {
    auto gui = mount(R"({"kind": "menuButton", "id": "file", "text": "File", "items": [{"id": "new", "text": "New"}, {"id": "open", "text": "Open"}, {"id": "save", "text": "Save"}]})");
    frames(2);
    click(*gui, "file");
    frames(2);
    EXPECT_FLOAT_EQ(getOpenFrame().height, getMetric(Theme::Metric::MenuPadding) * 2.0F + getRowHeight() * 3.0F);
    EXPECT_GE(getRowHeight(), getMetric(Theme::Metric::ControlHeight));
}

// A list under a control low on the screen opens above it while the on-screen keyboard covers the room below.
TEST_F(PopupTest, OpensAboveTheKeyboard) {
    auto gui = mount(std::string(R"({"kind": "column", "padding": 0, "gap": 0, "children": [{"kind": "spacer", "height": 480}, )") + kCombo + "]}");
    frames(2);
    getEngine().handleEvent({.type = platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 540.0F, 1920.0F, 540.0F}});
    frames(2);
    const math::Rect2D anchor = getBounds(*gui, "mode");
    click(anchor.getCenter());
    frames(2);
    const math::Rect2D frame = getOpenFrame();
    EXPECT_LE(frame.getBottom(), anchor.y);
    EXPECT_LE(frame.getBottom(), 540.0F);
}

// A menu grows and fades in from the closed look of its part `popup` as it opens, and draws on without input while it fades out as it closes, so a press on the control under it reaches the control.
TEST_F(PopupTest, FadesAMenuInAndOutThroughItsPart) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "gap": 0, "children": [{"kind": "menuButton", "id": "file", "text": "File", "items": [{"id": "new", "text": "New"}, {"id": "open", "text": "Open"}]}, {"kind": "button", "id": "play", "text": "Play"}]})");
    frames(2);
    click(*gui, "file");
    frames(3);
    const float opening = getTextAlpha("Open");
    EXPECT_GT(opening, 0.0F);
    EXPECT_LT(opening, 1.0F);

    frames(getTransitionFrames());
    EXPECT_FLOAT_EQ(getTextAlpha("Open"), 1.0F);
    ASSERT_TRUE(getOpenFrame().intersects(getBounds(*gui, "play")));

    key(input::Key::Escape);
    frames(2);
    ASSERT_TRUE(getOverlays().isEmpty());
    const float closing = getTextAlpha("Open");
    EXPECT_GT(closing, 0.0F);
    EXPECT_LT(closing, 1.0F);

    clearEvents();
    click(*gui, "play");
    EXPECT_TRUE(hasEvent("play:click"));

    frames(getTransitionFrames());
    EXPECT_LT(getTextAlpha("Open"), 0.0F);
}

// A menu that opens for the second time, and the tooltip of a control that shows again, allocate nothing.
TEST_F(PopupTest, OpensAMenuAndATooltipAgainWithoutAllocating) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "gap": 40, "children": [{"kind": "menuButton", "id": "file", "text": "File", "items": [{"id": "new", "text": "New"}, {"id": "open", "text": "Open"}]}, {"kind": "label", "id": "hint", "text": "Hint", "tooltip": "Shows a hint."}]})");
    stopRecording();
    frames(2);
    const math::Rect2D file = getBounds(*gui, "file");
    const math::Rect2D hint = getBounds(*gui, "hint");
    const math::Vec2 away{1800.0F, 1000.0F};
    // clang-format off
    const auto openMenu = [&] {
        click(file.getCenter());
        frames(2);
        click(away);
        frames(2);
    };
    const auto showTooltip = [&] {
        pointer(platform::Event::Type::MouseMove, hint.getCenter());
        frames(60);
        pointer(platform::Event::Type::MouseMove, away);
        frames(2);
    };
    // clang-format on

    openMenu();
    showTooltip();

    const test::AllocationTracker tracker;
    openMenu();
    showTooltip();
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::ui
