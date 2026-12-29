#include "haylen/nodes/ComponentType.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PropertyJson.hpp"

namespace haylen::nodes {

void ComponentType::startPhase(Phase, float) const {}

void ComponentType::finishPhase(Phase, float) const {}

std::string ComponentType::getKey() const {
    return covered ? core::BuiltInName::write(getName()) : std::string(getName());
}

core::Json::const_iterator ComponentType::findIn(const core::Json& components) const {
    const auto named = components.find(getKey());
    return named != components.end() || covered ? named : components.find(core::BuiltInName::write(getName()));
}

std::vector<ComponentType::Asset> ComponentType::getAssets(const core::Json& options) const {
    std::vector<Asset> assets;
    for (const auto& [name, value] : options.items()) {
        const core::TypeDescriptor::Property* property = values.findProperty(name);
        if (property != nullptr && property->getFlags().asset && value.is_string()) {
            assets.push_back({.path = value.get<std::string>()});
        }
    }

    return assets;
}

core::Connection ComponentType::listen(const Component& component, std::string_view event, ComponentEvents::Slot slot, ComponentEvents::Options options) const {
    return component.getNode().getTree().getComponents().listen(component.getNode(), *this, event, std::move(slot), std::move(options));
}

bool ComponentType::takeOver(ComponentType&) {
    return false;
}

void ComponentType::readOptions(void* object, const core::Json& options) const {
    for (const auto& [name, value] : options.items()) {
        if (const core::TypeDescriptor::Property* property = values.findProperty(name)) {
            values.write(object, *property, PropertyJson::read(getName(), *property, value));
        }
    }
}

bool ComponentType::runsIn(Phase phase) const noexcept {
    const std::span<const Phase> phases = getPhases();
    return std::ranges::find(phases, phase) != phases.end();
}

bool ComponentType::supports(Dimension dimension) const noexcept {
    const std::span<const Dimension> dimensions = getDimensions();
    return std::ranges::find(dimensions, dimension) != dimensions.end();
}

} // namespace haylen::nodes
