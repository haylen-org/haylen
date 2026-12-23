#include "haylen/3d/animation/SkeletonModifiers3D.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/NameSuccession.hpp"

namespace haylen::animation3d {

SkeletonModifiers3D::Entry::Entry(std::string kind, Factory value, core::Lifetime lifetime) : name(std::move(kind)), factory(std::move(value)), owner(std::move(lifetime)) {}

void SkeletonModifiers3D::Entry::disconnect() {
    connected = false;
    factory = {};
}

bool SkeletonModifiers3D::Entry::isConnected() const noexcept {
    return connected && !owner.isEnded();
}

void SkeletonModifiers3D::Entry::setBlocked(bool value) {
    blocked = value;
}

bool SkeletonModifiers3D::Entry::isBlocked() const noexcept {
    return blocked;
}

// A kind whose connection ended leaves the map when a kind of its name comes, so its name is free again.
core::Connection SkeletonModifiers3D::add(std::string name, Factory factory, core::Lifetime owner) {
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
std::shared_ptr<SkeletonModifier3D> SkeletonModifiers3D::make(const core::JsonReader& description) const {
    description.requireObject();
    const core::JsonReader kind = description.at("kind");
    const std::string name = kind.readText();
    const std::shared_ptr<const Entry> entry = find(name);
    if (entry == nullptr) {
        kind.failBecause(std::format("names no kind of skeleton modifier. The kinds are {}.", describeKinds()));
    }

    if (entry->blocked) {
        kind.failBecause("names a kind of skeleton modifier that is blocked.");
    }

    const Factory factory = entry->factory;
    std::shared_ptr<SkeletonModifier3D> modifier = factory(description);
    if (!modifier) {
        throw std::invalid_argument(std::format("The kind of skeleton modifier \"{}\" made no modifier.", name));
    }

    return modifier;
}

bool SkeletonModifiers3D::has(std::string_view name) const {
    return find(name) != nullptr;
}

std::vector<std::string> SkeletonModifiers3D::getKinds() const {
    std::vector<std::string> names;
    for (const auto& [name, entry] : kinds) {
        if (core::NameSuccession::findLiving(entry) != nullptr) {
            names.push_back(name);
        }
    }

    return names;
}

std::string SkeletonModifiers3D::describeKinds() const {
    const std::vector<std::string> names = getKinds();
    std::string text;
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (index > 0) {
            text += index + 1 == names.size() ? " and " : ", ";
        }
        text += "\"" + names[index] + "\"";
    }

    return text;
}

std::shared_ptr<const SkeletonModifiers3D::Entry> SkeletonModifiers3D::find(std::string_view name) const {
    const auto found = kinds.find(name);
    return found == kinds.end() ? nullptr : core::NameSuccession::findLiving(found->second);
}

} // namespace haylen::animation3d
