#include "haylen/nodes/ComponentEvents.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes {

void ComponentEvents::require(const ComponentType& type, std::string_view event) {
    const std::span<const std::string> names = type.getEvents();
    if (std::ranges::find(names, event) == names.end()) {
        refuse(type, event);
    }
}

void ComponentEvents::refuse(const ComponentType& type, std::string_view event) {
    const std::span<const std::string> names = type.getEvents();
    if (names.empty()) {
        throw std::invalid_argument(std::format("The \"{}\" component has no event \"{}\", since its type names no events.", type.getName(), event));
    }

    std::string known;
    for (const std::string& name : names) {
        known += std::format("{}\"{}\"", known.empty() ? "" : ", ", name);
    }

    throw std::invalid_argument(std::format("The \"{}\" component has no event \"{}\". Listen to one of {}.", type.getName(), event, known));
}

} // namespace haylen::nodes
