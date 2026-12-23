#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/ProbePool3D.hpp"
#include "haylen/3d/graphics/LightProbeGridInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `lightProbeGrid3d` component type of 3D nodes: a grid of light probes of the render world of the world of its tree, whose box lies around its node, turns with it and grows with its world scale. After the scenes update, in every frame, it places the grid of every component, so a grid follows its node, such as the inside of a ship, and it hides the grid of a node that is off. A grid whose component, node or tree goes away leaves its world with it.
class LightProbeGridComponent3D final : public nodes::ComponentType {
  public:
    // The options of the grid, whose position and rotation come from the node. Its baked probes come from code or from a file, so no property of the component names them.
    struct Settings {
        lighting3d::LightProbeGrid3D value{};

        // The counts of the probes as the vector that a property holds.
        [[nodiscard]] math::Vec3 getCounts() const noexcept {
            return lighting3d::LightProbes3D::toVector(value.counts);
        }
        void setCounts(math::Vec3 counts) {
            value.counts = lighting3d::LightProbes3D::readCounts(counts);
        }

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // What `ProbePool3D` keeps in the render world for a component of this type.
    struct Kind {
        using Settings = LightProbeGridComponent3D::Settings;
        using Value = lighting3d::LightProbeGrid3D;
        using Instance = LightProbeGridInstance3D;

        static constexpr auto kAdd = &RenderWorld3D::addLightProbeGrid;
        static constexpr auto kSet = &RenderWorld3D::setLightProbeGrid;
        static constexpr auto kRemove = &RenderWorld3D::removeLightProbeGrid;
        static constexpr auto kRefresh = &RenderWorld3D::refreshLightProbeGrid;

        // The probes fill the box, so they spread with its size alone.
        static void scale(Value&, math::Vec3) noexcept {}
    };

    using Pool = ProbePool3D<Kind>;

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    LightProbeGridComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "lightProbeGrid3d";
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

    std::shared_ptr<const MeshComponent3D> meshes;
};

} // namespace haylen::graphics3d
