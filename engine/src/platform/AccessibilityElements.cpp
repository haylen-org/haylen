#include "platform/AccessibilityElements.hpp"

#include <algorithm>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonNumber.hpp"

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
    return {.changed = changed, .removed = removed, .replaces = update.replaces, .structureChanged = structureChanged, .focused = focused};
}

std::optional<AccessibilityElements::Entry> AccessibilityElements::find(std::uint64_t id) const {
    const std::scoped_lock lock(mutex);
    const auto found = nodes.find(id);
    if (found == nodes.end()) {
        return std::nullopt;
    }

    return found->second.entry;
}

std::optional<math::Rect> AccessibilityElements::getScreenBounds(std::uint64_t id) const {
    const std::scoped_lock lock(mutex);
    if (!nodes.contains(id)) {
        return std::nullopt;
    }

    return place(id).shown;
}

std::optional<math::Rect> AccessibilityElements::getScreenBox(std::uint64_t id) const {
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

std::string AccessibilityElements::write(const Changes& changes) const {
    const std::scoped_lock lock(mutex);
    core::Json json{{"replaces", changes.replaces}, {"focused", changes.focused}, {"removed", std::vector<std::uint64_t>(changes.removed.begin(), changes.removed.end())}, {"elements", core::Json::array()}};
    for (const std::uint64_t id : changes.changed) {
        const Entry& entry = nodes.at(id).entry;
        core::Json element = entry.element.toJson();
        element["order"] = entry.order;
        element["offset"] = {core::JsonNumber::fromFloat(entry.offset.x), core::JsonNumber::fromFloat(entry.offset.y)};
        element["clipsChildren"] = entry.clipsChildren;
        json["elements"].push_back(std::move(element));
    }

    return json.dump(-1, ' ', false, core::Json::error_handler_t::replace);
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
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes only the actions that focus, activate, increment and decrement an element.");
    }

    if (element.live != AccessibilityClient::Live::Off) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no element that tells its changes as a live region. Announce the change instead.");
    }

    if (!element.graphemes.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no text that a reader moves through by character.");
    }

    static_cast<void>(fromContract(element.role));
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

    entry.element.id = element.id;
    entry.element.parent = element.parent;
    entry.element.bounds = element.bounds;
    entry.element.role = fromContract(element.role);
    entry.element.label.assign(element.label);
    entry.element.value.assign(element.value);
    entry.element.hint.assign(element.hint);
    entry.element.states = static_cast<std::uint8_t>(element.states & kStates);
    entry.element.actions = static_cast<std::uint8_t>(element.actions);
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
    std::optional<math::Rect> clip;
    if (entry.element.parent != 0) {
        const Placement parent = place(entry.element.parent);
        origin = parent.content;
        clip = parent.clip;
    }

    const math::Rect& bounds = entry.element.bounds;
    const math::Rect placed{origin.x + bounds.x, origin.y + bounds.y, bounds.width, bounds.height};
    const math::Rect shown = clip ? math::Rect::fromMinMax(clip->clamp(placed.getMin()), clip->clamp(placed.getMax())) : placed;
    const math::Vec2 content{placed.x - entry.offset.x, placed.y - entry.offset.y};
    return {.placed = placed, .shown = shown, .content = content, .clip = entry.clipsChildren ? std::optional<math::Rect>(shown) : clip};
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
