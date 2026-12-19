#include <gtest/gtest.h>

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/platform/Event.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// Keeps the focused text field of the UI above the on-screen keyboard of the platform.
class TextSessionTest : public ::testing::Test {
  protected:
    void moveKeyboard(float top) {
        ui.getEngine().handleEvent({.type = platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, top, 1920.0F, 1080.0F - top}});
    }

    test::UiFixture ui;
};

// The platform reports every step of the animation of the keyboard, and the field rides on each one in the next frame instead of gliding after it.
TEST_F(TextSessionTest, FollowsEachStepOfTheKeyboard) {
    auto gui = ui.mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 900}, {"kind": "textField", "id": "name", "width": 400}]})");
    ui.click(ui.getBounds(*gui, "name").getCenter());
    ui.frames(2);

    for (const float top : {900.0F, 800.0F, 700.0F, 600.0F}) {
        moveKeyboard(top);
        ui.frames(1);
        const float bottom = ui.getBounds(*gui, "name").getBottom();
        EXPECT_NEAR(bottom, top - 16.0F, 1.0F) << "The field lags behind a keyboard whose top lies at " << top << ".";
    }
}

} // namespace haylen::ui
