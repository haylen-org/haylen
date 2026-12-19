#include <gtest/gtest.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/AccessibilityMirror.hpp"
#include "platform/AccessibilityService.hpp"

namespace haylen::platform {

// The screen reader of every platform takes the tree through `haylen.platform.Accessibility` as updates of the elements that changed, and reads each element in its place on the screen.
class AccessibilityServiceTest : public ::testing::Test {
  protected:
    struct Spoken {
        std::string text;
        bool interrupt = false;
    };

    // clang-format off
    AccessibilityService service{
        [] { return true; },
        [this](std::span<const AccessibilityElement> elements, std::uint64_t focused) { shown.assign(elements.begin(), elements.end()); shownFocus = focused; },
        [this](std::string_view text, bool interrupt) { spoken.push_back({.text = std::string(text), .interrupt = interrupt}); }
    };
    // clang-format on
    AccessibilityClient reader{service.getObject()};
    std::vector<AccessibilityElement> shown;
    std::uint64_t shownFocus = 0;
    std::vector<Spoken> spoken;

    void update(std::span<const AccessibilityClient::Element> elements, std::span<const std::uint64_t> removed, bool replaces, std::uint64_t focused = 0) {
        std::vector<HaylenPlatformAccessibilityElement> values;
        for (const AccessibilityClient::Element& element : elements) {
            values.push_back(AccessibilityClient::Element::toC(element));
        }

        reader.update({.elements = values, .removed = removed, .replaces = replaces, .focused = focused});
    }

    [[nodiscard]] HaylenResult refuse(const AccessibilityClient::Element& element) {
        try {
            update(std::span(&element, 1), {}, false);
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    [[nodiscard]] std::vector<std::string> getLabels() const {
        std::vector<std::string> labels;
        for (const AccessibilityElement& element : shown) {
            labels.push_back(element.label);
        }

        return labels;
    }
};

TEST_F(AccessibilityServiceTest, PlacesEveryElementByTheContentOfItsParent) {
    constexpr std::uint32_t kClips = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::ClipsChildren);
    const std::vector<AccessibilityClient::Element> tree{
        {.id = 3, .parent = 1, .order = 1, .bounds = {0.0F, 150.0F, 100.0F, 40.0F}, .role = AccessibilityClient::Role::Button, .label = "Below"},
        {.id = 1, .bounds = {10.0F, 20.0F, 200.0F, 100.0F}, .offset = {0.0F, 30.0F}, .role = AccessibilityClient::Role::List, .label = "Songs", .states = kClips},
        {.id = 2, .parent = 1, .bounds = {5.0F, 40.0F, 100.0F, 40.0F}, .role = AccessibilityClient::Role::Button, .label = "Shown", .actions = AccessibilityElement::Activate},
    };
    update(tree, {}, true, 2);

    ASSERT_EQ(getLabels(), (std::vector<std::string>{"Songs", "Shown", "Below"}));
    EXPECT_EQ(shownFocus, 2U);
    EXPECT_EQ(shown[0].bounds, (math::Rect{10.0F, 20.0F, 200.0F, 100.0F}));
    EXPECT_EQ(shown[1].bounds, (math::Rect{15.0F, 30.0F, 100.0F, 40.0F}));
    EXPECT_EQ(shown[1].role, AccessibilityElement::Role::Button);
    EXPECT_TRUE(shown[1].can(AccessibilityElement::Activate));

    // An element that the list scrolled out of sight keeps a line without area on the edge of the list, so a reader still moves to it.
    EXPECT_EQ(shown[2].bounds, (math::Rect{10.0F, 120.0F, 100.0F, 0.0F}));
}

TEST_F(AccessibilityServiceTest, AppliesTheElementsThatChangedAndRemovesWholeBranches) {
    const std::vector<AccessibilityClient::Element> tree{
        {.id = 1, .bounds = {0.0F, 0.0F, 100.0F, 100.0F}, .label = "Menu"},
        {.id = 2, .parent = 1, .label = "Play"},
        {.id = 3, .parent = 2, .label = "Level"},
        {.id = 4, .parent = 1, .order = 1, .label = "Quit"},
    };
    update(tree, {}, true);

    const std::vector<AccessibilityClient::Element> changed{{.id = 4, .parent = 1, .label = "Leave"}, {.id = 5, .parent = 1, .order = 2, .label = "Help"}};
    const std::vector<std::uint64_t> removed{2};
    update(changed, removed, false, 4);
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu", "Leave", "Help"}));
    EXPECT_EQ(shownFocus, 4U);

    const std::vector<AccessibilityClient::Element> replaced{{.id = 9, .label = "Paused"}};
    update(replaced, {}, true);
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Paused"}));
}

TEST_F(AccessibilityServiceTest, RefusesAnElementWithoutAnIdARoleOrAPlaceInTheTree) {
    const std::vector<AccessibilityClient::Element> tree{{.id = 1, .label = "Menu"}};
    update(tree, {}, true);

    EXPECT_EQ(refuse({.id = 0, .label = "Lost"}), HAYLEN_RESULT_INVALID);
    update({}, {}, false);
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu"}));

    const auto unknownRole = static_cast<AccessibilityClient::Role>(core::EnumNames<AccessibilityClient::Role>::kNames.size());
    EXPECT_EQ(refuse({.id = 2, .role = unknownRole, .label = "Unknown"}), HAYLEN_RESULT_INVALID);
    update({}, {}, false);
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu"}));

    EXPECT_EQ(refuse({.id = 2, .parent = 7, .label = "Orphan"}), HAYLEN_RESULT_INVALID);
    update({}, {}, false);
    EXPECT_TRUE(shown.empty());
}

TEST_F(AccessibilityServiceTest, RefusesWhatTheScreenReadersOfThePlatformsDoNotTake) {
    EXPECT_EQ(refuse({.id = 1, .states = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::Modal)}), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(refuse({.id = 1, .actions = 1U << static_cast<std::uint32_t>(AccessibilityClient::Action::Dismiss)}), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(refuse({.id = 1, .live = AccessibilityClient::Live::Polite}), HAYLEN_RESULT_UNSUPPORTED);

    const std::vector<std::uint32_t> graphemes{1, 1};
    EXPECT_EQ(refuse({.id = 1, .value = "Hi", .graphemes = graphemes}), HAYLEN_RESULT_UNSUPPORTED);
}

// Every role of the contract that an element of the engine has reaches the screen reader as that role, and every role of the engine goes out as the role of the contract with its name, so a port and the engine never lose one.
TEST_F(AccessibilityServiceTest, TakesEveryRoleOfTheContractThatAnElementHas) {
    std::vector<std::string_view> refused;
    for (const auto& [name, role] : core::EnumNames<AccessibilityClient::Role>::kNames) {
        if (refuse({.id = 1, .role = role, .label = "Item"}) != HAYLEN_RESULT_OK) {
            refused.push_back(name);
            continue;
        }

        ASSERT_EQ(shown.size(), 1U);
        EXPECT_EQ(core::EnumNames<AccessibilityElement::Role>::name(shown[0].role), name);
    }

    EXPECT_TRUE(refused.empty());
    for (const auto& [name, role] : core::EnumNames<AccessibilityElement::Role>::kNames) {
        EXPECT_EQ(core::EnumNames<AccessibilityClient::Role>::name(AccessibilityMirror::toContract(role)), name);
    }
}

TEST_F(AccessibilityServiceTest, SaysAnnouncementsOfALiveRegionThatIsOn) {
    reader.announce("Saved", AccessibilityClient::Live::Polite);
    reader.announce("Hidden", AccessibilityClient::Live::Off);
    reader.announce("Game over", AccessibilityClient::Live::Assertive);

    ASSERT_EQ(spoken.size(), 2U);
    EXPECT_EQ(spoken[0].text, "Saved");
    EXPECT_FALSE(spoken[0].interrupt);
    EXPECT_EQ(spoken[1].text, "Game over");
    EXPECT_TRUE(spoken[1].interrupt);
}

} // namespace haylen::platform
