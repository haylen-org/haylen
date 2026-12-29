// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `4d347f57d7be6444e905c63f88d440b1e2286dae9bb5ab37dd1556157d441ebe`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/NodeEvent.hpp"

namespace haylen::nodes {

// The client of the service `haylen.nodes.Trees`, which calls the table of its provider. The trees of nodes of the worlds of the engine, whose nodes a plugin makes, finds, moves and destroys as an app does. A tree is named by its key, which `getTree` of `haylen.scenes.Scenes` and of `haylen.nodes.Worlds` answers and which the property `tree` of the registered types `Node2D` and `Node3D` holds, and a node by its key in the tree, the property `key` of those types, where 0 names no node. A key never names another node, so the key of a node that is gone fails with `stale` and one that the tree never gave with `notFound`. What a node is, such as its name, its position and whether it is on, are the properties of its registered type, which `haylen.core.Types` reads and writes on the object of `getNode`.
class TreesClient final {
  public:
    // One node of a list.
    struct Entry {
        static constexpr std::uint64_t kType = HAYLEN_NODES_TREES_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Trees.Entry";

        std::uint64_t node{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesTreesEntry toC(const Entry& value) noexcept {
            HaylenNodesTreesEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.node = value.node;
            return result;
        }
        [[nodiscard]] static Entry fromC(const HaylenNodesTreesEntry& value) noexcept {
            Entry result;
            result.node = value.node;
            result.next = value.header.next;
            return result;
        }
    };

    // One tag of a node.
    struct Tag {
        static constexpr std::uint64_t kType = HAYLEN_NODES_TREES_TAG_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Trees.Tag";

        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesTreesTag toC(const Tag& value) noexcept {
            HaylenNodesTreesTag result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static Tag fromC(const HaylenNodesTreesTag& value) noexcept {
            Tag result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    // One component of a node.
    struct Component {
        static constexpr std::uint64_t kType = HAYLEN_NODES_TREES_COMPONENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Trees.Component";

        std::string_view type{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesTreesComponent toC(const Component& value) noexcept {
            HaylenNodesTreesComponent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = haylen::core::ContractValues::toC(value.type);
            return result;
        }
        [[nodiscard]] static Component fromC(const HaylenNodesTreesComponent& value) noexcept {
            Component result;
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.next = value.header.next;
            return result;
        }
    };

    // Where a node goes.
    struct ParentOptions {
        static constexpr std::uint64_t kType = HAYLEN_NODES_TREES_PARENT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Trees.ParentOptions";

        std::uint64_t parent{};
        bool keepWorld{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesTreesParentOptions toC(const ParentOptions& value) noexcept {
            HaylenNodesTreesParentOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.parent = value.parent;
            result.keepWorld = value.keepWorld;
            return result;
        }
        [[nodiscard]] static ParentOptions fromC(const HaylenNodesTreesParentOptions& value) noexcept {
            ParentOptions result;
            result.parent = value.parent;
            result.keepWorld = value.keepWorld;
            result.next = value.header.next;
            return result;
        }
    };

    // What a listener of a node hears.
    struct Heard {
        static constexpr std::uint64_t kType = HAYLEN_NODES_TREES_HEARD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Trees.Heard";

        std::uint64_t tree{};
        std::uint64_t node{};
        NodeEvent event{};
        std::uint64_t subject{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesTreesHeard toC(const Heard& value) noexcept {
            HaylenNodesTreesHeard result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tree = value.tree;
            result.node = value.node;
            result.event = static_cast<std::uint32_t>(value.event);
            result.subject = value.subject;
            return result;
        }
        [[nodiscard]] static Heard fromC(const HaylenNodesTreesHeard& value) noexcept {
            Heard result;
            result.tree = value.tree;
            result.node = value.node;
            result.event = static_cast<NodeEvent>(value.event);
            result.subject = value.subject;
            result.next = value.header.next;
            return result;
        }
    };

    // What a listener of a component hears.
    struct Told {
        static constexpr std::uint64_t kType = HAYLEN_NODES_TREES_TOLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Trees.Told";

        std::uint64_t tree{};
        std::uint64_t node{};
        std::string_view type{};
        std::string_view event{};
        haylen::core::Variant value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesTreesTold toC(const Told& value) {
            HaylenNodesTreesTold result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tree = value.tree;
            result.node = value.node;
            result.type = haylen::core::ContractValues::toC(value.type);
            result.event = haylen::core::ContractValues::toC(value.event);
            result.value = haylen::core::ContractValues::toC(value.value);
            return result;
        }
        [[nodiscard]] static Told fromC(const HaylenNodesTreesTold& value) {
            Told result;
            result.tree = value.tree;
            result.node = value.node;
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.event = haylen::core::ContractValues::fromC(value.event);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.nodes.Trees";

    TreesClient() = default;
    explicit TreesClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesTreesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint64_t add(std::uint64_t tree, std::uint64_t parent, std::string_view name) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, tree, parent, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    [[nodiscard]] std::uint64_t load(std::uint64_t tree, std::uint64_t parent, const haylen::core::Variant& description) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, tree, parent, haylen::core::ContractValues::toC(description), &result, failure.getError());
        failure.check(code, kName, "load");
        return result;
    }

    [[nodiscard]] haylen::core::Variant save(std::uint64_t tree, std::uint64_t node) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "save");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::uint64_t clone(std::uint64_t tree, std::uint64_t node, std::uint64_t parent) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clone(self, tree, node, parent, &result, failure.getError());
        failure.check(code, kName, "clone");
        return result;
    }

    void setParent(std::uint64_t tree, std::uint64_t node, const TreesClient::ParentOptions& options) const {
        const HaylenNodesTreesParentOptions optionsValue = TreesClient::ParentOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setParent(self, tree, node, &optionsValue, failure.getError());
        failure.check(code, kName, "setParent");
    }

    void destroy(std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->destroy(self, tree, node, failure.getError());
        failure.check(code, kName, "destroy");
    }

    void clear(std::uint64_t tree) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, tree, failure.getError());
        failure.check(code, kName, "clear");
    }

    [[nodiscard]] std::uint64_t find(std::uint64_t tree, std::uint64_t from, std::string_view path) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, tree, from, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "find");
        return result;
    }

    [[nodiscard]] std::uint64_t getParent(std::uint64_t tree, std::uint64_t node) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getParent(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "getParent");
        return result;
    }

    void getChildren(std::uint64_t tree, std::uint64_t node, HaylenSink children) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getChildren(self, tree, node, children, failure.getError());
        failure.check(code, kName, "getChildren");
    }

    [[nodiscard]] std::uint64_t getSize(std::uint64_t tree) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSize(self, tree, &result, failure.getError());
        failure.check(code, kName, "getSize");
        return result;
    }

    void addTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addTag(self, tree, node, haylen::core::ContractValues::toC(tag), failure.getError());
        failure.check(code, kName, "addTag");
    }

    void removeTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeTag(self, tree, node, haylen::core::ContractValues::toC(tag), failure.getError());
        failure.check(code, kName, "removeTag");
    }

    void getTags(std::uint64_t tree, std::uint64_t node, HaylenSink tags) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTags(self, tree, node, tags, failure.getError());
        failure.check(code, kName, "getTags");
    }

    void findTagged(std::uint64_t tree, std::string_view tag, HaylenSink nodes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findTagged(self, tree, haylen::core::ContractValues::toC(tag), nodes, failure.getError());
        failure.check(code, kName, "findTagged");
    }

    [[nodiscard]] HaylenInstance getNode(std::uint64_t tree, std::uint64_t node) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNode(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "getNode");
        return result;
    }

    void writeTransforms(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->writeTransforms(self, tree, nodes.data(), nodes.size(), values, failure.getError());
        failure.check(code, kName, "writeTransforms");
    }

    void readWorldTransforms(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readWorldTransforms(self, tree, nodes.data(), nodes.size(), values, failure.getError());
        failure.check(code, kName, "readWorldTransforms");
    }

    void update(std::uint64_t tree) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, tree, failure.getError());
        failure.check(code, kName, "update");
    }

    void resetInterpolation(std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resetInterpolation(self, tree, node, failure.getError());
        failure.check(code, kName, "resetInterpolation");
    }

    void addComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, const haylen::core::Variant& options) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addComponent(self, tree, node, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(options), failure.getError());
        failure.check(code, kName, "addComponent");
    }

    void removeComponent(std::uint64_t tree, std::uint64_t node, std::string_view type) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeComponent(self, tree, node, haylen::core::ContractValues::toC(type), failure.getError());
        failure.check(code, kName, "removeComponent");
    }

    void getComponents(std::uint64_t tree, std::uint64_t node, HaylenSink components) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getComponents(self, tree, node, components, failure.getError());
        failure.check(code, kName, "getComponents");
    }

    [[nodiscard]] haylen::core::Variant getComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getComponentProperty(self, tree, node, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(property), &result, failure.getError());
        failure.check(code, kName, "getComponentProperty");
        return haylen::core::ContractValues::fromC(result);
    }

    void setComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property, const haylen::core::Variant& value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setComponentProperty(self, tree, node, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(property), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setComponentProperty");
    }

    void setProcessMode(std::uint64_t tree, haylen::core::ProcessMode mode) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setProcessMode(self, tree, static_cast<std::uint32_t>(mode), failure.getError());
        failure.check(code, kName, "setProcessMode");
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(std::uint64_t tree) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getProcessMode(self, tree, &result, failure.getError());
        failure.check(code, kName, "getProcessMode");
        return static_cast<haylen::core::ProcessMode>(result);
    }

    void listen(std::uint64_t tree, std::uint64_t node, NodeEvent event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, tree, node, static_cast<std::uint32_t>(event), heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

    void listenComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listenComponent(self, tree, node, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(event), heard, owner, failure.getError());
        failure.check(code, kName, "listenComponent");
    }

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, HaylenOwner owner) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeSnapshotPart(self, tree, owner, &result, failure.getError());
        failure.check(code, kName, "makeSnapshotPart");
        failure.requireWhole<haylen::core::SnapshotPartClient>(result, kName, "makeSnapshotPart");
        return haylen::core::SnapshotPartClient(result);
    }

  private:
    const HaylenNodesTreesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
