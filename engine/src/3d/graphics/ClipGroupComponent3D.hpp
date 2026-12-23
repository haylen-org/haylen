#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `clipGroup3d` component type of 3D nodes: a clip group of the render world of the tree, whose planes lie in the space of its node and cut everything that shows at the node and below it. A component inside the subtree of another one is cut by the planes of both. The type runs in no phase of the nodes: what shows at a node asks for its group, which is then made, and the meshes of the trees bring the planes to the places of their nodes before each frame draws.
class ClipGroupComponent3D final : public nodes::ComponentType {
  public:
    // The values of a component, where a plane is the normal that points at the side that stays, in `x`, `y` and `z`, and the distance of the plane from the node along it, in `w`.
    struct Settings {
        std::vector<math::Vec4> planes{};
        ClipPlanes3D::Mode mode = ClipPlanes3D::Mode::Union;
        bool shadows = false;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    class Pool;

    // The pools that live, which the type and every pool share, so a pool outlives the plugin that made its type.
    struct Pools {
        std::vector<Pool*> list;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const ClipGroupComponent3D& groupType, nodes3d::NodeTree3D& owner);
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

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

        // Hands the settings to the group of the component. Throws `std::invalid_argument` for more planes than `ClipPlanes3D::kMaxPlanes` and for a plane without a normal.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        // Makes the groups of the components in the render world of the tree, which the first call after a component came or left does.
        void prepare(const std::shared_ptr<RenderWorld3D>& world);

        // Makes the groups as `prepare` does and brings their planes to the places of their nodes.
        void sync(const std::shared_ptr<RenderWorld3D>& world);

        // The group of the nearest component at the node or above it, or no valid group.
        [[nodiscard]] ClipGroup3D find(const nodes3d::Node3D& node) const;

        // A number that grows each time the groups were made again, after which everything that shows looks for its group again.
        [[nodiscard]] std::uint64_t getBuildCount() const noexcept {
            return buildCount;
        }

        [[nodiscard]] const nodes3d::NodeTree3D& getTree() const noexcept {
            return tree;
        }

      private:
        // One component: its node, its values, its group in the render world, and what the group was last given, for the node at `transform`.
        struct Entry {
            nodes3d::Node3D node{};
            Settings settings{};
            ClipGroup3D group{};
            ClipGroups3D::Options placed{};
            math::Mat4 transform = math::Mat4::identity();
        };

        void releaseAll();
        void build();

        // Writes the values of a component into what its group takes, with the planes in the world.
        static void place(Entry& entry);
        [[nodiscard]] static math::Plane3D readPlane(const math::Vec4& value);

        std::shared_ptr<Pools> pools;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<RenderWorld3D> attached;
        std::unordered_map<std::uint32_t, std::size_t> bySlot;
        std::uint64_t buildCount = 0;
        bool stale = false;
    };

    // Registers the values of the type in the types of the engine.
    explicit ClipGroupComponent3D(core::TypeRegistry& types);

    // The groups of a tree, or null for a tree that never held one.
    [[nodiscard]] Pool* find(const nodes3d::NodeTree3D& tree) const noexcept;

    [[nodiscard]] std::span<Pool* const> getPools() const noexcept {
        return pools->list;
    }

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "clipGroup3d";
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

    std::shared_ptr<Pools> pools;
};

} // namespace haylen::graphics3d
