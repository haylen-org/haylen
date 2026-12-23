#include "haylen/core/MotionRegistry.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

namespace haylen::core {

MotionRegistry::Id MotionRegistry::add(std::string name, Factory factory, Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A motion needs a name.");
    }

    if (!factory) {
        throw std::invalid_argument(std::format("The motion \"{}\" needs a function that makes its shape.", name));
    }

    const std::optional<Id> id = motions.add(name, std::move(factory), std::move(owner));
    if (!id) {
        throw std::invalid_argument(std::format("A motion named \"{}\" was already added. Give the motion another name.", name));
    }

    return *id;
}

void MotionRegistry::remove(std::string_view name) {
    if (!motions.remove(name)) {
        throw std::invalid_argument(std::format("No motion named \"{}\" was added.", name));
    }
}

bool MotionRegistry::remove(Id id) {
    return motions.remove(id);
}

std::shared_ptr<TweenMotion> MotionRegistry::make(std::string_view name, const Variant& parameters) const {
    const Factory* found = motions.find(name);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("There is no motion named \"{}\". Add the plugin that provides it, or add the motion first.", name));
    }

    std::shared_ptr<TweenMotion::Shape> shape = (*found)(parameters);
    if (!shape) {
        throw std::invalid_argument(std::format("The motion \"{}\" made no shape.", name));
    }

    return TweenMotion::custom(std::move(shape));
}

void MotionRegistry::clear() noexcept {
    motions.clear();
}

} // namespace haylen::core
