#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "3d/graphics/BoxPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/FogVolumeInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `fogVolume3d` component type of 3D nodes: a volume of fog of the render world of the world of its tree, which lies around its node, turns with it and grows with its world scale. After the scenes update, in every frame, it places the volume of every component, so the smoke of a train follows its chimney, and it hides the volume of a node that is off. A volume whose component, node or tree goes away leaves its world with it.
class FogVolumeComponent3D final : public nodes::ComponentType {
  public:
    // The options of the volume, whose position and rotation come from the node.
    struct Settings {
        lighting3d::FogVolume3D value{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // What `BoxPool3D` keeps in the render world for a component of this type.
    struct Kind {
        using Settings = FogVolumeComponent3D::Settings;
        using Value = lighting3d::FogVolume3D;
        using Instance = FogVolumeInstance3D;

        static constexpr auto kAdd = &RenderWorld3D::addFogVolume;
        static constexpr auto kSet = &RenderWorld3D::setFogVolume;
        static constexpr auto kRemove = &RenderWorld3D::removeFogVolume;

        // The fade and the puffs keep their meters while the volume grows.
        static void scale(Value&, math::Vec3) noexcept {}
    };

    using Pool = BoxPool3D<Kind>;

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    FogVolumeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "fogVolume3d";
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
