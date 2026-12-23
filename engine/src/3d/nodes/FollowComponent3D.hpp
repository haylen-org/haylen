#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/3d/nodes/Inheritance3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes3d {

// The `follow3d` component type of 3D nodes: it takes its node to another node of the tree without being its child, such as a name that floats over a character or a turret on a truck that breaks apart. The nodes plugin runs it at the end of the late phase, after every type that moves nodes, so it stands where its target is in the same frame.
class FollowComponent3D final : public nodes::ComponentType {
  public:
    // The node that it follows by its path, or none for an empty text, the offset in the space of that node, and which parts of its transform it takes.
    struct Settings {
        std::string target{};
        Inheritance3D parts{.position = true, .rotation = true, .scale = false};
        math::Vec3 offsetPosition{};
        math::Quat offsetRotation{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One follower, with the node it found and the text that found it, whether it already told that it finds none and the run that placed it last.
    struct Entry {
        Node3D node{};
        Settings settings{};
        Node3D target{};
        std::string found{};
        bool warned = false;
        std::uint64_t placed = 0;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        explicit Pool(const FollowComponent3D& followType) noexcept : ComponentPool(followType) {}

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }

        // Throws `std::invalid_argument` for an offset that is not finite and a rotation without a length.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

      private:
        // A follower that waits for its turn, or one whose own followers are settled and that takes its place next.
        struct Step {
            std::size_t index = 0;
            bool settled = false;
        };

        // Puts a follower on the stack under those of the nodes that it and its target hang from, so a chain of them settles in one run. A follower that leads back to itself reads its target where it stands.
        void expand(std::size_t index);
        void pushChain(const Node3D& node);
        static void place(const Entry& entry);
        [[nodiscard]] const Node3D& findTarget(Entry& entry) const;

        std::vector<Entry> entries;

        // The place of the component of each node by the slot of the node.
        std::unordered_map<std::uint32_t, std::size_t> bySlot;
        std::vector<Step> steps;
        std::uint64_t runs = 0;
    };

    // Registers the values of a follower in the types of the engine.
    explicit FollowComponent3D(core::TypeRegistry& types);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "follow3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
};

} // namespace haylen::nodes3d
