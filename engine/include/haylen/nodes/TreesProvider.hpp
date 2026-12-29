// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `8b81a8163925e7fa7793c60aff12599ba1e382d850a3cacb3e26c2e9953d85bc`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/NodeEvent.hpp"
#include "haylen/nodes/TreesClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.Trees`, whose object fills the table of the contract with the functions of the class.
class TreesProvider {
  public:
    virtual ~TreesProvider() = default;

    TreesProvider(const TreesProvider&) = delete;
    TreesProvider& operator=(const TreesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TreesClient getClient() noexcept {
        return TreesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TreesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TreesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TreesClient getInner() const noexcept {
        return TreesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t add(std::uint64_t tree, std::uint64_t parent, std::string_view name) = 0;
    [[nodiscard]] virtual std::uint64_t load(std::uint64_t tree, std::uint64_t parent, const haylen::core::Variant& description) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& save(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual std::uint64_t clone(std::uint64_t tree, std::uint64_t node, std::uint64_t parent) = 0;
    virtual void setParent(std::uint64_t tree, std::uint64_t node, const TreesClient::ParentOptions& options) = 0;
    virtual void destroy(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void clear(std::uint64_t tree) = 0;
    [[nodiscard]] virtual std::uint64_t find(std::uint64_t tree, std::uint64_t from, std::string_view path) = 0;
    [[nodiscard]] virtual std::uint64_t getParent(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void getChildren(std::uint64_t tree, std::uint64_t node, HaylenSink children) = 0;
    [[nodiscard]] virtual std::uint64_t getSize(std::uint64_t tree) = 0;
    virtual void addTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) = 0;
    virtual void removeTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) = 0;
    virtual void getTags(std::uint64_t tree, std::uint64_t node, HaylenSink tags) = 0;
    virtual void findTagged(std::uint64_t tree, std::string_view tag, HaylenSink nodes) = 0;
    [[nodiscard]] virtual HaylenInstance getNode(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void writeTransforms(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values) = 0;
    virtual void readWorldTransforms(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values) = 0;
    virtual void update(std::uint64_t tree) = 0;
    virtual void resetInterpolation(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void addComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, const haylen::core::Variant& options) = 0;
    virtual void removeComponent(std::uint64_t tree, std::uint64_t node, std::string_view type) = 0;
    virtual void getComponents(std::uint64_t tree, std::uint64_t node, HaylenSink components) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& getComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property) = 0;
    virtual void setComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property, const haylen::core::Variant& value) = 0;
    virtual void setProcessMode(std::uint64_t tree, haylen::core::ProcessMode mode) = 0;
    [[nodiscard]] virtual haylen::core::ProcessMode getProcessMode(std::uint64_t tree) = 0;
    virtual void listen(std::uint64_t tree, std::uint64_t node, NodeEvent event, HaylenCallback heard, HaylenOwner owner) = 0;
    virtual void listenComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, HaylenCallback heard, HaylenOwner owner) = 0;
    [[nodiscard]] virtual haylen::core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, HaylenOwner owner) = 0;

  protected:
    TreesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, uint64_t tree, uint64_t parent, HaylenString name, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "add", {}}, [&] { *result = static_cast<TreesProvider*>(self)->add(tree, parent, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult loadEntry(void* self, uint64_t tree, uint64_t parent, HaylenVariant description, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "load", {}}, [&] { *result = static_cast<TreesProvider*>(self)->load(tree, parent, haylen::core::ContractValues::fromC(description)); });
    }

    static HaylenResult saveEntry(void* self, uint64_t tree, uint64_t node, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "save", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<TreesProvider*>(self)->save(tree, node)); });
    }

    static HaylenResult cloneEntry(void* self, uint64_t tree, uint64_t node, uint64_t parent, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "clone", {}}, [&] { *result = static_cast<TreesProvider*>(self)->clone(tree, node, parent); });
    }

    static HaylenResult setParentEntry(void* self, uint64_t tree, uint64_t node, const HaylenNodesTreesParentOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "setParent", {{options == nullptr ? nullptr : &options->header, HAYLEN_NODES_TREES_PARENT_OPTIONS_TYPE, "haylen.nodes.Trees.ParentOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TreesProvider*>(self)->getKnownChains(), TreesClient::kName, "setParent");
            static_cast<TreesProvider*>(self)->setParent(tree, node, TreesClient::ParentOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult destroyEntry(void* self, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "destroy", {}}, [&] { static_cast<TreesProvider*>(self)->destroy(tree, node); });
    }

    static HaylenResult clearEntry(void* self, uint64_t tree, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "clear", {}}, [&] { static_cast<TreesProvider*>(self)->clear(tree); });
    }

    static HaylenResult findEntry(void* self, uint64_t tree, uint64_t from, HaylenString path, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "find", {}}, [&] { *result = static_cast<TreesProvider*>(self)->find(tree, from, haylen::core::ContractValues::fromC(path)); });
    }

    static HaylenResult getParentEntry(void* self, uint64_t tree, uint64_t node, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getParent", {}}, [&] { *result = static_cast<TreesProvider*>(self)->getParent(tree, node); });
    }

    static HaylenResult getChildrenEntry(void* self, uint64_t tree, uint64_t node, HaylenSink children, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getChildren", {}}, [&] { static_cast<TreesProvider*>(self)->getChildren(tree, node, children); });
    }

    static HaylenResult getSizeEntry(void* self, uint64_t tree, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getSize", {}}, [&] { *result = static_cast<TreesProvider*>(self)->getSize(tree); });
    }

    static HaylenResult addTagEntry(void* self, uint64_t tree, uint64_t node, HaylenString tag, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "addTag", {}}, [&] { static_cast<TreesProvider*>(self)->addTag(tree, node, haylen::core::ContractValues::fromC(tag)); });
    }

    static HaylenResult removeTagEntry(void* self, uint64_t tree, uint64_t node, HaylenString tag, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "removeTag", {}}, [&] { static_cast<TreesProvider*>(self)->removeTag(tree, node, haylen::core::ContractValues::fromC(tag)); });
    }

    static HaylenResult getTagsEntry(void* self, uint64_t tree, uint64_t node, HaylenSink tags, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getTags", {}}, [&] { static_cast<TreesProvider*>(self)->getTags(tree, node, tags); });
    }

    static HaylenResult findTaggedEntry(void* self, uint64_t tree, HaylenString tag, HaylenSink nodes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "findTagged", {}}, [&] { static_cast<TreesProvider*>(self)->findTagged(tree, haylen::core::ContractValues::fromC(tag), nodes); });
    }

    static HaylenResult getNodeEntry(void* self, uint64_t tree, uint64_t node, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getNode", {}}, [&] { *result = static_cast<TreesProvider*>(self)->getNode(tree, node); });
    }

    static HaylenResult writeTransformsEntry(void* self, uint64_t tree, const uint64_t* nodes, size_t nodesCount, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "writeTransforms", {}}, [&] { static_cast<TreesProvider*>(self)->writeTransforms(tree, nodesCount == 0 ? std::span<const uint64_t>() : std::span<const uint64_t>(nodes, nodesCount), values); });
    }

    static HaylenResult readWorldTransformsEntry(void* self, uint64_t tree, const uint64_t* nodes, size_t nodesCount, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "readWorldTransforms", {}}, [&] { static_cast<TreesProvider*>(self)->readWorldTransforms(tree, nodesCount == 0 ? std::span<const uint64_t>() : std::span<const uint64_t>(nodes, nodesCount), values); });
    }

    static HaylenResult updateEntry(void* self, uint64_t tree, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "update", {}}, [&] { static_cast<TreesProvider*>(self)->update(tree); });
    }

    static HaylenResult resetInterpolationEntry(void* self, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "resetInterpolation", {}}, [&] { static_cast<TreesProvider*>(self)->resetInterpolation(tree, node); });
    }

    static HaylenResult addComponentEntry(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenVariant options, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "addComponent", {}}, [&] { static_cast<TreesProvider*>(self)->addComponent(tree, node, haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(options)); });
    }

    static HaylenResult removeComponentEntry(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "removeComponent", {}}, [&] { static_cast<TreesProvider*>(self)->removeComponent(tree, node, haylen::core::ContractValues::fromC(type)); });
    }

    static HaylenResult getComponentsEntry(void* self, uint64_t tree, uint64_t node, HaylenSink components, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getComponents", {}}, [&] { static_cast<TreesProvider*>(self)->getComponents(tree, node, components); });
    }

    static HaylenResult getComponentPropertyEntry(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString property, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getComponentProperty", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<TreesProvider*>(self)->getComponentProperty(tree, node, haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(property))); });
    }

    static HaylenResult setComponentPropertyEntry(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString property, HaylenVariant value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "setComponentProperty", {}}, [&] { static_cast<TreesProvider*>(self)->setComponentProperty(tree, node, haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(property), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult setProcessModeEntry(void* self, uint64_t tree, uint32_t mode, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "setProcessMode", {}}, [&] { static_cast<TreesProvider*>(self)->setProcessMode(tree, static_cast<haylen::core::ProcessMode>(mode)); });
    }

    static HaylenResult getProcessModeEntry(void* self, uint64_t tree, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "getProcessMode", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<TreesProvider*>(self)->getProcessMode(tree)); });
    }

    static HaylenResult listenEntry(void* self, uint64_t tree, uint64_t node, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<TreesProvider*>(self)->listen(tree, node, static_cast<NodeEvent>(event), heard, owner);
        });
        // clang-format on
    }

    static HaylenResult listenComponentEntry(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "listenComponent", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<TreesProvider*>(self)->listenComponent(tree, node, haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(event), heard, owner);
        });
        // clang-format on
    }

    static HaylenResult makeSnapshotPartEntry(void* self, uint64_t tree, HaylenOwner owner, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TreesClient::kName, "makeSnapshotPart", {}}, [&] { *result = static_cast<TreesProvider*>(self)->makeSnapshotPart(tree, owner).getObject(); });
    }

    [[nodiscard]] static const HaylenNodesTreesTable& getTable() noexcept {
        static constexpr HaylenNodesTreesTable table{.add = &TreesProvider::addEntry, .load = &TreesProvider::loadEntry, .save = &TreesProvider::saveEntry, .clone = &TreesProvider::cloneEntry, .setParent = &TreesProvider::setParentEntry, .destroy = &TreesProvider::destroyEntry, .clear = &TreesProvider::clearEntry, .find = &TreesProvider::findEntry, .getParent = &TreesProvider::getParentEntry, .getChildren = &TreesProvider::getChildrenEntry, .getSize = &TreesProvider::getSizeEntry, .addTag = &TreesProvider::addTagEntry, .removeTag = &TreesProvider::removeTagEntry, .getTags = &TreesProvider::getTagsEntry, .findTagged = &TreesProvider::findTaggedEntry, .getNode = &TreesProvider::getNodeEntry, .writeTransforms = &TreesProvider::writeTransformsEntry, .readWorldTransforms = &TreesProvider::readWorldTransformsEntry, .update = &TreesProvider::updateEntry, .resetInterpolation = &TreesProvider::resetInterpolationEntry, .addComponent = &TreesProvider::addComponentEntry, .removeComponent = &TreesProvider::removeComponentEntry, .getComponents = &TreesProvider::getComponentsEntry, .getComponentProperty = &TreesProvider::getComponentPropertyEntry, .setComponentProperty = &TreesProvider::setComponentPropertyEntry, .setProcessMode = &TreesProvider::setProcessModeEntry, .getProcessMode = &TreesProvider::getProcessModeEntry, .listen = &TreesProvider::listenEntry, .listenComponent = &TreesProvider::listenComponentEntry, .makeSnapshotPart = &TreesProvider::makeSnapshotPartEntry};
        return table;
    }
};

} // namespace haylen::nodes
