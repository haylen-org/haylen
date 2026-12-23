#pragma once

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "3d/graphics/BillboardPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

class PointCloudKit3D;

// The `pointCloud3d` component type of 3D nodes: the `PointCloud3D` of its data in the render world of the world of its tree, at the world transform of its node. A component without data shows nothing.
class PointCloudComponent3D final : public nodes::ComponentType {
  public:
    // The values of the cloud, with the words and the meanings of `PointCloud3D::Options` and `DrawOptions3D`, where a size of 0 gives every point the width of the gap to its neighbors.
    struct Settings {
        float pixelSpacing = PointCloud3D::Options{}.pixelSpacing;
        float size = 0.0F;
        Points3D::Shape shape = PointCloud3D::Options{}.shape;
        math::Color color = math::Color::white();
        DrawOptions3D draw = PointCloud3D::Options{}.draw;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // The data that a component draws, which other components may share.
    struct Source {
        std::shared_ptr<const PointCloudData3D> data{};
    };

    class Pool final : public BillboardPool3D<Settings, Source, PointCloud3D> {
      public:
        Pool(const PointCloudComponent3D& cloudType, nodes3d::NodeTree3D& owner);

      protected:
        void refresh(Entry& entry) override;

      private:
        std::shared_ptr<PointCloudKit3D> kit;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    PointCloudComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<PointCloudKit3D> sharedKit);

    // Shows data in a component of this type, or nothing for null. Throws as `nodes::ComponentStore::locate` does.
    static void setData(const nodes::Component& component, std::shared_ptr<const PointCloudData3D> data);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "pointCloud3d";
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
    std::shared_ptr<PointCloudKit3D> kit;
};

} // namespace haylen::graphics3d
