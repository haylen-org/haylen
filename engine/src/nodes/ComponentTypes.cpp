#include "haylen/nodes/ComponentTypes.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace haylen::nodes {

void ComponentTypes::add(std::shared_ptr<const ComponentType> type) {
    if (!type || type->getName().empty()) {
        throw std::invalid_argument("A component type needs a name.");
    }

    if (find(type->getName())) {
        throw std::invalid_argument("A component type named \"" + std::string(type->getName()) + "\" is registered already.");
    }

    const std::span<const std::string> events = type->getEvents();
    for (auto event = events.begin(); event != events.end(); ++event) {
        if (event->empty() || std::find(events.begin(), event, *event) != event) {
            throw std::invalid_argument(std::format("The component type \"{}\" names the event \"{}\". Give every event a name of its own.", type->getName(), *event));
        }
    }

    types.push_back(std::move(type));
}

void ComponentTypes::remove(const ComponentType& type) {
    std::erase_if(types, [&type](const std::shared_ptr<const ComponentType>& held) { return held.get() == &type; });
}

std::shared_ptr<const ComponentType> ComponentTypes::find(std::string_view name) const {
    for (const std::shared_ptr<const ComponentType>& type : types) {
        if (type->getName() == name) {
            return type;
        }
    }

    return nullptr;
}

} // namespace haylen::nodes
