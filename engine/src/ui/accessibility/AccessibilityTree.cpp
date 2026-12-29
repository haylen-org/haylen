#include "haylen/ui/accessibility/AccessibilityTree.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/NodeTable.hpp"
#include "haylen/ui/accessibility/AccessibilityProvider.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

using Element = platform::AccessibilityElement;

void AccessibilityTree::beginFrame() noexcept {
    count = 0;
    focused = 0;
    fieldLabel = {};
    groupLabel = {};
    longPressName = {};
    levels.clear();
    graftCount = 0;
    grafting.reset();
}

std::string_view AccessibilityTree::beginFieldLabel(std::string_view label) noexcept {
    return std::exchange(fieldLabel, label);
}

// A node that the app hides from screen readers hides its children too, and a node that its kind leaves out still becomes an element when the app gives it a role or a label.
void AccessibilityTree::enter(Context& context, const Component& component, ItemStack::Id drawId, const math::Rect2D& bounds) {
    const Component::CommonProperties& common = component.getCommon();
    const std::uint64_t node = getNodeId(context, component, drawId);
    if ((!levels.empty() && levels.back().hidden) || common.accessibilityHidden) {
        levels.push_back({.node = node, .hidden = true});
        return;
    }

    const std::size_t index = count;
    Element& element = add(context, node, bounds);
    const bool described = component.describeAccessibility(context, element);
    const bool moves = component.isDragNode();
    const bool listens = component.isListening(Component::Notice::LongPress);
    if (!described && !moves && !listens && common.accessibilityLabel.isEmpty() && !common.accessibilityRole && common.accessibilityRoleDescription.isEmpty()) {
        --count;
        levels.push_back({.node = node, .firstTarget = context.getFocus().getTargetCount()});
        return;
    }

    if (common.accessibilityRole) {
        element.role = *common.accessibilityRole;
    }

    if (!common.accessibilityRoleDescription.isEmpty()) {
        element.roleDescription.assign(context.getText(common.accessibilityRoleDescription));
    }

    // A node of drag and drop answers activate as accept does, which picks it up or drops on it what the focus carries.
    if (moves) {
        element.actions |= Element::Activate;
    }

    if (longPressName.empty()) {
        longPressName = context.getText(EngineTexts::Id::LongPress);
    }

    if (listens) {
        offerLongPress(element);
    }

    // The keys of the clipboard reach a node through the focus, so a screen reader may move it there.
    if (component.isListeningToClipboard()) {
        element.actions |= Element::Focus;
    }

    // An alert tells its changes at once unless the app says otherwise.
    element.live = element.role == Element::Role::Alert ? Element::Live::Assertive : element.live;
    if (common.accessibilityLive) {
        element.live = *common.accessibilityLive;
    }

    // The label of the field takes the place of the label that the control gives itself, such as the placeholder of a text field, while a label that the app gives the control wins over both.
    // A button keeps its own text as its value, since the text says what the press does.
    if (!fieldLabel.empty()) {
        if (element.role == Element::Role::Button && element.value.empty()) {
            std::swap(element.value, element.label);
        }

        element.label.assign(fieldLabel);
        fieldLabel = {};
    }

    if (!common.accessibilityLabel.isEmpty()) {
        element.label.assign(context.getText(common.accessibilityLabel));
    }

    if (!groupLabel.empty() && element.actions != 0) {
        element.label.insert(0, element.label.empty() ? "" : ", ");
        element.label.insert(0, groupLabel);
    }

    // The tooltip names a control that nothing else names, such as a button with an icon alone, and explains one that has a name.
    const std::string_view tooltip = context.getText(common.tooltip);
    const bool named = !element.label.empty();
    if (!named) {
        element.label.assign(tooltip);
    }

    if (!common.accessibilityHint.isEmpty()) {
        element.hint.assign(context.getText(common.accessibilityHint));
    } else if (named && tooltip != element.label) {
        element.hint.assign(tooltip);
    }

    if (!component.isEnabled()) {
        element.states |= Element::Disabled;
    }

    if (element.actions != 0 && context.getFocus().offersLongPress()) {
        offerLongPress(element);
    }

    levels.push_back({.node = node, .element = index, .firstTarget = context.getFocus().getTargetCount()});
}

// Every part of a node that takes the focus takes a long press too where a node around it listens to one or opens a menu with it.
void AccessibilityTree::offerLongPress(Element& element) const {
    element.actions |= Element::LongPress;
    element.longPressName.assign(longPressName);
}

// The first focus target the element registered is the one its actions reach, and an element without one, such as a disabled control, offers only to scroll.
void AccessibilityTree::leave(const FocusNavigator& focus) {
    const Level level = levels.back();
    levels.pop_back();

    if (!level.element) {
        return;
    }

    countHeldItems(*level.element);
    Element& element = elements[*level.element];
    if ((element.actions & ~kScrollActions) == 0) {
        return;
    }

    if (links[*level.element].target == 0 && focus.getTargetCount() > level.firstTarget) {
        links[*level.element].target = focus.getTargetId(level.firstTarget);
    }

    if (links[*level.element].target == 0) {
        element.actions &= kScrollActions;
        return;
    }

    element.actions |= Element::Focus;
}

void AccessibilityTree::aim(ItemStack::Id target) noexcept {
    if (Element* element = findDrawnElement()) {
        element->actions |= Element::Focus;
        links[*levels.back().element].target = target;
    }
}

platform::AccessibilityElement* AccessibilityTree::findDrawnElement() noexcept {
    return enabled && !levels.empty() && levels.back().element ? &elements[*levels.back().element] : nullptr;
}

void AccessibilityTree::addElement(const Context& context, std::uint64_t id, const math::Rect2D& bounds, Element::Role role, std::string_view label) {
    if (!enabled || (!levels.empty() && levels.back().hidden)) {
        return;
    }

    Element& element = add(context, combine(getNode(), id), bounds);
    element.role = role;
    element.label.assign(label);
}

void AccessibilityTree::beginGroup(const Context& context, std::uint64_t id, const math::Rect2D& bounds, Element::Role role, std::string_view label) {
    const std::size_t before = count;
    addElement(context, id, bounds, role, label);
    if (count == before) {
        levels.push_back({.node = getNode(), .hidden = !levels.empty() && levels.back().hidden});
        return;
    }

    levels.push_back({.node = getNode(), .element = before});
}

void AccessibilityTree::endGroup() {
    if (const std::optional<std::size_t> group = levels.back().element) {
        countHeldItems(*group);
    }

    levels.pop_back();
}

// The items of a list or a menu are the elements right under it, unless it told how many it has.
void AccessibilityTree::countHeldItems(std::size_t list) noexcept {
    Element& element = elements[list];
    if ((element.role != Element::Role::List && element.role != Element::Role::Menu) || element.itemCount != 0) {
        return;
    }

    for (std::size_t index = list + 1; index < count; ++index) {
        if (elements[index].parent == element.id) {
            elements[index].itemPlace = ++element.itemCount;
        }
    }
}

void AccessibilityTree::beginMerged(const Context& context, ItemStack::Id target, const math::Rect2D& bounds, Element::Role role, std::uint8_t states) {
    const std::size_t before = count;
    addPart(context, target, bounds, role, {}, states);
    if (count == before) {
        levels.push_back({.node = getNode(), .hidden = !levels.empty() && levels.back().hidden});
        return;
    }

    levels.push_back({.node = getNode(), .element = before});
}

// A text always merges, and so does any other element that has a name and that the reader only reads, such as a picture. What the reader acts on, watches for changes or enters stays an element of its own.
bool AccessibilityTree::isMergedInto(const Element& inner) noexcept {
    if (inner.actions != 0) {
        return false;
    }

    const bool kept = (inner.states & (Element::Disabled | Element::ClipsChildren)) != 0 || inner.live != Element::Live::Off || inner.nativeView != 0;
    return inner.role == Element::Role::Text || (!inner.label.empty() && !kept);
}

void AccessibilityTree::joinPart(std::string& label, std::string_view part) {
    constexpr std::string_view kSeparator = ", ";
    if (part.empty()) {
        return;
    }

    for (std::size_t at = label.find(part); at != std::string::npos; at = label.find(part, at + 1)) {
        const std::string_view before = std::string_view(label).substr(0, at);
        const std::string_view after = std::string_view(label).substr(at + part.size());
        if ((before.empty() || before.ends_with(kSeparator)) && (after.empty() || after.starts_with(kSeparator))) {
            return;
        }
    }

    if (!label.empty()) {
        label.append(kSeparator);
    }

    label.append(part);
}

// Each element that merges joins the label in the order it drew and leaves the tree, while the elements that it held move to the merged element, and the other elements stay in their order, keeping their storage for the next frame.
void AccessibilityTree::endMerged(std::string_view ownLabel) {
    const Level level = levels.back();
    levels.pop_back();
    if (!level.element) {
        return;
    }

    const std::size_t merged = *level.element;
    std::size_t kept = merged + 1;
    for (std::size_t index = merged + 1; index < count; ++index) {
        Element& inner = elements[index];
        if (!isMergedInto(inner)) {
            if (kept != index) {
                std::swap(elements[kept], inner);
                std::swap(links[kept], links[index]);
            }

            ++kept;
            continue;
        }

        joinPart(elements[merged].label, inner.label);
        joinPart(elements[merged].label, inner.value);
        for (std::size_t later = index + 1; later < count; ++later) {
            if (elements[later].parent == inner.id) {
                elements[later].parent = elements[merged].id;
            }
        }
    }

    count = kept;
    if (!ownLabel.empty()) {
        elements[merged].label.assign(ownLabel);
    }
}

void AccessibilityTree::addPart(const Context& context, ItemStack::Id target, const math::Rect2D& bounds, Element::Role role, std::string_view label, std::uint8_t states) {
    const std::size_t before = count;
    addElement(context, target, bounds, role, label);
    if (count == before) {
        return;
    }

    Element& element = elements[count - 1];
    element.states = states;
    if (target != 0 && (states & Element::Disabled) == 0) {
        element.actions = Element::Focus | Element::Activate;
        links[count - 1].target = target;
        if (context.getFocus().offersLongPress()) {
            offerLongPress(element);
        }
    }
}

void AccessibilityTree::addValuePart(const Context& context, ItemStack::Id target, const math::Rect2D& bounds, Element::Role role, std::string_view label, std::string_view value, std::uint16_t actions) {
    const std::size_t before = count;
    addPart(context, target, bounds, role, label, 0);
    if (count == before) {
        return;
    }

    Element& element = elements[count - 1];
    element.value.assign(value);
    element.actions = static_cast<std::uint16_t>(Element::Focus | actions | (element.actions & Element::LongPress));
}

void AccessibilityTree::addButton(const Context& context, ItemStack::Id item, const math::Rect2D& bounds, std::string_view label) {
    const std::size_t before = count;
    addElement(context, item, bounds, Element::Role::Button, label);
    if (count == before) {
        return;
    }

    elements[count - 1].actions = Element::Activate;
    links[count - 1].button = item;
}

void AccessibilityTree::addOption(const Context& context, ItemStack::Id item, ItemStack::Id focusTarget, const math::Rect2D& bounds, Element::Role role, std::string_view label, std::uint8_t states) {
    const std::size_t before = count;
    addElement(context, item, bounds, role, label);
    if (count == before) {
        return;
    }

    Element& element = elements[count - 1];
    element.states = states;
    if ((states & Element::Disabled) != 0) {
        return;
    }

    element.actions = Element::Activate;
    links[count - 1].button = item;
    if (focusTarget != 0) {
        element.actions |= Element::Focus;
        links[count - 1].target = focusTarget;
    }
}

bool AccessibilityTree::press(std::uint64_t element) noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        if (elements[index].id == element && links[index].button != 0) {
            pressed = links[index].button;
            return true;
        }
    }

    return false;
}

bool AccessibilityTree::takePress(ItemStack::Id item) noexcept {
    if (pressed == 0 || pressed != item) {
        return false;
    }

    pressed = 0;
    return true;
}

void AccessibilityTree::beginHidden() {
    levels.push_back({.node = getNode(), .hidden = true});
}

void AccessibilityTree::clipChildren(const Context& context, math::Vec2 offset) {
    if (!enabled || levels.empty() || !levels.back().element) {
        return;
    }

    Level& level = levels.back();
    Element& element = elements[*level.element];
    element.states |= Element::ClipsChildren;
    element.offset = offset;
    level.contentClip = context.getClip();
}

void AccessibilityTree::countItems(std::size_t items, std::string_view shown) {
    if (Element* element = findDrawnElement()) {
        element->itemCount = static_cast<std::uint32_t>(items);
        element->itemsShown.assign(shown);
    }
}

void AccessibilityTree::placeItem(std::size_t place) noexcept {
    if (Element* element = findDrawnElement()) {
        element->itemPlace = static_cast<std::uint32_t>(place);
    }
}

void AccessibilityTree::offerScroll(ItemStack::Id area, bool horizontal, bool mirrored, double offset, double maximum, double view) noexcept {
    Element* element = findDrawnElement();
    if (element == nullptr || maximum <= 0.0) {
        return;
    }

    element->states |= (horizontal ? Element::Sideways : 0) | (horizontal && mirrored ? Element::Mirrored : 0);
    element->actions |= (offset > 0.0 ? Element::ScrollBackward : 0) | (offset < maximum ? Element::ScrollForward : 0);
    element->scrollPosition = static_cast<float>(std::clamp(offset / maximum, 0.0, 1.0));
    element->scrollShown = static_cast<float>(view / (view + maximum));
    links[*levels.back().element].area = area;
}

bool AccessibilityTree::scroll(std::uint64_t element, int page) noexcept {
    const Element::Action action = page > 0 ? Element::ScrollForward : Element::ScrollBackward;
    for (std::size_t index = 0; index < count; ++index) {
        if (elements[index].id == element && links[index].area != 0 && elements[index].can(action)) {
            paged = {links[index].area, page};
            return true;
        }
    }

    return false;
}

std::optional<int> AccessibilityTree::takeScroll(ItemStack::Id area) noexcept {
    if (!paged || paged->first != area) {
        return std::nullopt;
    }

    return std::exchange(paged, std::nullopt)->second;
}

bool AccessibilityTree::reveal(std::uint64_t element) noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        if (elements[index].id == element && links[index].scrolled) {
            revealing = Reveal{.element = element};
            return true;
        }
    }

    return false;
}

// The elements inside the component being drawn come after its own element.
std::optional<double> AccessibilityTree::takeReveal(const math::Rect2D& view, bool horizontal) noexcept {
    if (!revealing || !revealing->box || levels.empty() || !levels.back().element) {
        return std::nullopt;
    }

    const auto inside = std::span(elements).subspan(*levels.back().element + 1, count - *levels.back().element - 1);
    if (std::ranges::find(inside, revealing->element, &Element::id) == inside.end()) {
        return std::nullopt;
    }

    const math::Rect2D& box = *revealing->box;
    const double position = horizontal ? box.x - view.x : box.y - view.y;
    return Scroller::getNearestShift(position, horizontal ? box.width : box.height, horizontal ? view.width : view.height);
}

void AccessibilityTree::followReveal(math::Vec2 moved) noexcept {
    if (revealing && revealing->box) {
        revealing->box = revealing->box->translated(moved);
    }
}

// The graft point is an element of its own under the element around it, and the elements of the provider lie under it by the ids the provider gives them.
void AccessibilityTree::graft(const Context& context, const std::shared_ptr<AccessibilityProvider>& provider, std::uint64_t id, const math::Rect2D& bounds, Element::Role role, std::string_view label) {
    const std::size_t before = count;
    addElement(context, id, bounds, role, label);
    if (count == before) {
        return;
    }

    const std::uint64_t point = elements[before].id;
    levels.push_back({.node = point, .element = before});
    describeGraft(context, provider, {.provider = provider, .node = point, .parent = point});
    levels.pop_back();
}

void AccessibilityTree::graftUnderNode(const Context& context, const std::shared_ptr<AccessibilityProvider>& provider) {
    if (!enabled || levels.empty() || levels.back().hidden) {
        return;
    }

    describeGraft(context, provider, {.provider = provider, .node = getNode(), .parent = getParent()});
}

void AccessibilityTree::describeGraft(const Context& context, const std::shared_ptr<AccessibilityProvider>& provider, Graft graft) {
    if (graftCount == grafts.size()) {
        grafts.emplace_back();
    }

    const std::size_t index = graftCount++;
    grafts[index] = std::move(graft);
    const std::optional<std::size_t> outer = std::exchange(grafting, index);
    provider->describe(*this, context);
    grafting = outer;
}

void AccessibilityTree::addProvided(const Context& context, const Element& described) {
    if (!grafting || described.id == 0) {
        return;
    }

    const Graft& graft = grafts[*grafting];
    const std::uint64_t node = graft.node;
    const std::uint64_t parent = graft.parent;
    Element& element = add(context, combine(node, described.id), described.bounds);
    element.parent = described.parent == 0 ? parent : combine(node, described.parent);
    element.role = described.role;
    element.roleDescription.assign(described.roleDescription);
    element.label.assign(described.label);
    element.value.assign(described.value);
    element.hint.assign(described.hint);
    element.states = described.states;
    element.actions = described.actions;
    if (element.can(Element::LongPress)) {
        element.longPressName.assign(longPressName);
    }

    element.itemCount = described.itemCount;
    element.itemPlace = described.itemPlace;
    element.itemsShown.assign(described.itemsShown);
    element.scrollPosition = described.scrollPosition;
    element.scrollShown = described.scrollShown;
    links[count - 1].provided = Provided{.graft = *grafting, .id = described.id};
}

bool AccessibilityTree::performProvided(std::uint64_t element, Element::Action action) {
    for (std::size_t index = 0; index < count; ++index) {
        if (elements[index].id != element || !links[index].provided) {
            continue;
        }

        const std::shared_ptr<AccessibilityProvider> provider = grafts[links[index].provided->graft].provider.lock();
        return provider != nullptr && provider->perform(links[index].provided->id, action);
    }

    return false;
}

void AccessibilityTree::endHidden() {
    levels.pop_back();
}

void AccessibilityTree::beginPopup() {
    levels.push_back({.node = getNode(), .hidden = !levels.empty() && levels.back().hidden, .popup = true});
}

void AccessibilityTree::endPopup() {
    levels.pop_back();
}

void AccessibilityTree::adopt(const Element& element, const math::Rect2D& box, const math::Rect2D& bounds) {
    if (!enabled) {
        return;
    }

    // The strings and the runs of text take the new values into the room they already hold, so a frame like the last allocates nothing.
    Element& adopted = next();
    adopted.id = element.id;
    adopted.parent = element.parent;
    adopted.bounds = bounds;
    adopted.box = box;
    adopted.offset = {};
    adopted.role = element.role;
    adopted.roleDescription.assign(element.roleDescription);
    adopted.label.assign(element.label);
    adopted.value.assign(element.value);
    adopted.hint.assign(element.hint);
    adopted.states = element.states;
    adopted.actions = element.actions;
    adopted.live = element.live;
    adopted.nativeView = element.nativeView;
    adopted.text = element.text;
    adopted.itemCount = element.itemCount;
    adopted.itemPlace = element.itemPlace;
    adopted.itemsShown.assign(element.itemsShown);
    adopted.scrollPosition = element.scrollPosition;
    adopted.scrollShown = element.scrollShown;
    if ((element.states & Element::Focused) != 0) {
        focused = element.id;
    }
}

void AccessibilityTree::endFrame(ItemStack::Id focusedItem) {
    pressed = 0;
    paged.reset();
    revealing.reset();
    for (std::size_t index = 0; index < count; ++index) {
        if (links[index].scrolled) {
            elements[index].actions |= Element::ScrollIntoView;
        }
    }

    if (focusedItem == 0) {
        return;
    }

    for (std::size_t index = 0; index < count; ++index) {
        if (links[index].target == focusedItem) {
            elements[index].states |= Element::Focused;
            focused = elements[index].id;
            return;
        }
    }
}

void AccessibilityTree::appendParts(std::string& text, std::initializer_list<std::string_view> parts) {
    const std::size_t start = text.size();
    for (const std::string_view part : parts) {
        if (part.empty()) {
            continue;
        }

        if (text.size() > start) {
            text.append(", ");
        }

        text.append(part);
    }
}

std::optional<ItemStack::Id> AccessibilityTree::findTarget(std::uint64_t element) const noexcept {
    for (std::size_t index = 0; index < count; ++index) {
        if (elements[index].id == element && links[index].target != 0) {
            return links[index].target;
        }
    }

    return std::nullopt;
}

// The bounds clamp into the clip of the window, which keeps the part that shows and turns bounds wholly outside it into a line on its nearest edge. Nodes that the transforms of the window scale to nothing show nowhere, so their element has no area.
// The box of an element inside the content of an element that clips its children stays whole, since the screen reader cuts it there, so a scroll leaves it as it was. Any other clip cuts the box as it cuts the bounds.
void AccessibilityTree::locate(const Context& context, Element& element, const math::Rect2D& bounds) const noexcept {
    const std::optional<math::Rect2D> clip = context.getClip();
    const math::Rect2D shown = clip ? math::Rect2D::fromMinMax(clip->clamp(bounds.getMin()), clip->clamp(bounds.getMax())) : math::Rect2D{bounds.getCenter().x, bounds.getCenter().y, 0.0F, 0.0F};
    const Level* clipping = findClipping();
    const bool whole = clip && clipping != nullptr && clipping->contentClip && isSameClip(*clip, *clipping->contentClip);

    element.bounds = shown;
    element.box = whole ? bounds : shown;
}

void AccessibilityTree::place(const Context& context, const math::Rect2D& bounds) noexcept {
    if (Element* element = findDrawnElement()) {
        locate(context, *element, bounds);
    }
}

Element& AccessibilityTree::add(const Context& context, std::uint64_t id, const math::Rect2D& bounds) {
    Element& element = next();
    element.id = id;
    element.parent = getParent();
    locate(context, element, bounds);
    links[count - 1].scrolled = findClipping() != nullptr;
    if (revealing && revealing->element == id) {
        revealing->box = bounds;
    }

    element.offset = {};
    element.role = Element::Role::Group;
    element.roleDescription.clear();
    element.label.clear();
    element.value.clear();
    element.hint.clear();
    element.longPressName.clear();
    element.states = 0;
    element.actions = 0;
    element.live = Element::Live::Off;
    element.nativeView = 0;
    element.text.graphemes.clear();
    element.text.wordStarts.clear();
    element.text.lineStarts.clear();
    element.text.selectionStart = 0;
    element.text.selectionEnd = 0;
    element.itemCount = 0;
    element.itemPlace = 0;
    element.itemsShown.clear();
    element.scrollPosition = 0.0F;
    element.scrollShown = 0.0F;
    return element;
}

Element& AccessibilityTree::next() {
    if (count == elements.size()) {
        elements.emplace_back();
        links.emplace_back();
    }

    links[count] = {};
    return elements[count++];
}

std::uint64_t AccessibilityTree::getNode() const noexcept {
    return levels.empty() ? 0 : levels.back().node;
}

// A node of a GUI takes its id from its handle in the table of its GUI, and a node drawn outside a GUI, which has no handle, from its place among the nodes around it.
std::uint64_t AccessibilityTree::getNodeId(const Context& context, const Component& component, ItemStack::Id drawId) const noexcept {
    const NodeTable* table = context.getNodeTable();
    const NodeHandle handle = component.getHandle();
    if (table == nullptr || handle.isNull()) {
        return combine(getNode(), drawId);
    }

    const std::uint64_t slot = (static_cast<std::uint64_t>(handle.index) << 32U) | handle.generation;
    return combine(table->getIdentity(), slot);
}

const AccessibilityTree::Level* AccessibilityTree::findClipping() const noexcept {
    for (auto level = levels.rbegin(); level != levels.rend(); ++level) {
        if (level->popup) {
            return nullptr;
        }

        if (level->contentClip) {
            return &*level;
        }
    }

    return nullptr;
}

// The mix of splitmix64 spreads every bit of both ids over the result, which leaves out the sign bit, so scripts and platforms that count in signed integers of 64 bits read every id as a positive number.
std::uint64_t AccessibilityTree::combine(std::uint64_t node, std::uint64_t part) noexcept {
    std::uint64_t value = node ^ (part + 0x9e3779b97f4a7c15ULL + (node << 6U) + (node >> 2U));
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;
    value = (value ^ (value >> 31U)) & static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    return value == 0 ? 1 : value;
}

bool AccessibilityTree::isSameClip(const math::Rect2D& first, const math::Rect2D& second) noexcept {
    const bool start = std::fabs(first.x - second.x) <= kClipTolerance && std::fabs(first.y - second.y) <= kClipTolerance;
    return start && std::fabs(first.width - second.width) <= kClipTolerance && std::fabs(first.height - second.height) <= kClipTolerance;
}

std::uint64_t AccessibilityTree::getParent() const noexcept {
    std::uint64_t parent = 0;
    for (const Level& level : levels) {
        if (level.popup) {
            parent = findPopupParent();
        } else if (level.element) {
            parent = elements[*level.element].id;
        }
    }

    return parent;
}

std::uint64_t AccessibilityTree::findPopupParent() const noexcept {
    std::uint64_t parent = 0;
    for (const Level& level : levels) {
        if (level.popup || (level.element && (elements[*level.element].states & Element::ClipsChildren) != 0)) {
            break;
        }

        parent = level.element ? elements[*level.element].id : parent;
    }

    return parent;
}

} // namespace haylen::ui
