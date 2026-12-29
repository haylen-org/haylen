#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/accessibility/AccessibilityProvider.hpp"

namespace haylen::ui {

// The elements that screen readers read for what a node draws itself, such as the pieces on the board of a game in a play area or the bars of a chart of the app, which the app describes with ids of its own and bounds from the top-left corner of the content of the node. The actions that screen readers ask of them wait for the node, which reports each one as its event `accessibilityAction`.
class DrawnElements final : public AccessibilityProvider {
  public:
    // An element in the order a screen reader moves through the elements, inside the element whose id `parent` names, or inside the node without one.
    struct Element {
        std::string id;
        std::string parent{};
        math::Rect2D bounds{};
        platform::AccessibilityElement::Role role = platform::AccessibilityElement::Role::Group;
        std::string roleDescription{};
        std::string label{};
        std::string value{};
        std::string hint{};
        std::uint16_t states = 0;
        std::uint16_t actions = 0;

        [[nodiscard]] bool operator==(const Element&) const = default;
    };

    // An action that a screen reader asked of an element, by the id the app gave the element.
    struct Action {
        std::string element;
        platform::AccessibilityElement::Action action = platform::AccessibilityElement::Activate;
    };

    // The actions that an element offers, which need nothing besides the element.
    static constexpr std::uint16_t kActions = platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate | platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement | platform::AccessibilityElement::LongPress;

    // The states that an element shows, while the focus and the clip of an element belong to the UI.
    static constexpr std::uint16_t kStates = platform::AccessibilityElement::Disabled | platform::AccessibilityElement::Checked | platform::AccessibilityElement::Selected | platform::AccessibilityElement::Expanded | platform::AccessibilityElement::Busy;

    // Takes the elements and returns whether they differ from the elements it held, so an app that describes the same elements every frame changes nothing. Throws `std::invalid_argument` for an element without an id, two elements of one id, a parent that no element before it is, or a state or an action that an element cannot take.
    bool set(std::vector<Element> value);
    [[nodiscard]] const std::vector<Element>& get() const noexcept {
        return elements;
    }

    // Places the elements at the top-left corner of the content of the node in UI units, before the node describes them.
    void setOrigin(math::Vec2 value) noexcept {
        origin = value;
    }

    void describe(AccessibilityTree& tree, const Context& context) override;
    bool perform(std::uint64_t element, platform::AccessibilityElement::Action action) override;

    // Returns the oldest action that the node did not report yet, once.
    [[nodiscard]] std::optional<Action> takeAction();

  private:
    // The id of an element of the tree, from the id of the app, which is never 0.
    [[nodiscard]] static std::uint64_t toTreeId(std::string_view id) noexcept;
    [[nodiscard]] static std::vector<std::uint64_t> check(const std::vector<Element>& value);

    std::vector<Element> elements;
    std::vector<std::uint64_t> treeIds;
    std::vector<Action> actions;
    math::Vec2 origin;
    platform::AccessibilityElement described;
};

} // namespace haylen::ui
