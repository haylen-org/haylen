#pragma once

#include "haylen/platform/Accessibility.hpp"

namespace haylen::ui {

class AccessibilityTree;
class FocusNavigator;
class TextSession;

// Performs the actions of screen readers on the elements of a tree of accessible elements, the same way for the screen and for every surface: a button that takes no focus hears its press while it draws, the elements of providers reach their providers, and the other elements reach their focus targets. A selection and a new text reach a field as it draws next, as a value that the system filled into it does.
class AccessibilityActions final {
  public:
    // Performs the action on an element of the last frame of the tree, and returns whether the tree holds the element. Increments step right and decrements step left, or the other way in text that runs from right to left.
    static bool perform(const platform::Accessibility::Request& request, AccessibilityTree& tree, FocusNavigator& focus, TextSession& text, bool rightToLeft);
};

} // namespace haylen::ui
