#pragma once

#include <cstdint>

#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::ui {

class AccessibilityTree;
class Context;

// What screen readers read of a part of the UI that draws without nodes, such as a layer that a plugin brings or a native view over the app. The tree grafts its elements under the element of its graft point and hands it the actions that screen readers ask of them.
class AccessibilityProvider {
  public:
    AccessibilityProvider() = default;
    virtual ~AccessibilityProvider() = default;

    AccessibilityProvider(const AccessibilityProvider&) = delete;
    AccessibilityProvider& operator=(const AccessibilityProvider&) = delete;

    // Adds each element through `AccessibilityTree::addProvided`, with ids of the provider's own that are never 0 and stay the same while the element lives, and bounds in UI units.
    virtual void describe(AccessibilityTree& tree, const Context& context) = 0;

    // Performs an action that a screen reader asked of an element by the id the provider gave it, at the start of a frame, and returns whether the element took it.
    virtual bool perform(std::uint64_t element, platform::AccessibilityElement::Action action) = 0;
};

} // namespace haylen::ui
