#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/BillboardPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

class StrokeKit3D;

// The `lines3d` component type of 3D nodes: the `Lines3D` of its points in the render world of the world of its tree, at the world transform of its node. A component without points shows nothing.
class LineComponent3D final : public nodes::ComponentType {
  public:
    // The values of the lines, with the words and the meanings of `LineData3D`, `Lines3D::Options` and `DrawOptions3D`, where the starts of several lines count the points from 1.
    struct Settings {
        std::vector<math::Vec3> points{};
        std::vector<math::Color> colors{};
        std::vector<float> widths{};
        std::vector<std::uint32_t> starts{};
        bool closed = false;
        bool segments = false;
        float width = Lines3D::Options{}.width;
        Lines3D::Join join = Lines3D::Options{}.join;
        Lines3D::Cap cap = Lines3D::Options{}.cap;
        float miterLimit = Lines3D::Options{}.miterLimit;
        std::vector<float> dashes{};
        float dashOffset = 0.0F;
        math::Color color = math::Color::white();
        DrawOptions3D draw{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // What a component draws with besides its values: its data, which other components may share, and whether the data came from the points of its values.
    struct Source {
        std::shared_ptr<const LineData3D> data{};
        bool fromValues = false;
    };

    class Pool final : public BillboardPool3D<Settings, Source, Lines3D> {
      public:
        Pool(const LineComponent3D& lineType, nodes3d::NodeTree3D& owner);

      protected:
        void refresh(Entry& entry) override;

      private:
        std::shared_ptr<StrokeKit3D> kit;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes.
    LineComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<StrokeKit3D> sharedKit);

    // Shows data in a component of this type, which the components that show the same data share, as the lines of a model do. Throws as `nodes::ComponentStore::locate` and `LineData3D::validate` do.
    static void setData(const nodes::Component& component, std::shared_ptr<const LineData3D> data);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "lines3d";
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

    // Whether the component holds the points of the data.
    [[nodiscard]] static bool holds(const Settings& settings, const LineData3D& data) noexcept;
    [[nodiscard]] static LineData3D makeData(const Settings& settings);

    std::shared_ptr<const MeshComponent3D> meshes;
    std::shared_ptr<StrokeKit3D> kit;
};

} // namespace haylen::graphics3d
