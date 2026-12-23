#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/ReflectionProbeInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `reflectionProbe3d` component type of 3D nodes: a reflection probe of the render world of the world of its tree, whose box lies around its node, turns with it and grows with its world scale. After the scenes update, in every frame, it places the probe of every component, so a probe follows its node wherever a script, a clip or a physics body moves it, and it hides the probe of a node that is off. A probe whose component, node or tree goes away leaves its world with it.
class ReflectionProbeComponent3D final : public nodes::ComponentType {
  public:
    // The options of the probe, whose position and rotation come from the node. The environment that takes the place of its capture is made in code, so no property of the component names it.
    struct Settings {
        lighting3d::ReflectionProbe3D probe{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One component: its node, its values and its probe in the render world of its tree.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::optional<ReflectionProbeInstance3D> instance{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const ReflectionProbeComponent3D& probeType, nodes3d::NodeTree3D& owner);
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

        // Hands the settings to the probe of the component, with the errors of `lighting3d::ReflectionProbe3D::check`.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;

        // Follows the render world of the tree and places the probe of every component at its node, hidden for a node that is off.
        void run(nodes::Phase phase, const Batch& batch) override;

        // Captures the world again for the probe of a component that joined it.
        void refresh(std::size_t index);

        [[nodiscard]] Entry& at(std::size_t index) noexcept {
            return entries[index];
        }

      private:
        void releaseAll();
        void release(Entry& entry);
        void place(Entry& entry, bool active);

        std::shared_ptr<const MeshComponent3D> meshes;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        std::shared_ptr<RenderWorld3D> attached;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    ReflectionProbeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType);

    // The options of a probe at the world transform of a node, whose scale multiplies its size and the offset of its capture. A probe of a node whose scale is 0 along an axis has no box, so it does not show.
    [[nodiscard]] static lighting3d::ReflectionProbe3D placeAt(const lighting3d::ReflectionProbe3D& probe, const nodes3d::Node3D& node);

    // The options of the probe of a component of this type, and the options that it lights with from now on, with the errors of `RenderWorld3D::addReflectionProbe`. Its position and rotation come from the node. A refresh captures the world again. Each throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static lighting3d::ReflectionProbe3D getReflectionProbe(const nodes::Component& component);
    static void setReflectionProbe(const nodes::Component& component, const lighting3d::ReflectionProbe3D& probe);
    static void refreshReflectionProbe(const nodes::Component& component);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "reflectionProbe3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    // The pool of a component and its place in it.
    [[nodiscard]] static std::pair<Pool&, std::size_t> locate(const nodes::Component& component);

    std::shared_ptr<const MeshComponent3D> meshes;
};

} // namespace haylen::graphics3d
