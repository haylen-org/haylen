// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `7302ee3c9cf7726b477f691b1ee8e5eea77bce5d8191f50114da761d5d56d4fc`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::nodes {

// The client of the service `haylen.nodes.ComponentTypes`, which calls the table of its provider. The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node.
class ComponentTypesClient final {
  public:
    // What a component type holds and when it runs.
    struct Description {
        std::uint32_t type{};
        std::span<const uint32_t> dimensions{};
        std::span<const uint32_t> phases{};
        std::string_view group{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesComponentTypesDescription toC(const Description& value) noexcept {
            HaylenNodesComponentTypesDescription result{};
            result.header.type = HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE;
            result.header.next = value.next;
            result.type = value.type;
            result.dimensions = value.dimensions.data();
            result.dimensionsCount = value.dimensions.size();
            result.phases = value.phases.data();
            result.phasesCount = value.phases.size();
            result.group = haylen::core::ContractValues::toC(value.group);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenNodesComponentTypesDescription& value) noexcept {
            Description result;
            result.type = value.type;
            result.dimensions = value.dimensionsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.dimensions, value.dimensionsCount);
            result.phases = value.phasesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.phases, value.phasesCount);
            result.group = haylen::core::ContractValues::fromC(value.group);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.nodes.ComponentTypes";

    ComponentTypesClient() = default;
    explicit ComponentTypesClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesComponentTypesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, const ComponentTypesClient::Description& description, ComponentTypeClient component, HaylenOwner owner) const {
        const HaylenNodesComponentTypesDescription descriptionValue = ComponentTypesClient::Description::toC(description);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), &descriptionValue, component.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle component) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, component, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenNodesComponentTypesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
