#pragma once

#include "haylen/platform/Accessibility.hpp"
#include "haylen/ui/NavigationInput.hpp"

namespace haylen::ui {

class AccessibilityTree;
class FocusNavigator;
class GuiLayer;
class InputRouter;
class TextSession;

// Performs the actions of screen readers on the elements of a tree of accessible elements, the same way for the screen and for every surface: the elements of providers reach their providers, a button that takes no focus hears its press while it draws, and the other elements reach their focus targets. An element that a screen reader presses or steps takes the focus and the action goes the way of a key, down and up through the layers and the nodes from the focus out before the GUIs lay out, and reaches the focus navigator when none of them takes it. A selection and a new text reach a field as it draws next, as a value that the system filled into it does.
class AccessibilityActions final {
  public:
    // What the actions on one tree act on, the parts of the screen or of a surface.
    struct Place {
        AccessibilityTree& tree;
        FocusNavigator& focus;
        TextSession& text;
        InputRouter& router;
        const GuiLayer& layer;
        bool rightToLeft = false;
    };

    // Whether an action presses or steps an element, which blocked input, such as during a scene transition, drops as it drops the keys.
    [[nodiscard]] static bool isPress(platform::AccessibilityElement::Action action) noexcept;

    // Performs the action on an element of the last frame of the tree, and returns whether the tree holds the element. Increments step right and decrements step left, or the other way in text that runs from right to left.
    static bool perform(const platform::Accessibility::Request& request, const Place& place);

  private:
    // Sends an action down and up through the layers and returns whether one of them or a node took it. An action that a key or a button holds down already belongs to that press, so nothing is sent.
    static bool send(NavigationInput::Action action, const Place& place);
};

} // namespace haylen::ui
