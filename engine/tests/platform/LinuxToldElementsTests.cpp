#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/platform/AccessibilityClient.hpp"
#include "platform/AccessibilityElements.hpp"
#include "platform/linux/LinuxToldElements.hpp"

namespace haylen::platform {

// A menu of buttons whose changes reach an assistive technology of AT-SPI, which keeps the children of each parent by the children events it hears, as Orca does.
class LinuxToldElementsTest : public ::testing::Test {
  protected:
    using Change = LinuxToldElements::ChildChange;

    AccessibilityElements elements;
    LinuxToldElements told;
    std::vector<Change> heard;
    // The children of each parent as the assistive technology keeps them from the events it heard.
    std::map<std::uint64_t, std::vector<std::uint64_t>> known;

    LinuxToldElementsTest() {
        const std::vector<AccessibilityClient::Element> menu{
            {.id = 1, .bounds = {0.0F, 0.0F, 200.0F, 300.0F}, .role = AccessibilityClient::Role::Menu, .label = "Menu"},
            {.id = 2, .parent = 1, .order = 0, .role = AccessibilityClient::Role::Button, .label = "Play"},
            {.id = 3, .parent = 1, .order = 1, .role = AccessibilityClient::Role::Button, .label = "Options"},
            {.id = 4, .parent = 1, .order = 2, .role = AccessibilityClient::Role::Button, .label = "Quit"},
        };
        update(menu, {}, true);
    }

    // Applies an update and has the assistive technology hear what it tells, where each event must name the child at its place.
    void update(std::span<const AccessibilityClient::Element> given, std::span<const std::uint64_t> removed, bool replaces) {
        std::vector<HaylenPlatformAccessibilityElement> values;
        for (const AccessibilityClient::Element& element : given) {
            values.push_back(AccessibilityClient::Element::toC(element));
        }

        const AccessibilityElements::Changes changes = elements.apply({.elements = values, .removed = removed, .replaces = replaces});
        heard = told.apply(elements, changes).children;
        for (const Change& change : heard) {
            std::vector<std::uint64_t>& children = known[change.parent];
            if (change.added) {
                ASSERT_LE(change.index, children.size());
                children.insert(children.begin() + static_cast<std::ptrdiff_t>(change.index), change.child);
                continue;
            }

            ASSERT_LT(change.index, children.size());
            ASSERT_EQ(children[change.index], change.child);
            children.erase(children.begin() + static_cast<std::ptrdiff_t>(change.index));
            known.erase(change.child);
        }
    }

    // Whether the assistive technology keeps the children of every parent as the elements hold them.
    void expectKnownAsHeld() const {
        for (const auto& [parent, children] : known) {
            EXPECT_EQ(children, elements.getChildren(parent)) << "The children of the element " << parent << " differ.";
        }
    }
};

TEST_F(LinuxToldElementsTest, TellsARemovedChildAtThePlaceItHad) {
    const std::vector<std::uint64_t> removed{3};
    update({}, removed, false);

    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].parent, 1U);
    EXPECT_EQ(heard[0].child, 3U);
    EXPECT_EQ(heard[0].index, 1U);
    EXPECT_FALSE(heard[0].added);
    expectKnownAsHeld();
}

TEST_F(LinuxToldElementsTest, KeepsThePlacesOfSiblingsThroughAddsRemovalsAndMoves) {
    const std::vector<AccessibilityClient::Element> added{{.id = 5, .parent = 1, .order = 1, .role = AccessibilityClient::Role::Button, .label = "Help"}};
    update(added, {}, false);
    expectKnownAsHeld();

    const std::vector<std::uint64_t> removed{2, 4};
    update({}, removed, false);
    ASSERT_EQ(heard.size(), 2U);
    expectKnownAsHeld();

    const std::vector<AccessibilityClient::Element> reordered{{.id = 3, .parent = 1, .order = 0, .role = AccessibilityClient::Role::Button, .label = "Options"}};
    update(reordered, {}, false);
    EXPECT_EQ(elements.getChildren(1), (std::vector<std::uint64_t>{3, 5}));
    expectKnownAsHeld();

    const std::vector<AccessibilityClient::Element> moved{{.id = 3, .role = AccessibilityClient::Role::Button, .label = "Options"}};
    update(moved, {}, false);
    expectKnownAsHeld();

    const std::vector<AccessibilityClient::Element> replaced{{.id = 3, .role = AccessibilityClient::Role::Button, .label = "Options"}};
    update(replaced, {}, true);
    EXPECT_EQ(elements.getChildren(0), (std::vector<std::uint64_t>{3}));
    expectKnownAsHeld();
}

TEST_F(LinuxToldElementsTest, TellsNothingOfTheChildrenOfAParentThatLeft) {
    const std::vector<std::uint64_t> removed{1};
    update({}, removed, false);

    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].parent, 0U);
    EXPECT_EQ(heard[0].child, 1U);
    EXPECT_EQ(heard[0].index, 0U);
    EXPECT_FALSE(told.contains(2));
}

} // namespace haylen::platform
