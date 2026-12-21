#include <gtest/gtest.h>

#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "haylen/core/EventBus.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "support/EngineFixture.hpp"
#include "support/EventLog.hpp"

namespace haylen::platform {

TEST(AccessibilityTest, PublishesEveryChangeOfTheSettingsOnce) {
    test::EngineFixture fixture;
    std::vector<std::string> log;
    std::optional<test::EventLog> events(std::in_place, fixture.engine(), log, std::initializer_list<std::string_view>{"accessibilitySettingsChanged"});
    Accessibility& accessibility = fixture.engine().getAccessibility();
    EXPECT_EQ(accessibility.getSettings(), AccessibilitySettings{});

    // Platform services report from their own threads, and the engine hears the last report at its next frame.
    // clang-format off
    std::thread([&fixture] {
        fixture.device().setAccessibilitySettings({.textScale = 1.5F});
        fixture.device().setAccessibilitySettings({.textScale = 1.25F, .reducedMotion = true});
    }).join();
    // clang-format on
    EXPECT_EQ(accessibility.getSettings(), AccessibilitySettings{});
    fixture.frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{R"(accessibilitySettingsChanged {"highContrast":false,"reducedMotion":true,"reducedTransparency":false,"screenReader":false,"textScale":1.25})"}));
    EXPECT_EQ(accessibility.getSettings(), (AccessibilitySettings{.textScale = 1.25F, .reducedMotion = true}));

    // A new app starts with what the platform reported last, without an event.
    fixture.device().setAccessibilitySettings({.highContrast = true, .reducedTransparency = true, .screenReader = true});
    events.reset();
    fixture.restart();
    std::vector<std::string> restarted;
    const test::EventLog restartedEvents(fixture.engine(), restarted, {"accessibilitySettingsChanged"});
    fixture.frames(1);
    EXPECT_TRUE(restarted.empty());
    EXPECT_TRUE(fixture.engine().getAccessibility().getSettings().screenReader);
}

// After the first tree the screen reader receives only the elements that changed and the ids of those that went away, and it still holds the tree that the UI published: a label that changed, an element that went away and a window that moved with its children.
TEST(AccessibilityTest, KeepsTheTreeOfTheScreenReaderFromTheChangesAlone) {
    test::EngineFixture fixture;
    Accessibility& accessibility = fixture.engine().getAccessibility();
    std::vector<AccessibilityElement> tree{
        {.id = 1, .bounds = {0.0F, 0.0F, 200.0F, 100.0F}, .box = {0.0F, 0.0F, 200.0F, 100.0F}, .label = "Window"},
        {.id = 2, .parent = 1, .bounds = {10.0F, 10.0F, 80.0F, 20.0F}, .box = {10.0F, 10.0F, 80.0F, 20.0F}, .role = AccessibilityElement::Role::Button, .label = "Play"},
        {.id = 3, .parent = 1, .bounds = {10.0F, 40.0F, 80.0F, 20.0F}, .box = {10.0F, 40.0F, 80.0F, 20.0F}, .role = AccessibilityElement::Role::Button, .label = "Quit"},
    };
    accessibility.publish(tree, 2);

    tree[1].label = "Pause";
    tree.pop_back();
    accessibility.publish(tree, 2);
    ASSERT_FALSE(fixture.device().getAccessibilityTrees().empty());
    EXPECT_EQ(fixture.device().getAccessibilityTrees().back().elements, tree);

    for (AccessibilityElement& element : tree) {
        element.bounds = element.bounds.translated({30.0F, 5.0F});
        element.box = element.box.translated({30.0F, 5.0F});
    }

    accessibility.publish(tree, 2);
    EXPECT_EQ(fixture.device().getAccessibilityTrees().back().elements, tree);
    EXPECT_EQ(fixture.device().getAccessibilityTrees().back().focused, 2U);
}

// An area that scrolls hands the screen reader its offset, and the elements of its content keep their boxes in it, so a scroll updates the area alone while the screen reader cuts the content to what the area shows.
TEST(AccessibilityTest, ScrollsTheContentOfAnAreaByItsOffsetAlone) {
    test::EngineFixture fixture;
    Accessibility& accessibility = fixture.engine().getAccessibility();
    std::vector<AccessibilityElement> tree{
        {.id = 1, .bounds = {0.0F, 0.0F, 200.0F, 100.0F}, .box = {0.0F, 0.0F, 200.0F, 100.0F}, .role = AccessibilityElement::Role::ScrollArea, .label = "List", .states = AccessibilityElement::ClipsChildren},
        {.id = 2, .parent = 1, .bounds = {0.0F, 0.0F, 200.0F, 60.0F}, .box = {0.0F, 0.0F, 200.0F, 60.0F}, .role = AccessibilityElement::Role::Button, .label = "First"},
        {.id = 3, .parent = 1, .bounds = {0.0F, 60.0F, 200.0F, 40.0F}, .box = {0.0F, 60.0F, 200.0F, 60.0F}, .role = AccessibilityElement::Role::Button, .label = "Second"},
    };
    accessibility.publish(tree, 0);

    // The content moves 30 pixels up, which the offset of the area carries.
    tree[0].offset = {0.0F, 30.0F};
    tree[1].bounds = {0.0F, 0.0F, 200.0F, 30.0F};
    tree[1].box = {0.0F, -30.0F, 200.0F, 60.0F};
    tree[2].bounds = {0.0F, 30.0F, 200.0F, 60.0F};
    tree[2].box = {0.0F, 30.0F, 200.0F, 60.0F};
    accessibility.publish(tree, 0);
    ASSERT_GE(fixture.device().getAccessibilityTrees().size(), 2U);
    EXPECT_EQ(fixture.device().getAccessibilityTrees().back().elements, tree);
}

TEST(AccessibilityTest, WritesElementsAsTheJsonOfTheScreenReadersOfAndroidAndTheWeb) {
    const AccessibilityElement element{.id = 4294967295U, .parent = 7, .bounds = {10.0F, 20.5F, 30.0F, 40.0F}, .role = AccessibilityElement::Role::Switch, .label = "Music", .value = "", .hint = "Plays the songs", .states = AccessibilityElement::Checked, .actions = AccessibilityElement::Focus | AccessibilityElement::Activate};
    EXPECT_EQ(element.toJson().dump(), R"({"actions":3,"bounds":[10.0,20.5,30.0,40.0],"hint":"Plays the songs","id":4294967295,"label":"Music","parent":7,"role":"switch","states":2,"value":""})");
    EXPECT_EQ(core::EnumNames<AccessibilityElement::Role>::fromName("radioButton"), AccessibilityElement::Role::RadioButton);
    EXPECT_FALSE(core::EnumNames<AccessibilityElement::Role>::fromName("robot").has_value());
}

} // namespace haylen::platform
