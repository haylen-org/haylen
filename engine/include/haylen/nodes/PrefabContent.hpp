#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/PrefabNode.hpp"

namespace haylen::nodes {

class NodeTree;

// What an asset builds as nodes, such as a `.prefab` file or a model: the tree of its nodes, which every instance shares and which never changes. A file that changes gives its asset a new content and retires this one, while the nodes built from it keep it to tell what they changed.
class PrefabContent final {
    struct Passkey {
        explicit Passkey() = default;
    };

  public:
    // Builds the nodes of an asset that no description builds under the parent, or at the root for an invalid one, and returns their root. The nodes stand in the order of the tree of the content.
    using Build = std::function<Node(NodeTree& tree, const Node& parent)>;

    // A content that another one took nodes from, with the asset that holds it, which stays loaded so a change of its file reaches both.
    struct Use {
        std::shared_ptr<const PrefabContent> content{};
        std::shared_ptr<const void> asset{};
    };

    struct Settings {
        // The path of the asset and the options that its kind takes, which saved instances name, or an empty path for a prefab made in code.
        std::string path{};
        core::Json options = core::Json::object();
        Dimension dimension = Dimension::TwoD;
        PrefabNode root{};

        // Empty for a content that the keys of its nodes build.
        Build build{};

        // The prefabs that the description names.
        std::vector<Use> uses{};
    };

    [[nodiscard]] static std::shared_ptr<const PrefabContent> create(Settings settings);

    PrefabContent(Settings settings, Passkey) noexcept;

    PrefabContent(const PrefabContent&) = delete;
    PrefabContent& operator=(const PrefabContent&) = delete;

    [[nodiscard]] const std::string& getPath() const noexcept {
        return values.path;
    }
    [[nodiscard]] const core::Json& getOptions() const noexcept {
        return values.options;
    }
    [[nodiscard]] Dimension getDimension() const noexcept {
        return values.dimension;
    }
    [[nodiscard]] const PrefabNode& getRoot() const noexcept {
        return values.root;
    }
    [[nodiscard]] const Build& getBuild() const noexcept {
        return values.build;
    }

    // The nodes of the tree and the levels that they nest.
    [[nodiscard]] std::size_t getNodeCount() const noexcept {
        return nodeCount;
    }
    [[nodiscard]] int getDepth() const noexcept {
        return depth;
    }

    // Marks that the asset holds a newer content, on the frame thread.
    void retire() const noexcept {
        retired = true;
    }

    // Whether neither the asset of the content nor one that it uses holds a newer content.
    [[nodiscard]] bool isCurrent() const noexcept;

    // Returns the copy of the tree of a content that an instance changes, whose nodes know their counterparts in it.
    [[nodiscard]] static PrefabNode copy(const std::shared_ptr<const PrefabContent>& content);

    // Finds the content that a node of a tree is the root of an instance of, by the node that it came from, or null for a node that no asset built as a root.
    [[nodiscard]] static const PrefabContent* findInstanced(const PrefabNode* origin) noexcept;

    // Finds the counterpart of a node in the tree of this content, or null for a node that came from somewhere else.
    [[nodiscard]] const PrefabNode* findCounterpart(const PrefabNode* origin) const noexcept;

  private:
    void own(PrefabNode& node, int level) noexcept;
    [[nodiscard]] static PrefabNode copyNode(const std::shared_ptr<const PrefabContent>& content, const PrefabNode& node);

    Settings values;
    std::size_t nodeCount = 0;
    int depth = 0;
    mutable bool retired = false;
};

} // namespace haylen::nodes
