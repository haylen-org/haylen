#include <gtest/gtest.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/AccessibilityElements.hpp"
#include "runtime/AccessibilityService.hpp"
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
            lastTold.assign(changes.told.begin(), changes.told.end());
        },
        [this](std::string_view text, bool interrupt) { spoken.push_back({.text = std::string(text), .interrupt = interrupt}); },
        AccessibilityService::LiveRegions::Said,
        {}
    };
    // clang-format on
    AccessibilityClient reader{service.getObject()};
    std::shared_ptr<const AccessibilityElements> shownElements;
    std::uint64_t shownFocus = 0;
    std::size_t shows = 0;
    std::vector<std::uint64_t> lastChanged;
    std::vector<std::uint64_t> lastTold;
    std::vector<Spoken> spoken;

    // Reads the records of the changes that Android and the web take, in little-endian order.
    struct Records {
        std::span<const std::byte> bytes;
        std::size_t offset = 0;

        [[nodiscard]] std::uint64_t number(std::size_t size) {
            std::uint64_t value = 0;
            for (std::size_t index = 0; index < size; ++index) {
                value |= std::to_integer<std::uint64_t>(bytes[offset + index]) << (index * 8U);
            }

            offset += size;
            return value;
        }

        [[nodiscard]] float decimal() {
            return std::bit_cast<float>(static_cast<std::uint32_t>(number(4)));
        }

        [[nodiscard]] std::string text() {
            const std::size_t length = number(4);
            std::string value(reinterpret_cast<const char*>(bytes.data() + offset), length);
            offset += length;
            return value;
        }

        [[nodiscard]] std::vector<std::uint32_t> places() {
            std::vector<std::uint32_t> values(number(4));
            for (std::uint32_t& value : values) {
                value = static_cast<std::uint32_t>(number(4));
            }

            return values;
        }
    };

    [[nodiscard]] static std::vector<HaylenPlatformAccessibilityElement> toValues(std::span<const AccessibilityClient::Element> elements) {
        std::vector<HaylenPlatformAccessibilityElement> values;
        for (const AccessibilityClient::Element& element : elements) {
            values.push_back(AccessibilityClient::Element::toC(element));
        }

        return values;
    }

    void update(std::span<const AccessibilityClient::Element> elements, std::span<const std::uint64_t> removed, bool replaces, std::uint64_t focused = 0) {
        const std::vector<HaylenPlatformAccessibilityElement> values = toValues(elements);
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

// A platform that holds no elements in the windows of outputs never wants their trees and refuses an update of one.
TEST_F(AccessibilityServiceTest, RefusesTheTreeOfAnOutputOnAPlatformWithoutThem) {
    EXPECT_TRUE(reader.isWanted(0));
    EXPECT_FALSE(reader.isWanted(3));
    try {
        reader.update({.output = 3, .replaces = true});
        FAIL() << "The update of the tree of an output went through.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
    }

    EXPECT_EQ(shows, 0U);
}

// A platform whose screen reader reaches no window of an output reads the tree of each output in the tree of the window while the mirror is on, as one group after the elements of the window that holds the elements at the root of the output, without area, so touch exploration over the window never lands on them.
TEST_F(AccessibilityServiceTest, MirrorsTheTreesOfOutputsInTheTreeOfTheWindow) {
    bool screenReader = true;
    // clang-format off
    AccessibilityService mirroring{
        [&screenReader] { return screenReader; },
        [this](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
            shownElements = elements;
            shownFocus = changes.focused;
        },
        [this](std::string_view text, bool interrupt) { spoken.push_back({.text = std::string(text), .interrupt = interrupt}); },
        AccessibilityService::LiveRegions::Said,
        {.mirrored = true}
    };
    // clang-format on
    const AccessibilityClient mirror{mirroring.getObject()};
    mirror.setOutputMirror({.enabled = true, .label = "On the external display"});
    EXPECT_TRUE(mirror.isWanted(2));

    const std::vector<HaylenPlatformAccessibilityElement> window = toValues(std::vector<AccessibilityClient::Element>{{.id = 1, .bounds = {0.0F, 0.0F, 100.0F, 40.0F}, .role = AccessibilityClient::Role::Button, .label = "Menu"}});
    mirror.update({.elements = window, .replaces = true, .focused = 1});
    const std::vector<HaylenPlatformAccessibilityElement> output = toValues(std::vector<AccessibilityClient::Element>{{.id = 10, .bounds = {0.0F, 0.0F, 400.0F, 300.0F}, .label = "Score"}, {.id = 11, .parent = 10, .bounds = {20.0F, 20.0F, 80.0F, 30.0F}, .role = AccessibilityClient::Role::Button, .label = "Pause"}});
    mirror.update({.output = 2, .elements = output, .replaces = true});
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu", "On the external display", "Score", "Pause"}));
    EXPECT_EQ(shownElements->find(AccessibilityService::getMirrorGroup(2)).value().element.role, AccessibilityElement::Role::Group);
    EXPECT_EQ(shownElements->find(10).value().element.parent, AccessibilityService::getMirrorGroup(2));
    EXPECT_EQ(shownElements->getScreenBounds(11).value().getArea(), 0.0F);
    EXPECT_EQ(shownElements->findAt({50.0F, 20.0F}), 1U);
    EXPECT_EQ(shownFocus, 1U);

    const std::vector<HaylenPlatformAccessibilityElement> changed = toValues(std::vector<AccessibilityClient::Element>{{.id = 12, .parent = 10, .label = "Resume"}});
    const std::vector<std::uint64_t> removed{11};
    mirror.update({.output = 2, .elements = changed, .removed = removed});
    mirror.update({.elements = window, .focused = 1});
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu", "On the external display", "Score", "Resume"}));

    mirror.setOutputMirror({.enabled = true, .label = "Na tela externa"});
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu", "Na tela externa", "Score", "Resume"}));

    // Turning the mirror off takes the groups out, and the engine hands the whole tree of the output again once it turns back on.
    mirror.setOutputMirror({.enabled = false, .label = "Na tela externa"});
    EXPECT_FALSE(mirror.isWanted(2));
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu"}));
    mirror.setOutputMirror({.enabled = true, .label = "Na tela externa"});
    mirror.update({.output = 2, .elements = output, .replaces = true});
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu", "Na tela externa", "Score", "Pause"}));

    // An output that shows nothing leaves no group, and no output is wanted while no screen reader reads the window.
    mirror.update({.output = 2, .replaces = true});
    EXPECT_EQ(getLabels(), (std::vector<std::string>{"Menu"}));
    screenReader = false;
    EXPECT_FALSE(mirror.isWanted(2));
}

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
    EXPECT_EQ(shown[0].bounds, (math::Rect2D{10.0F, 20.0F, 200.0F, 100.0F}));
    EXPECT_EQ(shown[1].bounds, (math::Rect2D{15.0F, 30.0F, 100.0F, 40.0F}));
    EXPECT_EQ(shown[1].role, AccessibilityElement::Role::Button);
    EXPECT_TRUE(shown[1].can(AccessibilityElement::Activate));

    // An element that the list scrolled out of sight keeps a line without area on the edge of the list, so a reader still moves to it.
    EXPECT_EQ(shown[2].bounds, (math::Rect2D{10.0F, 120.0F, 100.0F, 0.0F}));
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
    EXPECT_EQ(shownElements->getScreenBounds(2), (math::Rect2D{80.0F, 70.0F, 80.0F, 20.0F}));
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

// A screen reader that asks the element it reads to scroll reaches the nearest area around it whose content goes on that way, so a row of a shelf at its end pages the list around the shelf, and a page toward a side of the screen passes the areas of the other axis. The end of a mirrored shelf lies on its left.
TEST_F(AccessibilityServiceTest, FindsTheAreaAroundAnElementThatTakesAPage) {
    using Toward = AccessibilityElements::Toward;
    using Page = std::optional<std::pair<std::uint64_t, AccessibilityElement::Action>>;
    constexpr std::uint32_t kForward = AccessibilityElement::ScrollForward;
    constexpr std::uint32_t kSideways = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::Sideways);
    constexpr std::uint32_t kMirrored = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::Mirrored);
    for (const bool mirrored : {false, true}) {
        SCOPED_TRACE(mirrored);
        const std::vector<AccessibilityClient::Element> tree{
            {.id = 1, .role = AccessibilityClient::Role::ScrollArea, .actions = kForward | AccessibilityElement::ScrollBackward},
            {.id = 2, .parent = 1, .role = AccessibilityClient::Role::ScrollArea, .states = kSideways | (mirrored ? kMirrored : 0U), .actions = kForward},
            {.id = 3, .parent = 2, .role = AccessibilityClient::Role::Text, .label = "Song"},
        };
        update(tree, {}, true);
        ASSERT_NE(shownElements, nullptr);

        const Page shelf = std::pair{std::uint64_t{2}, AccessibilityElement::ScrollForward};
        EXPECT_EQ(shownElements->findScrolling(3, Toward::End), shelf);
        EXPECT_EQ(shownElements->findScrolling(3, Toward::Start), Page(std::pair{std::uint64_t{1}, AccessibilityElement::ScrollBackward}));
        EXPECT_EQ(shownElements->findScrolling(3, mirrored ? Toward::Left : Toward::Right), shelf);
        EXPECT_EQ(shownElements->findScrolling(3, mirrored ? Toward::Right : Toward::Left), std::nullopt);
        EXPECT_EQ(shownElements->findScrolling(3, Toward::Bottom), Page(std::pair{std::uint64_t{1}, AccessibilityElement::ScrollForward}));
        EXPECT_EQ(shownElements->findScrolling(3, Toward::Top), Page(std::pair{std::uint64_t{1}, AccessibilityElement::ScrollBackward}));
    }
}

// The place of an item goes with the count of the nearest list around it, whatever groups lie between them, and an element that is no item has none.
TEST_F(AccessibilityServiceTest, FindsThePlaceOfAnItemInTheListAroundIt) {
    const std::vector<AccessibilityClient::Element> tree{
        {.id = 1, .role = AccessibilityClient::Role::ScrollArea, .itemCount = 200}, {.id = 2, .parent = 1, .role = AccessibilityClient::Role::Group, .itemPlace = 7}, {.id = 3, .parent = 2, .role = AccessibilityClient::Role::List, .itemCount = 3}, {.id = 4, .parent = 3, .role = AccessibilityClient::Role::Group}, {.id = 5, .parent = 4, .role = AccessibilityClient::Role::Button, .label = "Play", .itemPlace = 2},
    };
    update(tree, {}, true);
    ASSERT_NE(shownElements, nullptr);

    using Place = std::pair<std::uint32_t, std::uint32_t>;
    EXPECT_EQ(shownElements->findItemPlace(2), (Place{7, 200}));
    EXPECT_EQ(shownElements->findItemPlace(5), (Place{2, 3}));
    EXPECT_EQ(shownElements->findItemPlace(4), std::nullopt);
}

// The records of Android and the web carry each element with its place, the number of the native view that it shows, the description of its role before its other texts, each as UTF-8, where bytes that are no UTF-8 become replacement characters instead of stopping the changes, and the characters of its value at their starts in UTF-16 units, as those platforms count them.
TEST_F(AccessibilityServiceTest, WritesTheChangesAsTheRecordsOfAndroidAndTheWeb) {
    const std::vector<std::uint32_t> graphemes{1, 2, 4, 1};
    const std::vector<std::uint32_t> wordStarts{0, 3};
    const std::vector<std::uint32_t> lineStarts{0};
    const std::string value = "H\xC3\xA9\xF0\x9F\x98\x80!";
    const std::uint32_t actions = 1U << static_cast<std::uint32_t>(AccessibilityClient::Action::SetSelection) | 1U << static_cast<std::uint32_t>(AccessibilityClient::Action::ScrollForward);
    const std::vector<AccessibilityClient::Element> tree{{.id = 1, .offset = {0.0F, 12.0F}, .role = AccessibilityClient::Role::Button, .roleDescription = "Drink", .label = "Caf\xE9", .nativeView = 9}, {.id = 2, .parent = 1, .order = 3, .bounds = {4.0F, 5.0F, 60.0F, 20.0F}, .role = AccessibilityClient::Role::TextField, .value = value, .actions = actions, .live = AccessibilityClient::Live::Polite, .graphemes = graphemes, .wordStarts = wordStarts, .lineStarts = lineStarts, .selectionStart = 1, .selectionEnd = 3, .itemPlace = 5}};
    update(tree, {}, true, 2);
    ASSERT_NE(shownElements, nullptr);

    const std::vector<std::uint64_t> changed{1, 2};
    const std::vector<std::uint64_t> removed{7};
    const std::vector<std::byte> written = shownElements->write({.changed = changed, .removed = removed, .replaces = true, .focused = 2});
    Records records{.bytes = written};
    EXPECT_EQ(records.number(1), 1U);
    EXPECT_EQ(records.number(8), 2U);
    ASSERT_EQ(records.number(4), 1U);
    EXPECT_EQ(records.number(8), 7U);
    ASSERT_EQ(records.number(4), 2U);

    EXPECT_EQ(records.number(8), 1U);
    EXPECT_EQ(records.number(8), 0U);
    EXPECT_EQ(records.number(4), 0U);
    const std::vector<float> place{records.decimal(), records.decimal(), records.decimal(), records.decimal(), records.decimal(), records.decimal()};
    EXPECT_EQ(place, (std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 12.0F}));
    EXPECT_EQ(records.number(1), static_cast<std::uint64_t>(AccessibilityElement::Role::Button));
    records.offset += 6;
    EXPECT_EQ(records.number(8), 9U);
    EXPECT_EQ(records.text(), "Drink");
    EXPECT_EQ(records.text(), "Caf\xEF\xBF\xBD");
    EXPECT_EQ(records.text(), "");
    EXPECT_EQ(records.text(), "");
    EXPECT_TRUE(records.places().empty());
    EXPECT_TRUE(records.places().empty());
    EXPECT_TRUE(records.places().empty());
    records.offset += 16;

    EXPECT_EQ(records.number(8), 2U);
    EXPECT_EQ(records.number(8), 1U);
    EXPECT_EQ(records.number(4), 3U);
    const std::vector<float> bounds{records.decimal(), records.decimal(), records.decimal(), records.decimal()};
    EXPECT_EQ(bounds, (std::vector<float>{4.0F, 5.0F, 60.0F, 20.0F}));
    records.offset += 8;
    EXPECT_EQ(records.number(1), static_cast<std::uint64_t>(AccessibilityElement::Role::TextField));
    EXPECT_EQ(records.number(1), static_cast<std::uint64_t>(AccessibilityElement::Live::Polite));
    EXPECT_EQ(records.number(1), 0U);
    EXPECT_EQ(records.number(2), 0U);
    EXPECT_EQ(records.number(2), actions);
    EXPECT_EQ(records.number(8), 0U);
    EXPECT_EQ(records.text(), "");
    EXPECT_EQ(records.text(), "");
    EXPECT_EQ(records.text(), value);
    EXPECT_EQ(records.text(), "");
    EXPECT_EQ(records.places(), (std::vector<std::uint32_t>{0, 1, 2, 4}));
    EXPECT_EQ(records.places(), wordStarts);
    EXPECT_EQ(records.places(), lineStarts);
    EXPECT_EQ(records.number(4), 1U);
    EXPECT_EQ(records.number(4), 3U);
    EXPECT_EQ(records.number(4), 0U);
    EXPECT_EQ(records.number(4), 5U);
    EXPECT_EQ(records.offset, written.size());
}

TEST_F(AccessibilityServiceTest, RefusesWhatTheScreenReadersOfThePlatformsDoNotTake) {
    EXPECT_EQ(refuse({.id = 1, .states = 1U << static_cast<std::uint32_t>(AccessibilityClient::State::Modal)}), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(refuse({.id = 1, .actions = 1U << static_cast<std::uint32_t>(AccessibilityClient::Action::Dismiss)}), HAYLEN_RESULT_UNSUPPORTED);
}

// The characters of a value cover it byte by byte, and the words, the lines and the selection name characters that it holds.
TEST_F(AccessibilityServiceTest, RefusesTextRunsThatDoNotFitTheValue) {
    const std::vector<std::uint32_t> pair{1, 1};
    const std::vector<std::uint32_t> empty{1, 0, 1};
    const std::vector<std::uint32_t> backwards{1, 0};
    const std::vector<std::uint32_t> past{2};
    EXPECT_EQ(refuse({.id = 1, .value = "Hi", .graphemes = pair}), HAYLEN_RESULT_OK);
    EXPECT_EQ(refuse({.id = 1, .value = "Hi!", .graphemes = pair}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.id = 1, .value = "Hi", .graphemes = empty}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.id = 1, .value = "H\xE9", .graphemes = pair}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.id = 1, .value = "Hi", .graphemes = pair, .wordStarts = backwards}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.id = 1, .value = "Hi", .graphemes = pair, .lineStarts = past}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.id = 1, .value = "Hi", .graphemes = pair, .selectionStart = 2, .selectionEnd = 1}), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refuse({.id = 1, .value = "Hi", .graphemes = pair, .selectionStart = 0, .selectionEnd = 3}), HAYLEN_RESULT_INVALID);
}

// A live element tells the label or the value that came or changed, which a platform without live regions says as an announcement that an assertive element interrupts with.
TEST_F(AccessibilityServiceTest, TellsTheLabelOrTheValueOfALiveElementThatCameOrChanged) {
    update(std::vector<AccessibilityClient::Element>{{.id = 1, .label = "Score", .value = "1", .live = AccessibilityClient::Live::Polite}, {.id = 2, .label = "Quiet"}}, {}, true);
    EXPECT_EQ(lastTold, (std::vector<std::uint64_t>{1}));

    update(std::vector<AccessibilityClient::Element>{{.id = 1, .bounds = {0.0F, 4.0F, 10.0F, 10.0F}, .label = "Score", .value = "1", .live = AccessibilityClient::Live::Polite}}, {}, false);
    EXPECT_TRUE(lastTold.empty());

    update(std::vector<AccessibilityClient::Element>{{.id = 1, .label = "Score", .value = "2", .live = AccessibilityClient::Live::Assertive}, {.id = 2, .label = "Loud"}}, {}, false);
    EXPECT_EQ(lastTold, (std::vector<std::uint64_t>{1}));

    ASSERT_EQ(spoken.size(), 2U);
    EXPECT_EQ(spoken[0].text, "Score, 1");
    EXPECT_FALSE(spoken[0].interrupt);
    EXPECT_EQ(spoken[1].text, "Score, 2");
    EXPECT_TRUE(spoken[1].interrupt);
    EXPECT_EQ(shownElements->find(1).value().element.live, AccessibilityElement::Live::Assertive);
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
