#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/AccessibilityElements.hpp"
#include "platform/AccessibilityService.hpp"
#include "support/AllocationTracker.hpp"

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
        [this](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
            shownElements = elements;
            ++shows;
            shownFocus = changes.focused;
            lastChanged.assign(changes.changed.begin(), changes.changed.end());
        },
        [this](std::string_view text, bool interrupt) { spoken.push_back({.text = std::string(text), .interrupt = interrupt}); }
    };
    // clang-format on
    AccessibilityClient reader{service.getObject()};
    std::shared_ptr<const AccessibilityElements> shownElements;
    std::uint64_t shownFocus = 0;
    std::size_t shows = 0;
    std::vector<std::uint64_t> lastChanged;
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

    // The elements in the order that a reader moves through them, each with its bounds on the screen.
    [[nodiscard]] std::vector<AccessibilityElement> getShown() const {
        std::vector<AccessibilityElement> shown;
        if (shownElements != nullptr) {
            addShown(0, shown);
        }

        return shown;
    }

    void addShown(std::uint64_t parent, std::vector<AccessibilityElement>& shown) const {
        for (const std::uint64_t id : shownElements->getChildren(parent)) {
            AccessibilityElement element = shownElements->find(id).value().element;
            element.bounds = shownElements->getScreenBounds(id).value();
            shown.push_back(element);
            addShown(id, shown);
        }
    }

    [[nodiscard]] std::vector<std::string> getLabels() const {
        std::vector<std::string> labels;
        for (const AccessibilityElement& element : getShown()) {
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

    const std::vector<AccessibilityElement> shown = getShown();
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
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu"}));
}

// An update that the check refuses leaves every element as it was and tells the host nothing, so the elements and the host still agree.
TEST_F(AccessibilityServiceTest, AnUpdateThatIsRefusedChangesNeitherTheElementsNorWhatTheHostWasTold) {
    const std::vector<AccessibilityClient::Element> tree{
        {.id = 1, .bounds = {0.0F, 0.0F, 100.0F, 100.0F}, .label = "Menu"},
        {.id = 2, .parent = 1, .label = "Play"},
        {.id = 3, .parent = 2, .label = "Level"},
    };
    update(tree, {}, true, 2);
    ASSERT_EQ(shows, 1U);

    // The update renames the menu and removes the branch of the button, while it keeps an element under that branch.
    const std::vector<AccessibilityClient::Element> underRemoved{{.id = 1, .bounds = {0.0F, 0.0F, 100.0F, 100.0F}, .label = "Paused"}, {.id = 4, .parent = 3, .label = "Lost"}};
    const std::vector<std::uint64_t> removed{2};
    EXPECT_THROW(update(underRemoved, removed, false), core::ContractError);

    // The update puts the menu under its own child, which leads nowhere.
    const std::vector<AccessibilityClient::Element> circle{{.id = 1, .parent = 3, .label = "Paused"}};
    EXPECT_THROW(update(circle, {}, false), core::ContractError);

    EXPECT_EQ(shows, 1U);
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu", "Play", "Level"}));
    EXPECT_EQ(shownElements->getFocused(), 2U);
}

// A window that moves changes only itself, and its children follow it on the screen through their bounds in its content.
TEST_F(AccessibilityServiceTest, AWindowThatMovesChangesOnlyItself) {
    const std::vector<AccessibilityClient::Element> tree{
        {.id = 1, .bounds = {10.0F, 10.0F, 200.0F, 100.0F}, .role = AccessibilityClient::Role::Dialog, .label = "Settings"},
        {.id = 2, .parent = 1, .bounds = {20.0F, 30.0F, 80.0F, 20.0F}, .role = AccessibilityClient::Role::Button, .label = "Close"},
    };
    update(tree, {}, true);

    const std::vector<AccessibilityClient::Element> moved{{.id = 1, .bounds = {60.0F, 40.0F, 200.0F, 100.0F}, .role = AccessibilityClient::Role::Dialog, .label = "Settings"}};
    update(moved, {}, false);
    EXPECT_EQ(lastChanged, std::vector<std::uint64_t>{1});
    ASSERT_NE(shownElements, nullptr);
    EXPECT_EQ(shownElements->getScreenBounds(2), (math::Rect{80.0F, 70.0F, 80.0F, 20.0F}));
    EXPECT_EQ(shownElements->findAt({100.0F, 80.0F}), 2U);
}

// The elements take an update that only moves them into the room they already hold.
TEST_F(AccessibilityServiceTest, AnUpdateThatOnlyMovesElementsAllocatesNothing) {
    AccessibilityElements elements;
    std::vector<AccessibilityClient::Element> tree{
        {.id = 1, .bounds = {0.0F, 0.0F, 200.0F, 100.0F}, .label = "A window with a label longer than any short string"},
        {.id = 2, .parent = 1, .bounds = {10.0F, 10.0F, 80.0F, 20.0F}, .role = AccessibilityClient::Role::Button, .label = "A button with a label longer than any short string"},
    };
    std::vector<HaylenPlatformAccessibilityElement> values;
    for (const AccessibilityClient::Element& element : tree) {
        values.push_back(AccessibilityClient::Element::toC(element));
    }

    static_cast<void>(elements.apply({.elements = values, .replaces = true}));
    for (AccessibilityClient::Element& element : tree) {
        element.bounds = element.bounds.translated({30.0F, 5.0F});
    }

    for (std::size_t index = 0; index < tree.size(); ++index) {
        values[index] = AccessibilityClient::Element::toC(tree[index]);
    }

    static_cast<void>(elements.apply({.elements = values}));
    const test::AllocationTracker tracker;
    const AccessibilityElements::Changes changes = elements.apply({.elements = values});
    EXPECT_EQ(tracker.getAllocations(), 0U);
    EXPECT_EQ(changes.changed.size(), 2U);
    EXPECT_FALSE(changes.structureChanged);
}

// The changes that Android and the web receive carry any text an app gives its elements, where bytes that are no UTF-8 become replacement characters instead of stopping the changes.
TEST_F(AccessibilityServiceTest, WritesTheChangesOfElementsWhoseTextsAreNotUtf8) {
    const std::vector<AccessibilityClient::Element> tree{{.id = 1, .offset = {0.0F, 12.0F}, .role = AccessibilityClient::Role::Button, .label = "Caf\xE9"}, {.id = 2, .parent = 1, .order = 3, .label = "Play"}};
    update(tree, {}, true, 2);
    ASSERT_NE(shownElements, nullptr);

    const std::vector<std::uint64_t> changed{1, 2};
    const std::vector<std::uint64_t> removed{7};
    const core::Json written = core::Json::parse(shownElements->write({.changed = changed, .removed = removed, .focused = 2}));
    EXPECT_EQ(written.at("focused"), 2);
    EXPECT_EQ(written.at("removed"), core::Json::parse("[7]"));
    EXPECT_EQ(written.at("elements").at(0).at("label"), "Caf\xEF\xBF\xBD");
    EXPECT_EQ(written.at("elements").at(0).at("offset"), core::Json::parse("[0.0, 12.0]"));
    EXPECT_EQ(written.at("elements").at(1).at("parent"), 1);
    EXPECT_EQ(written.at("elements").at(1).at("order"), 3);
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

        const std::vector<AccessibilityElement> shown = getShown();
        ASSERT_EQ(shown.size(), 1U);
        EXPECT_EQ(core::EnumNames<AccessibilityElement::Role>::name(shown[0].role), name);
    }

    EXPECT_TRUE(refused.empty());
    for (const auto& [name, role] : core::EnumNames<AccessibilityElement::Role>::kNames) {
        EXPECT_EQ(core::EnumNames<AccessibilityClient::Role>::name(AccessibilityElements::toContract(role)), name);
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
