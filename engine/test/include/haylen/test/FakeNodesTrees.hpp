// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `d4eb0f4aa931a215ecd61d94cf045e7ed68b95317d19f353dada4291c1119624`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/nodes/TreesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.nodes.Trees`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesTrees final : public haylen::nodes::TreesProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(std::uint64_t tree, std::uint64_t parent, std::string_view name)> add;
        std::function<std::uint64_t(std::uint64_t tree, std::uint64_t parent, const haylen::core::Variant& description)> load;
        std::function<haylen::core::Variant(std::uint64_t tree, std::uint64_t node)> save;
        std::function<std::uint64_t(std::uint64_t tree, std::uint64_t node, std::uint64_t parent)> clone;
        std::function<void(std::uint64_t tree, std::uint64_t node, const haylen::nodes::TreesClient::ParentOptions& options)> setParent;
        std::function<void(std::uint64_t tree, std::uint64_t node)> destroy;
        std::function<void(std::uint64_t tree)> clear;
        std::function<std::uint64_t(std::uint64_t tree, std::uint64_t from, std::string_view path)> find;
        std::function<std::uint64_t(std::uint64_t tree, std::uint64_t node)> getParent;
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenSink children)> getChildren;
        std::function<std::uint64_t(std::uint64_t tree)> getSize;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view tag)> addTag;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view tag)> removeTag;
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenSink tags)> getTags;
        std::function<void(std::uint64_t tree, std::string_view tag, HaylenSink nodes)> findTagged;
        std::function<HaylenInstance(std::uint64_t tree, std::uint64_t node)> getNode;
        std::function<void(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values)> writeTransforms;
        std::function<void(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values)> readWorldTransforms;
        std::function<void(std::uint64_t tree)> update;
        std::function<void(std::uint64_t tree, std::uint64_t node)> resetInterpolation;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view type, const haylen::core::Variant& options)> addComponent;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view type)> removeComponent;
        std::function<void(std::uint64_t tree, std::uint64_t node, HaylenSink components)> getComponents;
        std::function<haylen::core::Variant(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property)> getComponentProperty;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property, const haylen::core::Variant& value)> setComponentProperty;
        std::function<void(std::uint64_t tree, haylen::core::ProcessMode mode)> setProcessMode;
        std::function<haylen::core::ProcessMode(std::uint64_t tree)> getProcessMode;
        std::function<void(std::uint64_t tree, std::uint64_t node, haylen::nodes::NodeEvent event, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, HaylenCallback heard, HaylenOwner owner)> listenComponent;
        std::function<haylen::core::SnapshotPartClient(std::uint64_t tree, HaylenOwner owner)> makeSnapshotPart;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t add(std::uint64_t tree, std::uint64_t parent, std::string_view name) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(tree, parent, name);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t load(std::uint64_t tree, std::uint64_t parent, const haylen::core::Variant& description) override {
        calls.emplace_back("load");
        if (answers.load) {
            return answers.load(tree, parent, description);
        }
        return {};
    }

    [[nodiscard]] const haylen::core::Variant& save(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("save");
        saveResult = answers.save ? answers.save(tree, node) : haylen::core::Variant();
        return saveResult;
    }

    [[nodiscard]] std::uint64_t clone(std::uint64_t tree, std::uint64_t node, std::uint64_t parent) override {
        calls.emplace_back("clone");
        if (answers.clone) {
            return answers.clone(tree, node, parent);
        }
        return {};
    }

    void setParent(std::uint64_t tree, std::uint64_t node, const haylen::nodes::TreesClient::ParentOptions& options) override {
        calls.emplace_back("setParent");
        if (answers.setParent) {
            answers.setParent(tree, node, options);
        }
    }

    void destroy(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy(tree, node);
        }
    }

    void clear(std::uint64_t tree) override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear(tree);
        }
    }

    [[nodiscard]] std::uint64_t find(std::uint64_t tree, std::uint64_t from, std::string_view path) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(tree, from, path);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getParent(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("getParent");
        if (answers.getParent) {
            return answers.getParent(tree, node);
        }
        return {};
    }

    void getChildren(std::uint64_t tree, std::uint64_t node, HaylenSink children) override {
        calls.emplace_back("getChildren");
        if (answers.getChildren) {
            answers.getChildren(tree, node, children);
        }
    }

    [[nodiscard]] std::uint64_t getSize(std::uint64_t tree) override {
        calls.emplace_back("getSize");
        if (answers.getSize) {
            return answers.getSize(tree);
        }
        return {};
    }

    void addTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) override {
        calls.emplace_back("addTag");
        if (answers.addTag) {
            answers.addTag(tree, node, tag);
        }
    }

    void removeTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) override {
        calls.emplace_back("removeTag");
        if (answers.removeTag) {
            answers.removeTag(tree, node, tag);
        }
    }

    void getTags(std::uint64_t tree, std::uint64_t node, HaylenSink tags) override {
        calls.emplace_back("getTags");
        if (answers.getTags) {
            answers.getTags(tree, node, tags);
        }
    }

    void findTagged(std::uint64_t tree, std::string_view tag, HaylenSink nodes) override {
        calls.emplace_back("findTagged");
        if (answers.findTagged) {
            answers.findTagged(tree, tag, nodes);
        }
    }

    [[nodiscard]] HaylenInstance getNode(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("getNode");
        if (answers.getNode) {
            return answers.getNode(tree, node);
        }
        return {};
    }

    void writeTransforms(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values) override {
        calls.emplace_back("writeTransforms");
        if (answers.writeTransforms) {
            answers.writeTransforms(tree, nodes, values);
        }
    }

    void readWorldTransforms(std::uint64_t tree, std::span<const uint64_t> nodes, varn_dataview* values) override {
        calls.emplace_back("readWorldTransforms");
        if (answers.readWorldTransforms) {
            answers.readWorldTransforms(tree, nodes, values);
        }
    }

    void update(std::uint64_t tree) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(tree);
        }
    }

    void resetInterpolation(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("resetInterpolation");
        if (answers.resetInterpolation) {
            answers.resetInterpolation(tree, node);
        }
    }

    void addComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, const haylen::core::Variant& options) override {
        calls.emplace_back("addComponent");
        if (answers.addComponent) {
            answers.addComponent(tree, node, type, options);
        }
    }

    void removeComponent(std::uint64_t tree, std::uint64_t node, std::string_view type) override {
        calls.emplace_back("removeComponent");
        if (answers.removeComponent) {
            answers.removeComponent(tree, node, type);
        }
    }

    void getComponents(std::uint64_t tree, std::uint64_t node, HaylenSink components) override {
        calls.emplace_back("getComponents");
        if (answers.getComponents) {
            answers.getComponents(tree, node, components);
        }
    }

    [[nodiscard]] const haylen::core::Variant& getComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property) override {
        calls.emplace_back("getComponentProperty");
        getComponentPropertyResult = answers.getComponentProperty ? answers.getComponentProperty(tree, node, type, property) : haylen::core::Variant();
        return getComponentPropertyResult;
    }

    void setComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property, const haylen::core::Variant& value) override {
        calls.emplace_back("setComponentProperty");
        if (answers.setComponentProperty) {
            answers.setComponentProperty(tree, node, type, property, value);
        }
    }

    void setProcessMode(std::uint64_t tree, haylen::core::ProcessMode mode) override {
        calls.emplace_back("setProcessMode");
        if (answers.setProcessMode) {
            answers.setProcessMode(tree, mode);
        }
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(std::uint64_t tree) override {
        calls.emplace_back("getProcessMode");
        if (answers.getProcessMode) {
            return answers.getProcessMode(tree);
        }
        return {};
    }

    void listen(std::uint64_t tree, std::uint64_t node, haylen::nodes::NodeEvent event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(tree, node, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    void listenComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listenComponent");
        if (answers.listenComponent) {
            answers.listenComponent(tree, node, type, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(std::uint64_t tree, HaylenOwner owner) override {
        calls.emplace_back("makeSnapshotPart");
        if (answers.makeSnapshotPart) {
            return answers.makeSnapshotPart(tree, owner);
        }
        return {};
    }

  private:
    haylen::core::Variant saveResult;
    haylen::core::Variant getComponentPropertyResult;
};

} // namespace haylen::test
