#include "platform/AccessibilityElements.hpp"

#include <algorithm>
#include <bit>
#include <functional>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Utf8.hpp"
#include "platform/AccessibilityText.hpp"

namespace haylen::platform {

// The whole update is checked before anything changes, so a refused update leaves the elements as they were and the host keeps what it was told. The removed branches go before the changed elements, so an element that an update removes and gives again comes back new.
AccessibilityElements::Changes AccessibilityElements::apply(const AccessibilityClient::Update& update) {
    const std::scoped_lock lock(mutex);
    for (const HaylenPlatformAccessibilityElement& value : update.elements) {
        check(AccessibilityClient::Element::fromC(value));
    }

    checkPlaces(update);

    changed.clear();
    removed.clear();
    told.clear();
    pending.clear();
    structureChanged = update.replaces;
    if (update.replaces) {
        clear();
    }

    for (const std::uint64_t id : update.removed) {
        removeBranch(id);
    }

    for (const HaylenPlatformAccessibilityElement& value : update.elements) {
        store(AccessibilityClient::Element::fromC(value));
    }

    // The elements that came or moved join their parents once every element of the update is in place, so an update may give a parent after its children.
    for (const std::uint64_t id : pending) {
        attach(id, nodes.at(id).entry.element.parent);
    }

    focused = update.focused;
    return {.changed = changed, .removed = removed, .replaces = update.replaces, .structureChanged = structureChanged, .focused = focused, .told = told};
}

std::optional<AccessibilityElements::Entry> AccessibilityElements::find(std::uint64_t id) const {
    const std::scoped_lock lock(mutex);
    const auto found = nodes.find(id);
    if (found == nodes.end()) {
        return std::nullopt;
    }

    return found->second.entry;
}

std::optional<math::Rect2D> AccessibilityElements::getScreenBounds(std::uint64_t id) const {
    const std::scoped_lock lock(mutex);
    if (!nodes.contains(id)) {
        return std::nullopt;
    }

    return place(id).shown;
}

std::optional<math::Rect2D> AccessibilityElements::getScreenBox(std::uint64_t id) const {
    const std::scoped_lock lock(mutex);
    if (!nodes.contains(id)) {
        return std::nullopt;
    }

    return place(id).placed;
}

std::vector<std::uint64_t> AccessibilityElements::getChildren(std::uint64_t parent) const {
    const std::scoped_lock lock(mutex);
    if (parent == 0) {
        return roots;
    }

    const auto found = nodes.find(parent);
    return found != nodes.end() ? found->second.children : std::vector<std::uint64_t>{};
}

std::uint64_t AccessibilityElements::getFocused() const {
    const std::scoped_lock lock(mutex);
    return nodes.contains(focused) ? focused : 0;
}

std::uint64_t AccessibilityElements::findAt(math::Vec2 point) const {
    const std::scoped_lock lock(mutex);
    return findAtLocked(0, point);
}

std::optional<std::pair<std::uint64_t, AccessibilityElement::Action>> AccessibilityElements::findScrolling(std::uint64_t id, Toward toward) const {
    const std::scoped_lock lock(mutex);
    for (auto node = nodes.find(id); node != nodes.end(); node = nodes.find(node->second.entry.element.parent)) {
        const AccessibilityElement& element = node->second.entry.element;
        const std::optional<AccessibilityElement::Action> page = getPage(element, toward);
        if (page && element.can(*page)) {
            return std::pair{element.id, *page};
        }
    }

    return std::nullopt;
}

std::optional<AccessibilityElement::Action> AccessibilityElements::getPage(const AccessibilityElement& element, Toward toward) noexcept {
    const bool sideways = element.has(AccessibilityElement::Sideways);
    const bool mirrored = element.has(AccessibilityElement::Mirrored);
    switch (toward) {
    case Toward::Start:
        return AccessibilityElement::ScrollBackward;
    case Toward::End:
        return AccessibilityElement::ScrollForward;
    case Toward::Top:
        return sideways ? std::nullopt : std::optional(AccessibilityElement::ScrollBackward);
    case Toward::Bottom:
        return sideways ? std::nullopt : std::optional(AccessibilityElement::ScrollForward);
    case Toward::Left:
        return sideways ? std::optional(mirrored ? AccessibilityElement::ScrollForward : AccessibilityElement::ScrollBackward) : std::nullopt;
    case Toward::Right:
        return sideways ? std::optional(mirrored ? AccessibilityElement::ScrollBackward : AccessibilityElement::ScrollForward) : std::nullopt;
    }

    return std::nullopt;
}

std::optional<std::pair<std::uint32_t, std::uint32_t>> AccessibilityElements::findItemPlace(std::uint64_t id) const {
    const std::scoped_lock lock(mutex);
    const auto item = nodes.find(id);
    if (item == nodes.end() || item->second.entry.element.itemPlace == 0) {
        return std::nullopt;
    }

    for (auto around = nodes.find(item->second.entry.element.parent); around != nodes.end(); around = nodes.find(around->second.entry.element.parent)) {
        if (const std::uint32_t count = around->second.entry.element.itemCount; count != 0) {
            return std::pair{item->second.entry.element.itemPlace, count};
        }
    }

    return std::nullopt;
}

std::vector<std::byte> AccessibilityElements::write(const Changes& changes) const {
    const std::scoped_lock lock(mutex);
    std::vector<std::byte> bytes;
    writeNumber(bytes, changes.replaces ? 1U : 0U, 1);
    writeNumber(bytes, changes.focused, 8);
    writeNumber(bytes, changes.removed.size(), 4);
    for (const std::uint64_t id : changes.removed) {
        writeNumber(bytes, id, 8);
    }

    writeNumber(bytes, changes.changed.size(), 4);
    for (const std::uint64_t id : changes.changed) {
        const Entry& entry = nodes.at(id).entry;
        const AccessibilityElement& element = entry.element;
        writeNumber(bytes, element.id, 8);
        writeNumber(bytes, element.parent, 8);
        writeNumber(bytes, entry.order, 4);
        for (const float number : {element.bounds.x, element.bounds.y, element.bounds.width, element.bounds.height, entry.offset.x, entry.offset.y}) {
            writeFloat(bytes, number);
        }

        for (const std::uint64_t small : {static_cast<std::uint64_t>(element.role), static_cast<std::uint64_t>(element.live), std::uint64_t{entry.clipsChildren ? 1U : 0U}}) {
            writeNumber(bytes, small, 1);
        }

        writeNumber(bytes, element.states, 2);
        writeNumber(bytes, element.actions, 2);
        writeNumber(bytes, element.nativeView, 8);
        writeText(bytes, element.roleDescription);
        writeText(bytes, element.label);
        writeText(bytes, element.value);
        writeText(bytes, element.hint);
        writePlaces(bytes, AccessibilityText::getStarts(element, AccessibilityText::Unit::Utf16));
        writePlaces(bytes, element.text.wordStarts);
        writePlaces(bytes, element.text.lineStarts);
        writeNumber(bytes, element.text.selectionStart, 4);
        writeNumber(bytes, element.text.selectionEnd, 4);
        writeNumber(bytes, element.itemCount, 4);
        writeNumber(bytes, element.itemPlace, 4);
    }

    return bytes;
}

void AccessibilityElements::writeNumber(std::vector<std::byte>& bytes, std::uint64_t value, std::size_t size) {
    for (std::size_t index = 0; index < size; ++index) {
        bytes.push_back(static_cast<std::byte>((value >> (index * 8U)) & 0xFFU));
    }
}

void AccessibilityElements::writeFloat(std::vector<std::byte>& bytes, float value) {
    writeNumber(bytes, std::bit_cast<std::uint32_t>(value), 4);
}

// Bytes that are no UTF-8 go out as replacement characters, so every reader decodes the text that the places of its characters count.
void AccessibilityElements::writeText(std::vector<std::byte>& bytes, std::string_view text) {
    std::string encoded;
    encoded.reserve(text.size());
    std::size_t offset = 0;
    while (offset < text.size()) {
        core::Utf8::append(encoded, core::Utf8::decode(text, offset));
    }

    writeNumber(bytes, encoded.size(), 4);
    const auto* data = reinterpret_cast<const std::byte*>(encoded.data());
    bytes.insert(bytes.end(), data, data + encoded.size());
}

void AccessibilityElements::writePlaces(std::vector<std::byte>& bytes, std::span<const std::uint32_t> places) {
    writeNumber(bytes, places.size(), 4);
    for (const std::uint32_t place : places) {
        writeNumber(bytes, place, 4);
    }
}

AccessibilityClient::Role AccessibilityElements::toContract(AccessibilityElement::Role role) noexcept {
    static_assert(listsTheRolesOfTheContract());
    return static_cast<AccessibilityClient::Role>(role);
}

void AccessibilityElements::check(const AccessibilityClient::Element& element) {
    if (element.id == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An element of the tree of accessibility needs an id above 0.");
    }

    if ((element.states & ~(kStates | kClipsChildren)) != 0U) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no element that hides what lies under it from the reader.");
    }

    if ((element.actions & ~kActions) != 0U) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no action that dismisses an element.");
    }

    if (static_cast<std::size_t>(element.live) >= core::EnumNames<AccessibilityElement::Live>::kNames.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The live setting of an element of the tree of accessibility is none of the settings of the contract.");
    }

    checkText(element);
    static_cast<void>(fromContract(element.role));
}

// The characters cover the value byte by byte, and the starts of words and lines and the selection name characters that the value holds.
void AccessibilityElements::checkText(const AccessibilityClient::Element& element) {
    std::size_t covered = 0;
    for (const std::uint32_t length : element.graphemes) {
        if (length == 0) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "A character of the text of an element of the tree of accessibility has no bytes.");
        }

        covered += length;
    }

    const std::size_t count = element.graphemes.size();
    if (count > 0 && !core::Utf8::isValid(element.value)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The value of an element of the tree of accessibility whose characters a reader moves through is no UTF-8.");
    }

    if (count > 0 && covered != element.value.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The characters of the text of an element of the tree of accessibility do not cover its value.");
    }

    if (!isRising(element.wordStarts, count) || !isRising(element.lineStarts, count)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The starts of the words and lines of an element of the tree of accessibility do not grow or lie past its characters.");
    }

    if (element.selectionStart > element.selectionEnd || element.selectionEnd > count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The selection of an element of the tree of accessibility does not lie within its characters.");
    }
}

bool AccessibilityElements::isRising(std::span<const std::uint32_t> places, std::size_t count) noexcept {
    const bool growing = std::ranges::adjacent_find(places, std::greater_equal<>()) == places.end();
    return growing && (places.empty() || places.back() < count);
}

AccessibilityElement::Role AccessibilityElements::fromContract(AccessibilityClient::Role role) {
    if (static_cast<std::size_t>(role) >= core::EnumNames<AccessibilityElement::Role>::kNames.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The role of an element of the tree of accessibility is none of the roles of the contract.");
    }

    return static_cast<AccessibilityElement::Role>(role);
}

// Every element of the update must lead to the root through the parents that the tree has once the update is in place, which the update gives or the tree keeps.
void AccessibilityElements::checkPlaces(const AccessibilityClient::Update& update) {
    given.clear();
    for (const HaylenPlatformAccessibilityElement& value : update.elements) {
        given.emplace_back(value.id, value.parent);
    }

    std::ranges::sort(given);
    removing.assign(update.removed.begin(), update.removed.end());
    std::ranges::sort(removing);
    for (const auto& [id, parent] : given) {
        if (!leadsToRoot(parent, update.replaces)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "An element of the tree of accessibility sits under an element that the tree lacks.");
        }
    }
}

// A chain of parents longer than every element there is goes round in a circle.
bool AccessibilityElements::leadsToRoot(std::uint64_t parent, bool replaces) const {
    const std::size_t limit = given.size() + nodes.size();
    for (std::size_t step = 0; step <= limit; ++step) {
        if (parent == 0) {
            return true;
        }

        const auto found = std::ranges::lower_bound(given, parent, {}, &std::pair<std::uint64_t, std::uint64_t>::first);
        if (found != given.end() && found->first == parent) {
            parent = found->second;
            continue;
        }

        const auto kept = nodes.find(parent);
        if (replaces || kept == nodes.end() || isRemoved(parent)) {
            return false;
        }

        parent = kept->second.entry.element.parent;
    }

    return false;
}

// An element that the update does not give leaves with the branch of any of its ancestors that the update removes.
bool AccessibilityElements::isRemoved(std::uint64_t id) const {
    std::uint64_t current = id;
    for (std::size_t step = 0; step <= nodes.size() && current != 0; ++step) {
        if (std::ranges::binary_search(removing, current)) {
            return true;
        }

        const auto found = nodes.find(current);
        if (found == nodes.end()) {
            return false;
        }

        current = found->second.entry.element.parent;
    }

    return false;
}

// The strings take the new text into the room they already hold, so an element that only moves allocates nothing.
void AccessibilityElements::store(const AccessibilityClient::Element& element) {
    const auto [found, added] = nodes.try_emplace(element.id);
    Entry& entry = found->second.entry;
    const bool moved = added || entry.element.parent != element.parent || entry.order != element.order;
    if (moved && !added) {
        detach(element.id, entry.element.parent);
    }

    // A live element tells a label or a value that came or changed.
    const bool heard = !added && entry.element.label == element.label && entry.element.value == element.value;
    if (element.live != AccessibilityClient::Live::Off && !heard) {
        told.push_back(element.id);
    }

    entry.element.id = element.id;
    entry.element.parent = element.parent;
    entry.element.bounds = element.bounds;
    entry.element.role = fromContract(element.role);
    entry.element.roleDescription.assign(element.roleDescription);
    entry.element.label.assign(element.label);
    entry.element.value.assign(element.value);
    entry.element.hint.assign(element.hint);
    entry.element.longPressName.assign(element.longPressName);
    entry.element.states = static_cast<std::uint16_t>(element.states & kStates);
    entry.element.actions = static_cast<std::uint16_t>(element.actions);
    entry.element.live = static_cast<AccessibilityElement::Live>(element.live);
    entry.element.nativeView = element.nativeView;
    AccessibilityElement::TextRuns& text = entry.element.text;
    text.graphemes.assign(element.graphemes.begin(), element.graphemes.end());
    text.wordStarts.assign(element.wordStarts.begin(), element.wordStarts.end());
    text.lineStarts.assign(element.lineStarts.begin(), element.lineStarts.end());
    text.selectionStart = element.selectionStart;
    text.selectionEnd = element.selectionEnd;
    entry.element.itemCount = element.itemCount;
    entry.element.itemPlace = element.itemPlace;
    entry.element.itemsShown.assign(element.itemsShown);
    entry.element.scrollPosition = element.scrollPosition;
    entry.element.scrollShown = element.scrollShown;
    entry.order = element.order;
    entry.offset = element.offset;
    entry.clipsChildren = (element.states & kClipsChildren) != 0U;
    if (moved) {
        pending.push_back(element.id);
        structureChanged = true;
    }

    changed.push_back(element.id);
}

void AccessibilityElements::removeBranch(std::uint64_t id) {
    const auto found = nodes.find(id);
    if (found == nodes.end()) {
        return;
    }

    detach(id, found->second.entry.element.parent);
    structureChanged = true;
    std::vector<std::uint64_t> branch{id};
    while (!branch.empty()) {
        const std::uint64_t current = branch.back();
        branch.pop_back();
        const auto node = nodes.find(current);
        branch.insert(branch.end(), node->second.children.begin(), node->second.children.end());
        removed.push_back(current);
        nodes.erase(node);
    }
}

void AccessibilityElements::detach(std::uint64_t id, std::uint64_t parent) {
    if (parent != 0 && !nodes.contains(parent)) {
        return;
    }

    std::erase(getChildList(parent), id);
}

void AccessibilityElements::attach(std::uint64_t id, std::uint64_t parent) {
    if (parent != 0 && !nodes.contains(parent)) {
        return;
    }

    std::vector<std::uint64_t>& list = getChildList(parent);
    const std::uint32_t order = nodes.at(id).entry.order;
    // clang-format off
    const auto position = std::ranges::lower_bound(list, id, [this, order](std::uint64_t left, std::uint64_t right) {
        const std::uint32_t leftOrder = nodes.at(left).entry.order;
        return leftOrder != order ? leftOrder < order : left < right;
    });
    // clang-format on
    list.insert(position, id);
}

void AccessibilityElements::clear() {
    nodes.clear();
    roots.clear();
}

std::vector<std::uint64_t>& AccessibilityElements::getChildList(std::uint64_t parent) {
    return parent == 0 ? roots : nodes.at(parent).children;
}

AccessibilityElements::Placement AccessibilityElements::place(std::uint64_t id) const {
    const Entry& entry = nodes.at(id).entry;
    math::Vec2 origin{};
    std::optional<math::Rect2D> clip;
    if (entry.element.parent != 0) {
        const Placement parent = place(entry.element.parent);
        origin = parent.content;
        clip = parent.clip;
    }

    const math::Rect2D& bounds = entry.element.bounds;
    const math::Rect2D placed{origin.x + bounds.x, origin.y + bounds.y, bounds.width, bounds.height};
    const math::Rect2D shown = clip ? math::Rect2D::fromMinMax(clip->clamp(placed.getMin()), clip->clamp(placed.getMax())) : placed;
    const math::Vec2 content{placed.x - entry.offset.x, placed.y - entry.offset.y};
    return {.placed = placed, .shown = shown, .content = content, .clip = entry.clipsChildren ? std::optional<math::Rect2D>(shown) : clip};
}

std::uint64_t AccessibilityElements::findAtLocked(std::uint64_t parent, math::Vec2 point) const {
    const std::vector<std::uint64_t>& list = parent == 0 ? roots : nodes.at(parent).children;
    for (auto child = list.rbegin(); child != list.rend(); ++child) {
        if (place(*child).shown.contains(point)) {
            return findAtLocked(*child, point);
        }
    }

    return parent;
}

} // namespace haylen::platform
