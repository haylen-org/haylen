#include "haylen/nodes/ComponentTypes.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/BuiltInName.hpp"

namespace haylen::nodes {

void ComponentTypes::check(const std::shared_ptr<const ComponentType>& type, const Types& others) {
    if (!type || type->getName().empty()) {
        throw std::invalid_argument("A component type needs a name.");
    }

    if (findNamed(others, type->getName()) != others.end()) {
        throw std::invalid_argument("A component type named \"" + std::string(type->getName()) + "\" is registered already.");
    }

    const std::span<const std::string> events = type->getEvents();
    for (auto event = events.begin(); event != events.end(); ++event) {
        if (event->empty() || std::find(events.begin(), event, *event) != event) {
            throw std::invalid_argument(std::format("The component type \"{}\" names the event \"{}\". Give every event a name of its own.", type->getName(), *event));
        }
    }
}

void ComponentTypes::add(std::shared_ptr<const ComponentType> type) {
    check(type, ofEngine);
    type->builtIn = true;
    ofEngine.push_back(type);
    types.push_back(type);
    tellCovered(type->getName());
}

void ComponentTypes::addExtension(std::shared_ptr<const ComponentType> type) {
    check(type, extensions);
    core::BuiltInName::refuse(type->getName());
    extensions.push_back(type);
    types.push_back(type);
    tellCovered(type->getName());
}

void ComponentTypes::remove(const ComponentType& type) {
    const std::string name(type.getName());
    for (Types* held : {&types, &extensions, &ofEngine}) {
        std::erase_if(*held, [&type](const std::shared_ptr<const ComponentType>& entry) { return entry.get() == &type; });
    }

    tellCovered(name);
}

// A type of the engine writes its full name while an added type answers its short one.
void ComponentTypes::tellCovered(std::string_view name) const {
    if (const auto built = findNamed(ofEngine, name); built != ofEngine.end()) {
        (*built)->covered = findNamed(extensions, name) != extensions.end();
    }
}

ComponentTypes::Types::const_iterator ComponentTypes::findNamed(const Types& held, std::string_view name) noexcept {
    return std::ranges::find_if(held, [name](const std::shared_ptr<const ComponentType>& type) { return type->getName() == name; });
}

std::shared_ptr<const ComponentType> ComponentTypes::find(std::string_view name) const {
    const std::optional<std::string_view> full = core::BuiltInName::read(name);
    if (!full) {
        if (const auto added = findNamed(extensions, name); added != extensions.end()) {
            return *added;
        }
    }

    const auto built = findNamed(ofEngine, full.value_or(name));
    return built != ofEngine.end() ? *built : nullptr;
}

void ComponentTypes::setPoolMaker(std::string group, Dimension dimension, PoolMaker maker) {
    poolMakers.insert_or_assign({std::move(group), dimension}, std::move(maker));
}

std::unique_ptr<ComponentPool> ComponentTypes::finishPool(std::string_view group, Dimension dimension, std::unique_ptr<ComponentPool> values) const {
    const auto maker = poolMakers.find({std::string(group), dimension});
    return maker != poolMakers.end() ? maker->second(std::move(values)) : std::move(values);
}

} // namespace haylen::nodes
