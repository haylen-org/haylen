#include "ui/ContractComponent.hpp"

#include <bit>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/NodeState.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "ui/ContractAccessibility.hpp"
#include "ui/ContractChildren.hpp"
#include "ui/ContractInput.hpp"
#include "ui/ContractPainter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

ContractComponent::~ContractComponent() {
    kind.component.destroy(object);
}

// A node of a control takes the pointers that land on it, as every control does.
PointerCoverage ContractComponent::getPointerCoverage() const noexcept {
    return kind.control.isPresent() ? PointerCoverage::Take : Component::getPointerCoverage();
}

void ContractComponent::handlePointer(InputContext&, const PointerEvent& event) {
    if (kind.control.isPresent()) {
        kind.control.handlePointer(object, ContractInput::toPointer(event));
    }
}

bool ContractComponent::handleKey(InputContext&, const KeyEvent& event) {
    return kind.control.isPresent() && kind.control.handleKey(object, ContractInput::toKey(event));
}

bool ContractComponent::handleAction(InputContext&, const ActionEvent& event) {
    const bool taken = kind.control.isPresent() && kind.control.handleAction(object, ContractInput::toAction(event));
    acceptRefused = acceptRefused || (!taken && event.down && event.action == NavigationInput::Action::Accept);
    return taken;
}

bool ContractComponent::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    if (!kind.control.isPresent()) {
        return false;
    }

    Description description(element);
    return kind.control.describe(object, description.getClient());
}

// A side that the layout leaves open reaches the kind as a negative length, as the contract describes.
math::Vec2 ContractComponent::measureContent(LayoutContext& layout, const Constraints& constraints) {
    const float width = constraints.isWidthBounded() ? constraints.getAvailableWidth() : -1.0F;
    const float height = constraints.isHeightBounded() ? constraints.getAvailableHeight() : -1.0F;
    placed.assign(getChildren().size(), false);
    ContractChildren contractChildren(getChildren(), layout, placed);
    return kind.component.measure(object, {width, height}, contractChildren.getClient());
}

// A child that the kind leaves where it was lies over the whole content.
void ContractComponent::arrangeContent(LayoutContext& layout, const math::Rect2D& content) {
    placed.assign(getChildren().size(), false);
    ContractChildren contractChildren(getChildren(), layout, placed);
    kind.component.arrange(object, content, contractChildren.getClient());
    for (std::size_t index = 0; index < placed.size(); ++index) {
        if (!placed[index]) {
            getChildren()[index]->arrange(layout, content);
        }
    }
}

// The children draw over the node itself, which takes the focus and the pointer as one item.
void ContractComponent::render(Context& context, const math::Rect2D&) {
    if (kind.focusable || kind.control.isPresent()) {
        interact(context);
    }

    if (kind.control.isPresent()) {
        addStates();
    }

    drawChildren(context);
}

// Accept that no key or button brought to the control, such as the press of a screen reader, reaches it as a press that goes down and up at once, while an accept that the control refused never reaches it twice.
void ContractComponent::interact(Context& context) {
    const math::Rect2D& bounds = getBounds();
    const float radius = getStyle().getNode().radius.resolve({bounds.width, bounds.height}, context.isRightToLeft()).front().x;
    const ItemStack::Id item = Widgets::interact(context, bounds, radius, kNodeItem, kind.focusable).id;
    if (kind.focusable && takeFocusRequest()) {
        Widgets::focusItem(context, item, bounds);
    }

    const bool refused = std::exchange(acceptRefused, false);
    if (kind.control.isPresent() && context.getFocus().isActivated(item) && !refused && !context.isDisabled()) {
        const ActionEvent down{.action = NavigationInput::Action::Accept, .down = true};
        const ActionEvent up{.action = NavigationInput::Action::Accept, .down = false};
        static_cast<void>(kind.control.handleAction(object, ContractInput::toAction(down)));
        static_cast<void>(kind.control.handleAction(object, ContractInput::toAction(up)));
    }
}

// The states that the control decides join those that the UI sets for the frame, so the styles of the parts follow them.
void ContractComponent::addStates() {
    static_assert(InteractionState::kStateCount == core::EnumNames<NodeState>::kNames.size(), "The states of the contract are the states of the nodes of the UI, in their order.");
    std::uint32_t states = kind.control.getStates(object);
    if ((states >> InteractionState::kStateCount) != 0U) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A kind of node of a plugin reported a state that the UI does not know.");
    }

    while (states != 0U) {
        const auto state = static_cast<unsigned>(std::countr_zero(states));
        states &= states - 1U;
        addInteraction(static_cast<InteractionState::State>(state));
    }
}

void ContractComponent::paint(PaintContext& paintContext, Painter& painter) {
    ContractPainter drawing(painter, paintContext.getContext(), this);
    kind.component.paint(object, drawing.getClient(), paintContext.getContent());
}

// The element of the node keeps the id, the parent and the place that the UI gave it.
void ContractComponent::Description::add(const platform::AccessibilityClient::Element& described) {
    if (std::exchange(added, true)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A kind of node of a plugin describes each node with one element.");
    }

    const std::uint64_t givenId = element.id;
    const std::uint64_t givenParent = element.parent;
    const math::Rect2D bounds = element.bounds;
    const math::Rect2D box = element.box;
    const math::Vec2 offset = element.offset;
    ContractAccessibility::read(described, element);
    element.id = givenId;
    element.parent = givenParent;
    element.bounds = bounds;
    element.box = box;
    element.offset = offset;
}

} // namespace haylen::ui
