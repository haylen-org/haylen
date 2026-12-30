#include "haylen/input/Recognizers.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Names.hpp"

namespace haylen::input {

Recognizers::Recognizers() {
    gestures.reserve(Gesture::kFrameRoom);
    emitted.reserve(Gesture::kFrameRoom);
}

core::Connection Recognizers::add(Recognizer recognizer, std::span<const std::string_view> types, core::Lifetime owner) {
    prune();
    auto entry = std::make_shared<Entry>();
    for (const std::string_view type : types) {
        if (!isWord(type)) {
            throw std::invalid_argument("The type of a gesture must be a word in camel case, such as \"circle\", not \"" + std::string(type) + "\".");
        }

        if (isTaken(type) || std::ranges::find(entry->types, type) != entry->types.end()) {
            throw std::invalid_argument("The gesture type \"" + std::string(type) + "\" belongs to another recognizer already.");
        }

        entry->types.push_back(core::Names::getText(core::Names::intern(type)));
    }

    if (entry->types.empty()) {
        throw std::invalid_argument("A recognizer names at least one type of gesture that it emits.");
    }

    entry->recognizer = std::move(recognizer);
    entry->owner = std::move(owner);
    for (const std::shared_ptr<Entry>& held : entries) {
        if (std::ranges::any_of(held->types, [&entry](std::string_view type) { return std::ranges::find(entry->types, type) != entry->types.end(); })) {
            std::erase_if(held->successors, [](const std::weak_ptr<Entry>& successor) { return successor.expired(); });
            held->successors.push_back(entry);
        }
    }

    entries.push_back(entry);
    return core::Connection(entry);
}

bool Recognizers::Entry::isReplaced() const noexcept {
    // clang-format off
    return std::ranges::any_of(successors, [](const std::weak_ptr<Entry>& successor) {
        const std::shared_ptr<Entry> held = successor.lock();
        return held != nullptr && held->isConnected();
    });
    // clang-format on
}

// The type of an emitted gesture lasts as long as the process, so a gesture outlives the recognizer that emitted it.
void Recognizers::emit(const Gesture& gesture) {
    const std::string_view type = findType(gesture.type);
    if (type.empty()) {
        throw std::invalid_argument("No recognizer emits gestures of the type \"" + std::string(gesture.type) + "\". Add a recognizer that names it first.");
    }

    Gesture kept = gesture;
    kept.type = type;
    emitted.push_back(kept);
}

// A recognizer that one of them adds while they run starts in the next frame.
void Recognizers::update(const Input& input) {
    prune();
    cancelled = false;
    const std::size_t count = entries.size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<Entry> entry = entries[index];
        if (!entry->isConnected() || entry->isBlocked() || entry->isReplaced()) {
            continue;
        }

        try {
            entry->recognizer.update(input);
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    std::swap(gestures, emitted);
    emitted.clear();
}

std::vector<std::exception_ptr> Recognizers::takeFailures() noexcept {
    return failures.take();
}

// A recognizer that fails to cancel keeps the failure for `takeFailures`, as one that fails to update does.
void Recognizers::cancel() noexcept {
    if (std::exchange(cancelled, true)) {
        return;
    }

    const std::size_t count = entries.size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<Entry> entry = entries[index];
        if (!entry->isConnected() || !entry->recognizer.cancel) {
            continue;
        }

        try {
            entry->recognizer.cancel();
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    emitted.clear();
}

void Recognizers::clear() noexcept {
    entries.clear();
    gestures.clear();
    emitted.clear();
}

std::string_view Recognizers::findType(std::string_view type) const noexcept {
    for (const std::shared_ptr<Entry>& entry : entries) {
        const auto found = std::ranges::find(entry->types, type);
        if (found != entry->types.end() && entry->isConnected()) {
            return *found;
        }
    }

    return {};
}

bool Recognizers::isTaken(std::string_view type) const noexcept {
    // clang-format off
    return std::ranges::any_of(entries, [type](const std::shared_ptr<Entry>& entry) {
        return !entry->owner.isRetiring() && entry->isConnected() && std::ranges::find(entry->types, type) != entry->types.end();
    });
    // clang-format on
}

bool Recognizers::isWord(std::string_view type) noexcept {
    const auto isLetterOrDigit = [](char character) { return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9'); };
    return !type.empty() && type.front() >= 'a' && type.front() <= 'z' && std::ranges::all_of(type, isLetterOrDigit);
}

// The recognizers that ended leave before the recognizers run, never while the list is walked.
void Recognizers::prune() {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
}

} // namespace haylen::input
