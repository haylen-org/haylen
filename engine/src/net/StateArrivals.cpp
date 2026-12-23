#include "net/StateArrivals.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace haylen::net {

void StateArrivals::apply(const StateLink::Received& received, StateObjects& objects, std::span<const StateLayout> layouts, std::size_t history, bool authority) {
    for (const StateLink::Entry& entry : received.entries) {
        if (entry.kind == StateLink::EntryKind::Removal) {
            applyRemoval(entry, objects);
            continue;
        }

        StateObject* object = place(entry, received, objects, layouts, history);
        if (object == nullptr) {
            continue;
        }

        const std::span<const std::uint32_t> words = std::span(received.words).subspan(entry.words, object->layout->getWordCount());
        if (entry.kind == StateLink::EntryKind::Whole && !authority) {
            applyWhole(entry, *object, received.step, words);
        }

        addState(entry, *object, received.step, words);
    }
}

void StateArrivals::applyRemoval(const StateLink::Entry& entry, StateObjects& objects) {
    StateObject* object = objects.find(entry.id);
    if (object == nullptr) {
        // The state that this player never got may still arrive after its removal.
        const StateObjects::Tombstone* tombstone = objects.findTombstone(entry.id);
        if (tombstone == nullptr || tombstone->step < entry.removalStep) {
            objects.bury(entry.id, tombstone != nullptr ? tombstone->type : std::nullopt, entry.removalStep);
        }

        return;
    }

    if (!object->removal && (object->inherited || object->received.getNewest().step <= entry.removalStep)) {
        object->removal = StateObject::Removal{.step = entry.removalStep, .destroyed = entry.destroyed};
    }
}

StateObject* StateArrivals::place(const StateLink::Entry& entry, const StateLink::Received& received, StateObjects& objects, std::span<const StateLayout> layouts, std::size_t history) {
    StateObject* object = objects.find(entry.id);
    if (object != nullptr && !object->inherited && !object->received.empty() && received.step <= object->received.getNewest().step) {
        return nullptr;
    }

    // An object that comes back after the app heard that it left starts again.
    if (object != nullptr && object->left && entry.kind == StateLink::EntryKind::Whole && received.step > object->removal->step) {
        objects.remove(entry.id, object->removal->step);
        object = nullptr;
    }

    if (object != nullptr) {
        return object;
    }

    const StateObjects::Tombstone* tombstone = objects.findTombstone(entry.id);
    if (entry.kind != StateLink::EntryKind::Whole || (tombstone != nullptr && received.step <= tombstone->step)) {
        return nullptr;
    }

    return &objects.add(entry.id, entry.type, layouts[entry.type], history);
}

void StateArrivals::applyWhole(const StateLink::Entry& entry, StateObject& object, std::uint64_t step, std::span<const std::uint32_t> words) {
    if (object.removal && step > object.removal->step) {
        object.removal.reset();
    }

    const bool created = object.received.empty();
    if (created || object.ownership != entry.ownership || object.owner != entry.owner) {
        object.ownerChanged = object.shown;
        object.changeOwner(entry.owner, entry.ownership);

        // An owner starts from the values that the authority gave it.
        object.words.assign(words.begin(), words.end());
    }
}

void StateArrivals::addState(const StateLink::Entry& entry, StateObject& object, std::uint64_t step, std::span<const std::uint32_t> words) {
    StateTimeline& received = object.received;
    if (object.inherited) {
        received.clear();
        object.inherited = false;
        object.viewedStep = StateObject::kNothingViewed;
    }

    std::uint64_t heldUntil = step;
    if (!received.empty()) {
        // An object that rested moved only from the step that the packet names, or right before this one when it names none.
        const StateTimeline::Record& before = received.getNewest();
        const std::uint64_t awake = std::clamp<std::uint64_t>(entry.awakeFor.value_or(1), 1, step);
        heldUntil = before.resting ? std::max(before.step, step - awake) : before.step;
    }

    received.add({.step = step, .heldUntil = heldUntil, .resting = entry.resting}, words);
}

} // namespace haylen::net
