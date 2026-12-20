#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "haylen/math/Rect.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/FocusDirection.hpp"

namespace haylen::ui {

class Component;
class Context;
class FocusNavigator;

// Builds the elements that screen readers read from the GUIs as they draw. Every component that describes itself becomes an element inside the nearest element around it, the first focus target it registers is the one its actions reach, and parts of a component that are elements of their own, such as the options of a radio group, join with their own targets. An element covers only the part of its node that the clip of the window shows, so what looks for an element by its place, such as touch exploration or the tap of a UI test, never finds one that a scroll area hides. A node scrolled out of sight keeps its element as a line without area on the edge of the clip toward it, which a screen reader still moves to. The tree keeps its elements from frame to frame, so a frame that draws what the frame before drew allocates nothing.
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
    void enter(Context& context, const Component& component, ImGuiID node, const math::Rect& bounds);
    void leave(const FocusNavigator& focus);

    // Adds an element that no focus target answers, such as a message that the navigation draws over every GUI, while the tree is enabled.
    void addElement(const Context& context, std::uint64_t id, const math::Rect& bounds, platform::AccessibilityElement::Role role, std::string_view label);

    // Adds a part of the component being drawn as an element of its own, with the focus target that its actions reach, while the tree is enabled.
    void addPart(const Context& context, ImGuiID target, const math::Rect& bounds, platform::AccessibilityElement::Role role, std::string_view label, std::uint8_t states);

    // A part that holds a value, such as a channel or the field of a picker. Parts that share one focus target, such as two channels on one square, each name an element of their own in `id`. The actions reach `target` besides the focus, and a part that steps names the direction that raises its value in `increase`, which a part along the reading direction leaves out.
    struct ValuePart {
        std::uint64_t id = 0;
        ImGuiID target = 0;
        math::Rect bounds;
        platform::AccessibilityElement::Role role = platform::AccessibilityElement::Role::Group;
        std::string_view label;
        std::string_view value;
        std::uint8_t actions = 0;
        std::optional<FocusDirection> increase;
    };

    // Adds a part of the component being drawn that holds a value as an element of its own, with the value as people read it, while the tree is enabled.
    void addValuePart(const Context& context, const ValuePart& part);

    // Adds a button of the component being drawn that takes no focus, such as the grabber of a sheet or the action of a message, while the tree is enabled. A screen reader presses it through `press`, and the code that draws it hears the press from `takePress` in the next frame.
    void addButton(const Context& context, ImGuiID item, const math::Rect& bounds, std::string_view label);

    // Presses the button of `addButton` that an element of the last frame is, and returns whether the element is one.
    bool press(std::uint64_t element) noexcept;

    // Returns whether a screen reader pressed the button of `addButton` with this item since the last frame, once.
    [[nodiscard]] bool takePress(ImGuiID item) noexcept;

    // Leave the elements of what draws in between out of the tree, such as the GUIs under a modal presentation, which screen readers do not reach.
    void beginHidden();
    void endHidden();

    // Marks the element whose target holds the focus, and forgets a press that no button took.
    void endFrame(ImGuiID focusedItem);

    // The elements of the last frame, with bounds in UI coordinates until the UI turns them into framebuffer pixels.
    [[nodiscard]] std::span<platform::AccessibilityElement> getElements() noexcept {
        return {elements.data(), count};
    }
    [[nodiscard]] std::uint64_t getFocused() const noexcept {
        return focused;
    }

    // Keeps the focus on the element that a screen reader acts on, over the other parts of its target.
    void keepFocus(std::uint64_t element) noexcept {
        kept = element;
    }

    // Appends the parts of a label separated by commas without the empty ones to a text that keeps its storage, for what elements read aloud.
    static void appendParts(std::string& text, std::initializer_list<std::string_view> parts);

    // Returns the focus target that the actions of an element of the last frame reach.
    [[nodiscard]] std::optional<ImGuiID> findTarget(std::uint64_t element) const noexcept;

    // Returns the direction that raises the value of a part of the last frame that names one.
    [[nodiscard]] std::optional<FocusDirection> findIncrease(std::uint64_t element) const noexcept;

  private:
    struct Level {
        std::optional<std::size_t> element{};
        std::size_t firstTarget = 0;
        bool hidden = false;
    };

    // Takes the next element of the frame, reusing the one an earlier frame kept in that place.
    platform::AccessibilityElement& add(const Context& context, std::uint64_t id, const math::Rect& bounds);
    [[nodiscard]] std::uint64_t getParent() const noexcept;

    std::vector<platform::AccessibilityElement> elements;
    std::vector<ImGuiID> targets;
    std::vector<std::optional<FocusDirection>> increases;
    std::vector<ImGuiID> buttons;
    std::vector<Level> levels;
    ImGuiID pressed = 0;
    std::size_t count = 0;
    std::uint64_t focused = 0;
    std::uint64_t kept = 0;
    bool enabled = false;
};

} // namespace haylen::ui
