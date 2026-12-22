#include "haylen/input/Triggers.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::input {

std::uint64_t Triggers::add(std::string name, Trigger trigger, core::Lifetime owner) {
    if (!isAddedName(name)) {
        throw std::invalid_argument(std::format("The trigger \"{}\" needs a name of the id of its plugin and a word, such as \"fighting.charge\", so it never takes the name of a trigger of the engine.", name));
    }

    prune();
    if (find(name) != nullptr) {
        throw std::invalid_argument(std::format("Another plugin added the trigger \"{}\". Give the trigger a name of its own plugin.", name));
    }

    const std::uint64_t id = next++;
    entries.push_back({.id = id, .name = std::move(name), .trigger = std::move(trigger), .owner = std::move(owner)});
    return id;
}

void Triggers::remove(std::uint64_t trigger) noexcept {
    std::erase_if(entries, [trigger](const Entry& entry) { return entry.id == trigger; });
}

bool Triggers::contains(std::uint64_t trigger) const noexcept {
    return std::ranges::any_of(entries, [trigger](const Entry& entry) { return entry.id == trigger && !entry.owner.isEnded(); });
}

const Triggers::Trigger* Triggers::find(std::string_view name) const noexcept {
    for (const Entry& entry : entries) {
        if (entry.name == name && !entry.owner.isEnded()) {
            return &entry.trigger;
        }
    }

    return nullptr;
}

// The word after the last dot starts with a lowercase letter, and the id in front of it is not empty.
bool Triggers::isAddedName(std::string_view name) noexcept {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size()) {
        return false;
    }

    const std::string_view word = name.substr(dot + 1);
    const auto alphanumeric = [](char character) { return std::isalnum(static_cast<unsigned char>(character)) != 0; };
    return std::islower(static_cast<unsigned char>(word.front())) != 0 && std::ranges::all_of(word, alphanumeric);
}

void Triggers::clear() noexcept {
    entries.clear();
}

void Triggers::prune() noexcept {
    std::erase_if(entries, [](const Entry& entry) { return entry.owner.isEnded(); });
}

} // namespace haylen::input
