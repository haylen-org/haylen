#include "haylen/core/MotionRegistry.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::core {

// The motions whose owners ended leave as a motion is added, so a name that an ended owner held is free again.
void MotionRegistry::add(std::string name, Factory factory, Lifetime owner) {
    std::erase_if(motions, [](const auto& entry) { return entry.second.owner.isEnded(); });
    if (name.empty()) {
        throw std::invalid_argument("A motion needs a name.");
    }

    if (!factory) {
        throw std::invalid_argument(std::format("The motion \"{}\" needs a function that makes its shape.", name));
    }

    if (motions.contains(name)) {
        throw std::invalid_argument(std::format("A motion named \"{}\" was already added. Give the motion another name.", name));
    }

    motions.emplace(std::move(name), Entry{.factory = std::move(factory), .owner = std::move(owner)});
}

void MotionRegistry::remove(std::string_view name) {
    const auto found = motions.find(name);
    if (found == motions.end() || found->second.owner.isEnded()) {
        throw std::invalid_argument(std::format("No motion named \"{}\" was added.", name));
    }

    motions.erase(found);
}

std::shared_ptr<TweenMotion> MotionRegistry::make(std::string_view name, const Variant& parameters) const {
    const auto found = motions.find(name);
    if (found == motions.end() || found->second.owner.isEnded()) {
        throw std::invalid_argument(std::format("There is no motion named \"{}\". Add the plugin that provides it, or add the motion first.", name));
    }

    std::shared_ptr<TweenMotion::Shape> shape = found->second.factory(parameters);
    if (!shape) {
        throw std::invalid_argument(std::format("The motion \"{}\" made no shape.", name));
    }

    return TweenMotion::custom(std::move(shape));
}

void MotionRegistry::clear() noexcept {
    motions.clear();
}

} // namespace haylen::core
