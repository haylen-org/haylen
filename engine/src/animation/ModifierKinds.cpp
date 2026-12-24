#include "haylen/animation/ModifierKinds.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/NameSuccession.hpp"

namespace haylen::animation {

ModifierKinds::Entry::Entry(std::string kind, Factory value, core::Lifetime lifetime) : name(std::move(kind)), factory(std::move(value)), owner(std::move(lifetime)) {}

void ModifierKinds::Entry::disconnect() {
    connected = false;
    factory = {};
}

bool ModifierKinds::Entry::isConnected() const noexcept {
    return connected && !owner.isEnded();
}

void ModifierKinds::Entry::setBlocked(bool value) {
    blocked = value;
}

bool ModifierKinds::Entry::isBlocked() const noexcept {
    return blocked;
}

// A kind whose connection ended leaves the map when a kind of its name comes, so its name is free again.
core::Connection ModifierKinds::add(std::string name, Factory factory, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A kind of skeleton modifier needs a name.");
    }

    if (!factory) {
        throw std::invalid_argument(std::format("The kind of skeleton modifier \"{}\" needs a function that makes its modifiers.", name));
    }

    const auto entry = std::make_shared<Entry>(std::move(name), std::move(factory), std::move(owner));
    if (!core::NameSuccession::join(kinds, entry)) {
        throw std::invalid_argument(std::format("The kind of skeleton modifier \"{}\" exists already. Give the kind another name.", entry->name));
    }

    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

// The function runs from a copy, so a kind that its own function removes still makes the modifier it was asked for.
std::shared_ptr<void> ModifierKinds::make(const core::JsonReader& description) const {
    description.requireObject();
    const core::JsonReader kind = description.at("kind");
    const std::string name = kind.readText();
    const std::shared_ptr<const Entry> entry = find(name);
    if (entry == nullptr) {
        kind.failBecause(std::format("names no kind of skeleton modifier. {}", describe()));
    }

    if (entry->blocked) {
        kind.failBecause("names a kind of skeleton modifier that is blocked.");
    }

    const Factory factory = entry->factory;
    std::shared_ptr<void> modifier = factory(description);
    if (!modifier) {
        throw std::invalid_argument(std::format("The kind of skeleton modifier \"{}\" made no modifier.", name));
    }

    return modifier;
}

bool ModifierKinds::has(std::string_view name) const {
    return find(name) != nullptr;
}

std::vector<std::string> ModifierKinds::getNames() const {
    std::vector<std::string> names;
    for (const auto& [name, entry] : kinds) {
        if (core::NameSuccession::findLiving(entry) != nullptr) {
            names.push_back(name);
        }
    }

    return names;
}

std::string ModifierKinds::describe() const {
    const std::vector<std::string> names = getNames();
    if (names.empty()) {
        return "The app and its plugins added none.";
    }

    std::string text;
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (index > 0) {
            text += index + 1 == names.size() ? " and " : ", ";
        }
        text += "\"" + names[index] + "\"";
    }

    return "The kinds are " + text + ".";
}

std::shared_ptr<const ModifierKinds::Entry> ModifierKinds::find(std::string_view name) const {
    const auto found = kinds.find(name);
    return found == kinds.end() ? nullptr : core::NameSuccession::findLiving(found->second);
}

} // namespace haylen::animation
