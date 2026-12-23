#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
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

        // The package path of the `.material3d` file whose material closes the cuts. A material made in code has no path, and the component keeps it while its path stays empty.
        std::string cap{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    class Pool;

    // Loads the material of a package path.
    using LoadMaterial = std::function<Material3D(const std::string& path)>;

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

        // Hands the settings to the group of the component, after it loaded the cap of a path that changed, with the errors of the assets of the engine. Throws `std::invalid_argument` for more planes than `ClipPlanes3D::kMaxPlanes`, for a plane without a normal and for a cap that `Material3D::checkClipCap` refuses.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;

        // Closes the cuts of the component with the material, or shows the inside again without one.
        void setCap(std::size_t index, const std::optional<Material3D>& material);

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
        // One component: its node, its values, its cap with the path that it loaded from, its group in the render world, and what the group was last given, for the node at `transform`.
        struct Entry {
            nodes3d::Node3D node{};
            Settings settings{};
            std::optional<Material3D> cap{};
            std::string loadedCap{};
            ClipGroup3D group{};
            ClipGroups3D::Options placed{};
            math::Mat4 transform = math::Mat4::identity();
        };

        void releaseAll();
        void build();

        // Hands a component as it is now to its group.
        void show(Entry& entry);

        // Writes the values of a component into what its group takes, with the planes in the world.
        static void place(Entry& entry);
        [[nodiscard]] static math::Plane3D readPlane(const math::Vec4& value);

        std::shared_ptr<Pools> pools;
        LoadMaterial loadMaterial;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<RenderWorld3D> attached;
        std::unordered_map<std::uint32_t, std::size_t> bySlot;
        std::uint64_t buildCount = 0;
        bool stale = false;
    };

    // Registers the values of the type in the types of the engine. The type loads the materials of its caps with `load`.
    ClipGroupComponent3D(core::TypeRegistry& types, LoadMaterial load);

    // Gives a component of this type the cap that `Pool::setCap` takes. Throws as `nodes::ComponentStore::locate` does.
    static void setCap(const nodes::Component& component, const std::optional<Material3D>& material);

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
    [[nodiscard]] std::vector<Asset> getAssets(const core::Json& options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<Pools> pools;
    LoadMaterial loadMaterial;
};

} // namespace haylen::graphics3d
