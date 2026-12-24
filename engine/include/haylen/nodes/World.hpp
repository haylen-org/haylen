#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::nodes {

class NodesPlugin;
class Prefab;

// The world of a scene: its tree of 2D nodes and its tree of 3D nodes, whose listener components place the audio listener, and the parts that plugins keep in it, such as its physics worlds and its render world, which take the trees of the world as they are made. Every scene owns one from the start of its load until it unloads, and `NodesPlugin::createWorld` makes more for an owner that needs another one. The components of its trees run while it is not paused, which it is while its scene is covered. Everything it holds ends when it is destroyed, its trees with their nodes and components and its parts, and a world that goes is destroyed.
class World final : public std::enable_shared_from_this<World> {
    struct Passkey {
        explicit Passkey() = default;
    };

  public:
    // A subsystem that a plugin keeps in a world under the key of the plugin, at most one for each key, which ends what it holds as it goes, once the world is destroyed or another part takes its key.
    class Part {
      public:
        virtual ~Part() = default;
    };

    // The dimensions of the trees of a world, in the order that the trees run.
    static constexpr std::array<Dimension, 2> kDimensions{Dimension::TwoD, Dimension::ThreeD};

    // Describes the type for the type registry, whose objects plugins and scripts hand to each other.
    static void describe(core::TypeBuilder<World>& type);

    World(NodesPlugin& owner, std::uint32_t worldNumber, Passkey);
    ~World();

    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // The number of the world among the worlds of its engine, from 1 in the order they were made, which never repeats, so tools name a world by it.
    [[nodiscard]] std::uint32_t getNumber() const noexcept {
        return number;
    }

    // Returns the tree of the dimension, which the world makes the first time it is asked for. Throws `std::logic_error` once the world is destroyed.
    [[nodiscard]] std::shared_ptr<NodeTree> getTree(Dimension dimension);

    // Returns the tree of a dimension, such as `nodes3d::NodeTree3D`, by its type.
    template <typename Tree> [[nodiscard]] std::shared_ptr<Tree> getTree() {
        return std::static_pointer_cast<Tree>(getTree(Tree::kDimension));
    }

    // The tree of the dimension, or null before something asked for it and once the world is destroyed.
    [[nodiscard]] std::shared_ptr<NodeTree> findTree(Dimension dimension) const noexcept {
        return trees[indexOf(dimension)];
    }

    // Builds a prefab, such as the `.prefab` file of a scene, at the root of the tree of its dimension, where the keys of the overrides change its nodes as those of a node that names the prefab. Throws and calls the listener as `Prefab::instantiate` does.
    Node instantiate(const Prefab& prefab, const core::Json& overrides, const MissingNode::Listener& onMissing = {});

    // The part under the key, or null.
    [[nodiscard]] Part* findPart(std::string_view key) const noexcept;

    // Keeps the part under the key, ending the part that the key had. Throws `std::logic_error` once the world is destroyed.
    void setPart(std::string_view key, std::unique_ptr<Part> part);

    // Lets every part go, last first, then destroys every node of the trees and lets the trees go, and ends the lifetime of the world. A failure of a listener of the nodes reaches the caller once everything ended.
    void destroy();

    [[nodiscard]] bool isDestroyed() const noexcept {
        return destroyed;
    }

    // A paused world runs no component of its trees.
    [[nodiscard]] bool isPaused() const noexcept {
        return paused;
    }
    void setPaused(bool value) noexcept {
        paused = value;
    }

    // The lifetime that ends when the world is destroyed, which owns what follows the world, such as the Lua values of its parts.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

  private:
    friend class NodesPlugin;

    struct Entry {
        std::string key;
        std::unique_ptr<Part> part;
    };

    // Lets the parts go, last first.
    void endParts() noexcept;

    // Whether the world is still usable, as the type registry asks before anything reads it.
    [[nodiscard]] bool isLive() const noexcept {
        return !destroyed;
    }

    void checkLive() const;

    [[nodiscard]] static std::size_t indexOf(Dimension dimension) noexcept {
        return static_cast<std::size_t>(dimension) - static_cast<std::size_t>(Dimension::TwoD);
    }

    NodesPlugin* plugin = nullptr;
    std::uint32_t number = 0;
    std::array<std::shared_ptr<NodeTree>, kDimensions.size()> trees{};
    std::vector<Entry> parts;
    core::LifetimeSource lifetime;
    bool paused = false;
    bool destroyed = false;
};

} // namespace haylen::nodes
