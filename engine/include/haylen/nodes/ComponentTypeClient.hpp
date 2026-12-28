// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `4091dabb8dd6b2eb08604f89a7799139433a197c28a1aeca2fd712528c7284ac`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::nodes {

// The client of the interface `haylen.nodes.ComponentType`, which calls the table of its provider. A component type that a plugin adds, such as a spinner or a health bar, whose components each hold an object of the registered type of its values, which the type makes and destroys and whose properties the engine reads and writes through the accessors of that type. The object of the type stays usable until it destroyed the last component it made, which a tree outside a world keeps until the tree goes.
class ComponentTypeClient final {
  public:
    // What the engine tells of a component that a type makes.
    struct Component {
        static constexpr std::uint64_t kType = HAYLEN_NODES_COMPONENT_TYPE_COMPONENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.ComponentType.Component";

        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesComponentTypeComponent toC(const Component& value) noexcept {
            HaylenNodesComponentTypeComponent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Component fromC(const HaylenNodesComponentTypeComponent& value) noexcept {
            Component result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    // The components of one tree that a phase runs, those whose nodes are on in the hierarchy, in the order of the components of the type in the tree.
    struct Batch {
        static constexpr std::uint64_t kType = HAYLEN_NODES_COMPONENT_TYPE_BATCH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.ComponentType.Batch";

        float seconds{};
        std::span<const HaylenInstance> components{};
        std::span<const HaylenInstance> nodes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesComponentTypeBatch toC(const Batch& value) noexcept {
            HaylenNodesComponentTypeBatch result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.seconds = value.seconds;
            result.components = value.components.data();
            result.componentsCount = value.components.size();
            result.nodes = value.nodes.data();
            result.nodesCount = value.nodes.size();
            return result;
        }
        [[nodiscard]] static Batch fromC(const HaylenNodesComponentTypeBatch& value) noexcept {
            Batch result;
            result.seconds = value.seconds;
            result.components = value.componentsCount == 0 ? std::span<const HaylenInstance>() : std::span<const HaylenInstance>(value.components, value.componentsCount);
            result.nodes = value.nodesCount == 0 ? std::span<const HaylenInstance>() : std::span<const HaylenInstance>(value.nodes, value.nodesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.nodes.ComponentType";

    ComponentTypeClient() = default;
    explicit ComponentTypeClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesComponentTypeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->create == nullptr) {
            return "the function \"create\"";
        }
        if (table->run == nullptr) {
            return "the function \"run\"";
        }
        return {};
    }

    [[nodiscard]] HaylenInstance create(const ComponentTypeClient::Component& options) const {
        const HaylenNodesComponentTypeComponent optionsValue = ComponentTypeClient::Component::toC(options);
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void destroy(HaylenInstance component) const noexcept {
        if (table->destroy == nullptr) {
            return;
        }
        table->destroy(self, component);
    }

    void run(Phase phase, const ComponentTypeClient::Batch& batch) const {
        const HaylenNodesComponentTypeBatch batchValue = ComponentTypeClient::Batch::toC(batch);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->run(self, static_cast<std::uint32_t>(phase), &batchValue, failure.getError());
        failure.check(code, kName, "run");
    }

    [[nodiscard]] bool isAnimating(std::span<const HaylenInstance> components) const noexcept {
        if (table->isAnimating == nullptr) {
            return false;
        }
        return table->isAnimating(self, components.data(), components.size());
    }

  private:
    const HaylenNodesComponentTypeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
