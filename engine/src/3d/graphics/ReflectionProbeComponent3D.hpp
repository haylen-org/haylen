#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/ProbePool3D.hpp"
#include "haylen/3d/graphics/ReflectionProbeInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// The `reflectionProbe3d` component type of 3D nodes: a reflection probe of the render world of the world of its tree, whose box lies around its node, turns with it and grows with its world scale. After the scenes update, in every frame, it places the probe of every component, so a probe follows its node wherever a script, a clip or a physics body moves it, and it hides the probe of a node that is off. A probe whose component, node or tree goes away leaves its world with it.
class ReflectionProbeComponent3D final : public nodes::ComponentType {
  public:
    // The options of the probe, whose position and rotation come from the node. The environment that takes the place of its capture is made in code, so no property of the component names it.
    struct Settings {
        lighting3d::ReflectionProbe3D value{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // What `ProbePool3D` keeps in the render world for a component of this type.
    struct Kind {
        using Settings = ReflectionProbeComponent3D::Settings;
        using Value = lighting3d::ReflectionProbe3D;
        using Instance = ReflectionProbeInstance3D;

        static constexpr auto kAdd = &RenderWorld3D::addReflectionProbe;
        static constexpr auto kSet = &RenderWorld3D::setReflectionProbe;
        static constexpr auto kRemove = &RenderWorld3D::removeReflectionProbe;
        static constexpr auto kRefresh = &RenderWorld3D::refreshReflectionProbe;

        // The scale of the node moves the place of the capture with the box.
        static void scale(Value& probe, math::Vec3 by) noexcept {
            probe.captureOffset = {probe.captureOffset.x * by.x, probe.captureOffset.y * by.y, probe.captureOffset.z * by.z};
        }
    };

    using Pool = ProbePool3D<Kind>;

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    ReflectionProbeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType);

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

    std::shared_ptr<const MeshComponent3D> meshes;
};

} // namespace haylen::graphics3d
