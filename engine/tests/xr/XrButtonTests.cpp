#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/Owners.hpp"
#include "support/TestXrRuntime.hpp"
#include "support/UiFixture.hpp"

namespace haylen::xr {

// The button that enters XR, over a runtime that a test drives.
class XrButtonTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr const char* kButton = R"({"kind": "xrButton", "id": "enter", "width": 200, "height": 48})";

    // The engine asks a runtime until the runtime leaves or the engine stops, and the runtime of the test ends before the engine, so it leaves first.
    void TearDown() override {
        if (added) {
            getEngine().getClient<RuntimesClient>().remove(*added);
        }
    }

    void connect() {
        added = getEngine().getClient<RuntimesClient>().add(runtime.getClient(), test::Owners::make(getEngine()));
    }

    [[nodiscard]] bool isDrawn(std::string_view text) {
        const std::vector<ui::DrawListPlayer::DrawnText> texts = inspect(getUi()).texts;
        return std::ranges::any_of(texts, [text](const ui::DrawListPlayer::DrawnText& drawn) { return drawn.content == text; });
    }

    [[nodiscard]] bool isOpen() {
        return !getEngine().getService<Xr>().getSessions().empty();
    }

    test::TestXrRuntime runtime;
    std::optional<HaylenHandle> added;
};

// A press asks for the session in the call that handles it, the label then says how to leave, and a press asks the runtime to end the session.
TEST_F(XrButtonTest, EntersAndLeavesXr) {
    connect();
    runtime.grant(Session::Mode::ImmersiveVr);
    const auto gui = mount(kButton);
    frames(3);
    EXPECT_TRUE(isDrawn("Enter VR"));
    EXPECT_TRUE(getComponent(*gui, "enter").isEnabled());

    click(*gui, "enter");
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Focused);
    frames(2);
    EXPECT_TRUE(isOpen());
    EXPECT_TRUE(isDrawn("Exit VR"));
    EXPECT_EQ(getLastEvent().name, "enter");
    EXPECT_EQ(getLastEvent().id, "enter");

    click(*gui, "enter");
    ASSERT_TRUE(runtime.closed);
    runtime.getSession()->report(Session::State::Ended);
    frames(2);
    EXPECT_FALSE(isOpen());
    EXPECT_TRUE(isDrawn("Enter VR"));
    EXPECT_EQ(getLastEvent().name, "exit");
}

// The label follows a session that the app opened and closed by itself, and the app names every text of the button.
TEST_F(XrButtonTest, FollowsTheSessionsOfTheApp) {
    connect();
    runtime.grant(Session::Mode::ImmersiveAr);
    const auto gui = mount(R"({"kind": "xrButton", "id": "enter", "mode": "immersiveAr", "text": "Look around", "exitText": "Back to the room", "width": 300, "height": 48})");
    frames(3);
    EXPECT_TRUE(isDrawn("Look around"));

    getEngine().getService<Xr>().requestSession({.mode = Session::Mode::ImmersiveAr}, {}, [](const Xr::Opening&) {});
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Focused);
    frames(2);
    EXPECT_TRUE(isDrawn("Back to the room"));
    EXPECT_EQ(getLastEvent().name, "enter");

    runtime.getSession()->report(Session::State::Ended);
    frames(2);
    EXPECT_TRUE(isDrawn("Look around"));
    EXPECT_EQ(getLastEvent().name, "exit");
}

// Without a runtime that runs the mode the button says so and turns off, and it asks again when it shows again.
TEST_F(XrButtonTest, TurnsOffWhereNoRuntimeRunsItsMode) {
    const auto gui = mount(kButton);
    frames(3);
    EXPECT_TRUE(isDrawn("VR is not available"));
    EXPECT_FALSE(getComponent(*gui, "enter").isEnabled());
    click(*gui, "enter");
    EXPECT_FALSE(isOpen());

    connect();
    runtime.grant(Session::Mode::ImmersiveVr);
    gui->set("enter", {{"visible", false}});
    frames(2);
    gui->set("enter", {{"visible", true}});
    frames(3);
    EXPECT_TRUE(isDrawn("Enter VR"));
    EXPECT_TRUE(getComponent(*gui, "enter").isEnabled());
}

// A session that the runtime does not open reaches the app as an event with the reason, and the button takes the next press.
TEST_F(XrButtonTest, TellsWhyASessionDidNotOpen) {
    connect();
    runtime.grant(Session::Mode::ImmersiveVr);
    runtime.failOpening("The headset sleeps.");
    const auto gui = mount(kButton);
    frames(3);
    click(*gui, "enter");
    frames(2);
    const test::RecordedEvent& failed = findLastEvent("fail");
    EXPECT_EQ(failed.value.at("code"), "failed");
    EXPECT_NE(failed.value.at("message").get<std::string>().find("The headset sleeps."), std::string::npos);
    EXPECT_FALSE(isOpen());
    EXPECT_TRUE(isDrawn("Enter VR"));
    EXPECT_TRUE(getComponent(*gui, "enter").isEnabled());
}

} // namespace haylen::xr
