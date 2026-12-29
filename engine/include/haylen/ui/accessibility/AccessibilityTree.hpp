#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/ItemStack.hpp"

namespace haylen::ui {

class AccessibilityProvider;
class Component;
class Context;
class FocusNavigator;

// Builds the elements that screen readers read from the GUIs as they draw. Every component that describes itself becomes an element inside the nearest element around it, the first focus target it registers is the one its actions reach, and parts of a component that are elements of their own, such as the options of a radio group, join with their own targets. The id of an element comes from the handle of its node in its GUI, and the id of a part from the id of its node and the id the node gives the part, so an element keeps its id while its node lives and no two GUIs share one. An element covers only the part of its node that the clip of the window shows, so what looks for an element by its place, such as touch exploration or the tap of a UI test, never finds one that a scroll area hides. A node scrolled out of sight keeps its element as a line without area on the edge of the clip toward it, which a screen reader still moves to. An area that scrolls clips its children and hands the screen reader how far it scrolled, so its elements keep their whole boxes in its content and a scroll changes only the area. The tree keeps its elements from frame to frame, so a frame that draws what the frame before drew allocates nothing.
class AccessibilityTree final {
  public:
    // Builds the elements of the frames that follow, which the UI does while the platform or the app wants them.
    void setEnabled(bool value) noexcept {
        enabled = value;
    }
    [[nodiscard]] bool isEnabled() const noexcept {
        return enabled;
    }

    void beginFrame() noexcept;

    // Wrap the drawing of a component, whose bounds are in UI coordinates.
    void enter(Context& context, const Component& component, ItemStack::Id node, const math::Rect2D& bounds);
    void leave(const FocusNavigator& focus);

    // Places the element of the component being drawn, for a component that places itself while it draws, such as a window that floats.
    void place(const Context& context, const math::Rect2D& bounds) noexcept;

    // Returns the element of the component being drawn, for what the component knows only once it drew, or nothing while the tree is not enabled or leaves the component out. The element stays valid until the next one joins the tree.
    [[nodiscard]] platform::AccessibilityElement* findDrawnElement() noexcept;
    // Names the first element that describes itself from here on with the label of a field around it, such as the control inside a form field, until `endFieldLabel` brings back the label that named elements before. Returns that label.
    [[nodiscard]] std::string_view beginFieldLabel(std::string_view label) noexcept;
    void endFieldLabel(std::string_view previous) noexcept {
        fieldLabel = previous;
    }

    // Names every control that describes itself from here on after what they edit together, such as the fields of the axes of one position in an inspector, until `endGroupLabel` brings back the label before. A control with a label of its own keeps it after the one of the group. Returns that label.
    [[nodiscard]] std::string_view beginGroupLabel(std::string_view label) noexcept {
        return std::exchange(groupLabel, label);
    }
    void endGroupLabel(std::string_view previous) noexcept {
        groupLabel = previous;
    }

    // Aims the actions and the focus of the element of the component being drawn at one of its focus targets, for a component whose first target is not the one it is read by, such as the field between the buttons of a number field, or which takes the focus without an action, such as a page of text.
    void aim(ItemStack::Id target) noexcept;

    // Adds an element that no focus target answers, such as a message that the navigation draws over every GUI, while the tree is enabled.
    void addElement(const Context& context, std::uint64_t id, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label);

    // Marks the element of the component being drawn as one that clips its children to its bounds, with how far its content scrolled in UI units, once the component pushed the clip of its content, while the tree is enabled. The children that draw inside that clip keep their whole boxes, which the screen reader cuts to the element.
    void clipChildren(const Context& context, math::Vec2 offset);

    // Makes the element of the component being drawn a list of so many items, also those that it draws no element of, with the words that tell which of them show, and the group or the merged element around what draws the item at a place, counted from 1, while the tree is enabled.
    void countItems(std::size_t items, std::string_view shown);
    void placeItem(std::size_t place) noexcept;

    // Offers the reader to scroll the element of the component being drawn by a page, for an area whose content stands at `offset` of the `maximum` it scrolls from its start, which is the right end of a mirrored one, and shows through a view `view` long, while the tree is enabled. The element offers a page toward each end that the content goes on to, and none while all of it shows. The code that moves the area hears the page from `takeScroll` in the next frame by the same id.
    void offerScroll(ItemStack::Id area, bool horizontal, bool mirrored, double offset, double maximum, double view) noexcept;

    // Asks the area that an element of the last frame is to scroll by a page, 1 toward its end and -1 toward its start, and returns whether the element is one that offers it.
    bool scroll(std::uint64_t element, int page) noexcept;

    // Returns the page that a screen reader asked of the area since the last frame, once.
    [[nodiscard]] std::optional<int> takeScroll(ItemStack::Id area) noexcept;

    // Asks the areas around an element of the last frame to scroll until it shows, and returns whether an area holds it.
    bool reveal(std::uint64_t element) noexcept;

    // Returns how far the area of the component being drawn, whose content shows through `view`, moves its content along its axis so the element that `reveal` named shows, once that element drew inside it, and nothing otherwise. An area around it then measures the element from where this one leaves it.
    [[nodiscard]] std::optional<double> takeReveal(const math::Rect2D& view, bool horizontal) noexcept;

    // Moves the element that `reveal` named by how far an area that holds it moves its content before the next frame.
    void followReveal(math::Vec2 moved) noexcept;

    // Adds the elements of a provider under an element of their own, the graft point, such as the elements of a layer that draws without nodes, while the tree is enabled. The actions of screen readers on those elements reach the provider through `perform` while it lives.
    void graft(const Context& context, const std::shared_ptr<AccessibilityProvider>& provider, std::uint64_t id, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label);

    // Adds the elements of a provider under the element of the node being drawn, or the element around it, without a graft point of their own, such as the elements that the app describes for what a node draws itself, while the tree is enabled. The ids of the provider join the id of the node, so two nodes never share an element.
    void graftUnderNode(const Context& context, const std::shared_ptr<AccessibilityProvider>& provider);

    // Adds an element that the provider being grafted describes, by the id it gives the element and the id of its parent, where 0 is the graft point, with its bounds in UI units. Only a provider calls it, from its `describe`.
    void addProvided(const Context& context, const platform::AccessibilityElement& element);

    // Hands the provider of an element of the last frame an action that a screen reader asked of it, and returns whether the element is one that a living provider describes.
    bool performProvided(std::uint64_t element, platform::AccessibilityElement::Action action);

    // Wrap the parts of the component being drawn that an element of their own holds, such as the menu around its items, while the tree is enabled.
    void beginGroup(const Context& context, std::uint64_t id, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label);
    void endGroup();

    // Wrap a part of the component being drawn that is one element whose descendants' labels merge into its own, such as a row of a collection, which a screen reader reads and activates whole through the focus target of the part, while the tree is enabled. The texts, the pictures and every other named element without an action that draw inside it join its label in that order, each name once, and make no elements of their own, while the controls inside it stay its children. An `ownLabel` that the app gives the part takes the place of the joined one.
    void beginMerged(const Context& context, ItemStack::Id target, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::uint8_t states);
    void endMerged(std::string_view ownLabel = {});

    // Adds a part of the component being drawn as an element of its own, with the focus target that its actions reach, while the tree is enabled.
    void addPart(const Context& context, ItemStack::Id target, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label, std::uint8_t states);

    // Adds a part of the component being drawn that holds a value, such as a bar or the field of a picker, with the value as people read it and the actions that its focus target takes besides the focus, while the tree is enabled.
    void addValuePart(const Context& context, ItemStack::Id target, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label, std::string_view value, std::uint16_t actions);

    // Adds a button of the component being drawn that takes no focus, such as the grabber of a sheet or the action of a message, while the tree is enabled. A screen reader presses it through `press`, and the code that draws it hears the press from `takePress` in the next frame.
    void addButton(const Context& context, ItemStack::Id item, const math::Rect2D& bounds, std::string_view label);

    // Adds an option of the component being drawn, which takes the focus as a whole while each option takes its own press, such as a segment of a segmented control, while the tree is enabled. The option that stands for the component names the focus target of the component, so the focus of the keys shows on it, and the others name 0. A screen reader presses an option through `press`, and the code that draws it hears the press from `takePress` in the next frame.
    void addOption(const Context& context, ItemStack::Id item, ItemStack::Id focusTarget, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label, std::uint8_t states);

    // Presses the button of `addButton` or the option of `addOption` that an element of the last frame is, and returns whether the element is one.
    bool press(std::uint64_t element) noexcept;

    // Returns whether a screen reader pressed the button or the option with this item since the last frame, once.
    [[nodiscard]] bool takePress(ItemStack::Id item) noexcept;

    // Adds an element that another tree built, such as an element of a GUI on a surface that a panel of a 3D world shows, at the box and the bounds where it shows in the UI coordinates of this tree, while the tree is enabled. Its box already lies where it shows, so it keeps no scroll offset, and the actions of screen readers on it reach the tree that built it. An element that holds the focus there holds it in this tree.
    void adopt(const platform::AccessibilityElement& element, const math::Rect2D& box, const math::Rect2D& bounds);

    // Leave the elements of what draws in between out of the tree, such as the GUIs under a modal presentation, which screen readers do not reach.
    void beginHidden();
    void endHidden();

    // Hold the elements of what draws in between over everything, such as the menu of a control. They lie under the element around the outermost area that clips its children, since the clip of an area cuts nothing of a popup that hangs out of it.
    void beginPopup();
    void endPopup();

    // Marks the element whose target holds the focus, and forgets a press that no button took.
    void endFrame(ItemStack::Id focusedItem);

    // The elements of the last frame, with bounds in UI coordinates until the UI turns them into framebuffer pixels.
    [[nodiscard]] std::span<platform::AccessibilityElement> getElements() noexcept {
        return {elements.data(), count};
    }
    [[nodiscard]] std::uint64_t getFocused() const noexcept {
        return focused;
    }

    // Appends the parts of a label separated by commas without the empty ones to a text that keeps its storage, for what elements read aloud.
    static void appendParts(std::string& text, std::initializer_list<std::string_view> parts);

    // Returns the focus target that the actions of an element of the last frame reach.
    [[nodiscard]] std::optional<ItemStack::Id> findTarget(std::uint64_t element) const noexcept;

  private:
    // A node being drawn, with the id that the elements of its parts start from, its element if it has one, and the clip of the content of an element that clips its children.
    struct Level {
        std::uint64_t node = 0;
        std::optional<std::size_t> element{};
        std::size_t firstTarget = 0;
        bool hidden = false;
        std::optional<math::Rect2D> contentClip{};
        bool popup = false;
    };

    // A provider whose elements the frame grafted, the id that its elements start from and the element that holds the elements without a parent of the provider.
    struct Graft {
        std::weak_ptr<AccessibilityProvider> provider;
        std::uint64_t node = 0;
        std::uint64_t parent = 0;
    };

    // The element a provider described, by the graft and the id the provider gave it.
    struct Provided {
        std::size_t graft = 0;
        std::uint64_t id = 0;
    };

    // What the actions of an element reach: the focus target, the button that hears its press, the area that hears its pages and the element of a provider, with whether an area that clips its children holds it.
    struct Link {
        ItemStack::Id target = 0;
        ItemStack::Id button = 0;
        ItemStack::Id area = 0;
        std::optional<Provided> provided{};
        bool scrolled = false;
    };

    // The element that a screen reader brings into view, with its box once it drew.
    struct Reveal {
        std::uint64_t element = 0;
        std::optional<math::Rect2D> box{};
    };

    // The actions that reach an area of the element or around it, and never a focus target.
    static constexpr std::uint16_t kScrollActions = platform::AccessibilityElement::ScrollIntoView | platform::AccessibilityElement::ScrollForward | platform::AccessibilityElement::ScrollBackward;

    void describeGraft(const Context& context, const std::shared_ptr<AccessibilityProvider>& provider, Graft graft);

    // Counts and places the items of a list or a menu that holds an element for each of them, once they all drew.
    void countHeldItems(std::size_t list) noexcept;

    // Gives an element the action of the long press with its name.
    void offerLongPress(platform::AccessibilityElement& element) const;

    // Takes the next element of the frame with its final id, reusing the one an earlier frame kept in that place.
    platform::AccessibilityElement& add(const Context& context, std::uint64_t id, const math::Rect2D& bounds);

    // Cuts the bounds of an element to the clip it draws inside, and keeps its whole box where an area around it clips its children.
    void locate(const Context& context, platform::AccessibilityElement& element, const math::Rect2D& bounds) const noexcept;

    // Takes the next element of the frame without a link, growing the storage only past the elements of earlier frames.
    platform::AccessibilityElement& next();
    [[nodiscard]] std::uint64_t getParent() const noexcept;
    [[nodiscard]] std::uint64_t findPopupParent() const noexcept;
    [[nodiscard]] std::uint64_t getNode() const noexcept;
    [[nodiscard]] std::uint64_t getNodeId(const Context& context, const Component& component, ItemStack::Id drawId) const noexcept;
    [[nodiscard]] const Level* findClipping() const noexcept;

    // Joins the id of a node and the id of one of its parts into an id that no other pair is likely to give and that is never 0.
    [[nodiscard]] static std::uint64_t combine(std::uint64_t node, std::uint64_t part) noexcept;
    [[nodiscard]] static bool isSameClip(const math::Rect2D& first, const math::Rect2D& second) noexcept;

    static constexpr float kClipTolerance = 0.5F;

    std::vector<platform::AccessibilityElement> elements;
    std::vector<Link> links;
    std::vector<Graft> grafts;
    std::size_t graftCount = 0;
    std::optional<std::size_t> grafting;
    std::vector<Level> levels;
    ItemStack::Id pressed = 0;
    std::optional<std::pair<ItemStack::Id, int>> paged;
    std::optional<Reveal> revealing;
    // Whether an element inside a merged one is read as a part of it, and the join of a name to a label that does not hold it yet.
    [[nodiscard]] static bool isMergedInto(const platform::AccessibilityElement& inner) noexcept;
    static void joinPart(std::string& label, std::string_view part);

    std::string_view fieldLabel;
    std::string_view groupLabel;

    // The name of the long press in the language of the UI, once a node of the frame draws.
    std::string_view longPressName;
    std::size_t count = 0;
    std::uint64_t focused = 0;
    bool enabled = false;
};

} // namespace haylen::ui
