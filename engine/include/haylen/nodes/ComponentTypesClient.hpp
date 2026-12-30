// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `0e02b74c8ebbe5708f9ee4ea58f175ea8831ef3694a0994880ffaba0231ffd91`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::nodes {

// The client of the service `haylen.nodes.ComponentTypes`, which calls the table of its provider. The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node.
class ComponentTypesClient final {
  public:
    // What a component type holds and when it runs.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.ComponentTypes.Description";

        std::uint32_t type{};
        std::span<const uint32_t> dimensions{};
        std::span<const uint32_t> phases{};
        std::string_view group{};
        std::span<const HaylenString> events{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesComponentTypesDescription toC(const Description& value) noexcept {
            HaylenNodesComponentTypesDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = value.type;
            result.dimensions = value.dimensions.data();
            result.dimensionsCount = value.dimensions.size();
            result.phases = value.phases.data();
            result.phasesCount = value.phases.size();
            result.group = haylen::core::ContractValues::toC(value.group);
            result.events = value.events.data();
            result.eventsCount = value.events.size();
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenNodesComponentTypesDescription& value) noexcept {
            Description result;
            result.type = value.type;
            result.dimensions = value.dimensionsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.dimensions, value.dimensionsCount);
            result.phases = value.phasesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.phases, value.phasesCount);
            result.group = haylen::core::ContractValues::fromC(value.group);
            result.events = value.eventsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.events, value.eventsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // An event that the components of a type tell.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_NODES_COMPONENT_TYPES_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.ComponentTypes.Event";

        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesComponentTypesEvent toC(const Event& value) noexcept {
            HaylenNodesComponentTypesEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenNodesComponentTypesEvent& value) noexcept {
            Event result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    // A component type that nodes take now.
    struct TypeEntry {
        static constexpr std::uint64_t kType = HAYLEN_NODES_COMPONENT_TYPES_TYPE_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.ComponentTypes.TypeEntry";

        std::string_view name{};
        std::uint32_t type{};
        std::span<const uint32_t> dimensions{};
        std::string_view group{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesComponentTypesTypeEntry toC(const TypeEntry& value) noexcept {
            HaylenNodesComponentTypesTypeEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.type = value.type;
            result.dimensions = value.dimensions.data();
            result.dimensionsCount = value.dimensions.size();
            result.group = haylen::core::ContractValues::toC(value.group);
            return result;
        }
        [[nodiscard]] static TypeEntry fromC(const HaylenNodesComponentTypesTypeEntry& value) noexcept {
            TypeEntry result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.type = value.type;
            result.dimensions = value.dimensionsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.dimensions, value.dimensionsCount);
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

    HaylenHandle add(std::string_view name, const ComponentTypesClient::Description& description, ComponentTypeClient component, HaylenOwner owner) const {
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

    void emit(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, const haylen::core::Variant& value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->emit(self, tree, node, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(event), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "emit");
    }

    void getEvents(std::string_view type, HaylenSink events) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getEvents(self, haylen::core::ContractValues::toC(type), events, failure.getError());
        failure.check(code, kName, "getEvents");
    }

    void listTypes(HaylenSink types) const {
        if (table->listTypes == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The service lists no component types.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listTypes(self, types, failure.getError());
        failure.check(code, kName, "listTypes");
    }

  private:
    const HaylenNodesComponentTypesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
