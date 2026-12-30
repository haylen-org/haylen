#include <gtest/gtest.h>

#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/AccessibilityElements.hpp"
#import "runtime/apple/HaylenAccessibilityElement.h"
#include "support/EngineFixture.hpp"

namespace haylen::platform::apple {

// The elements that AppKit reads, whose actions reach the engine that the fixture plays.
class HaylenAccessibilityElementTest : public ::testing::Test {
  protected:
    [[nodiscard]] static HaylenAccessibilityElement* make(const AccessibilityElement& element) {
        id parent = [NSView new];
        HaylenAccessibilityElement* made = [[HaylenAccessibilityElement alloc] initWithIdentifier:element.id view:parent];
        [made update:{.element = element}];
        return made;
    }

    // What the screen reader asked of the elements since the last call.
    [[nodiscard]] std::vector<Accessibility::Request> takeRequests() {
        std::vector<Accessibility::Request> requests;
        fixture.engine().getAccessibility().takeRequests(requests);
        return requests;
    }

    test::EngineFixture fixture;
};

// VoiceOver focuses the element that its cursor reaches, so a text of a list comes into view with it and the list goes on, while a control takes the focus of the UI and a text outside every area takes nothing.
TEST_F(HaylenAccessibilityElementTest, BringsTheTextThatVoiceOverReachesIntoView) {
    using Role = AccessibilityElement::Role;
    HaylenAccessibilityElement* text = make({.id = 7, .role = Role::Text, .label = "Row 12", .actions = AccessibilityElement::ScrollIntoView});
    EXPECT_TRUE([text isAccessibilitySelectorAllowed:@selector(setAccessibilityFocused:)]);
    text.accessibilityFocused = YES;
    text.accessibilityFocused = NO;
    std::vector<Accessibility::Request> requests = takeRequests();
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0].element, 7U);
    EXPECT_EQ(requests[0].action, AccessibilityElement::ScrollIntoView);
    EXPECT_FALSE(text.accessibilityFocused);

    HaylenAccessibilityElement* button = make({.id = 8, .role = Role::Button, .label = "Play", .actions = static_cast<std::uint16_t>(AccessibilityElement::Focus | AccessibilityElement::ScrollIntoView)});
    button.accessibilityFocused = YES;
    requests = takeRequests();
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0].action, AccessibilityElement::Focus);

    HaylenAccessibilityElement* title = make({.id = 9, .role = Role::Heading, .label = "Songs"});
    EXPECT_FALSE([title isAccessibilitySelectorAllowed:@selector(setAccessibilityFocused:)]);
    title.accessibilityFocused = YES;
    EXPECT_TRUE(takeRequests().empty());
}

// The bar of a list scrolls it by pages both ways and says which items show, in the words of the app.
TEST_F(HaylenAccessibilityElementTest, PagesAListByItsBarAndSaysWhichItemsShow) {
    const auto pages = static_cast<std::uint16_t>(AccessibilityElement::ScrollForward | AccessibilityElement::ScrollBackward);
    AccessibilityElement songs{.id = 3, .role = AccessibilityElement::Role::ScrollArea, .label = "Songs", .actions = pages, .itemCount = 200, .itemsShown = "11 to 20 of 200", .scrollPosition = 0.5F, .scrollShown = 0.05F};
    HaylenAccessibilityElement* list = make(songs);
    id bar = list.accessibilityVerticalScrollBar;
    ASSERT_NE(bar, nil);
    EXPECT_STREQ([bar accessibilityValueDescription].UTF8String, "11 to 20 of 200");
    EXPECT_TRUE([bar accessibilityPerformIncrement]);
    EXPECT_TRUE([bar accessibilityPerformDecrement]);
    const std::vector<Accessibility::Request> requests = takeRequests();
    ASSERT_EQ(requests.size(), 2U);
    EXPECT_EQ(requests[0].action, AccessibilityElement::ScrollForward);
    EXPECT_EQ(requests[1].action, AccessibilityElement::ScrollBackward);

    songs.itemsShown = "21 to 30 of 200";
    [list update:{.element = songs}];
    EXPECT_STREQ([bar accessibilityValueDescription].UTF8String, "21 to 30 of 200");
}

} // namespace haylen::platform::apple
