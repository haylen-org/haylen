#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/EngineFixture.hpp"
#include "support/ImmediateGuiPlugin.hpp"
#include "support/TestApplication.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A plugin brings an immediate GUI of its own through the public headers of the engine alone, over the GUIs of the app, which redraws on change.
class ImmediateGuiTest : public ::testing::Test, public test::UiFixture {
  protected:
    using Element = platform::AccessibilityElement;
    using Plugin = test::ImmediateGuiPlugin;

    ImmediateGuiTest() : UiFixture(makeFixture()) {}

    void SetUp() override {
        getFixture().device().setNativeTextInput(true);
        getFixture().device().setAccessibilityTreeWanted(true);
    }

    // clang-format off
    [[nodiscard]] static std::unique_ptr<test::EngineFixture> makeFixture() {
        auto application = std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) {
            set.add(std::make_unique<Plugin>());
        });
        return std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}, std::move(application));
    }
    // clang-format on

    [[nodiscard]] const Plugin::State& getState() {
        return getEngine().getService<Plugin>().getState();
    }

    void send(const platform::Event& event) {
        getEngine().handleEvent(event);
        frames();
    }

    // Returns the element with the label in the last tree, which throws when there is none, so a test never reads an element that is missing.
    [[nodiscard]] Element getElement(std::string_view label) {
        const auto& trees = getFixture().device().getAccessibilityTrees();
        if (trees.empty()) {
            throw std::runtime_error("The platform received no accessibility tree.");
        }

        const std::vector<Element>& elements = trees.back().elements;
        const auto found = std::ranges::find(elements, label, &Element::label);
        if (found == elements.end()) {
            throw std::runtime_error("The accessibility tree has no element \"" + std::string(label) + "\".");
        }

        return *found;
    }
};

// The GUI takes the press over its button from the GUI of the app under it, clicks once the press lifts there and takes the accept action while its button holds the focus.
TEST_F(ImmediateGuiTest, TakesThePointerAndTheKeysFromTheGuisUnderIt) {
    mount(R"({"kind": "stack", "children": [{"kind": "button", "id": "under", "text": "Under", "width": 1920, "height": 1080, "autofocus": true}]})");
    frames(2);

    click(Plugin::kButton.getCenter());
    frames(2);
    EXPECT_EQ(getState().clicks, 1);
    EXPECT_EQ(std::ranges::count(getEventNames(), std::string("under:click")), 0);
    EXPECT_TRUE(getUi().isUsingPointer());

    key(input::Key::Space);
    EXPECT_EQ(getState().acceptPresses, 1);
    EXPECT_EQ(std::ranges::count(getEventNames(), std::string("under:click")), 0);

    // A press on empty space of the GUI of the app reaches it.
    click({200.0F, 900.0F});
    frames(2);
    EXPECT_EQ(std::ranges::count(getEventNames(), std::string("under:click")), 1);
}

// A press on the field edits it in the native field of the platform, whose edits and submit reach the GUI.
TEST_F(ImmediateGuiTest, EditsItsFieldInTheNativeFieldOfThePlatform) {
    frames(2);
    click(Plugin::kField.getCenter());
    ASSERT_TRUE(getState().editing);
    const platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_FALSE(input.getPublished().empty());
    const platform::TextInput::Field field = input.getPublished().back();
    EXPECT_EQ(field.id, Plugin::kFieldId);
    EXPECT_TRUE(input.isEditing());

    send({.type = platform::Event::Type::TextEdited, .textEdit = {.field = field.id, .revision = field.revision, .text = "Kestrel", .selectionStart = 7, .selectionEnd = 7}});
    EXPECT_EQ(getState().text, "Kestrel");

    send({.type = platform::Event::Type::TextAction, .textEdit = {.field = field.id}, .textAction = platform::TextInput::Action::Submit});
    EXPECT_FALSE(getState().editing);
    EXPECT_FALSE(input.isEditing());
}

// The GUI paints its button and its field in every frame that its glow moves, so an app that redraws on change keeps drawing while it animates and rests once it stops.
TEST_F(ImmediateGuiTest, KeepsDrawingWhileItAnimates) {
    frames(10);
    const int rested = getState().drawnFrames;
    frames(10);
    EXPECT_EQ(getState().drawnFrames, rested);

    click(Plugin::kButton.getCenter());
    EXPECT_GE(getEngine().getService<graphics2d::Graphics2DPlugin>().getRenderer().getStats().sprites, 2U);
    frames(Plugin::kGlowFrames + 10);
    EXPECT_GE(getState().drawnFrames - rested, Plugin::kGlowFrames);
    EXPECT_EQ(getState().glow, 0);

    const int settled = getState().drawnFrames;
    frames(10);
    EXPECT_EQ(getState().drawnFrames, settled);
}

// Screen readers read the button and the field of the GUI under its graft point and press the button by the element of the provider.
TEST_F(ImmediateGuiTest, DescribesItselfToScreenReaders) {
    frames(2);
    const Element group = getElement("Immediate GUI");
    const Element button = getElement("Fire");
    EXPECT_EQ(button.parent, group.id);
    EXPECT_EQ(button.role, Element::Role::Button);
    EXPECT_EQ(getElement("Call sign").role, Element::Role::TextField);

    platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = button.id, .action = Element::Activate});
    frames(2);
    EXPECT_EQ(getState().readerPresses, 1);
}

} // namespace haylen::ui
