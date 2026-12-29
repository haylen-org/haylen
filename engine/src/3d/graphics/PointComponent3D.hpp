#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/BillboardPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class StrokeKit3D;

// The `points3d` component type of 3D nodes: the `Points3D` of its points in the render world of the world of its tree, at the world transform of its node. A component without points shows nothing.
class PointComponent3D final : public nodes::ComponentType {
  public:
    // The values of the points, with the words and the meanings of `PointData3D`, `Points3D::Options` and `DrawOptions3D`. The texture loads by its package path with its filter and wrap, the filter of the app while it names none.
    struct Settings {
        std::vector<math::Vec3> points{};
        std::vector<math::Color> colors{};
        std::vector<float> sizes{};
        std::vector<float> rotations{};
        float size = Points3D::Options{}.size;
        Points3D::Shape shape = Points3D::Options{}.shape;
        std::string texture{};
        std::optional<graphics::Texture::Filter> filter{};
        graphics::Texture::Wrap wrap = graphics::Texture::Wrap::Clamp;
        float rotation = 0.0F;
        math::Color color = math::Color::white();
        DrawOptions3D draw{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // What a component draws with besides its values: its data, which other components may share, whether the data came from the points of its values, and its texture.
    struct Source {
        std::shared_ptr<const PointData3D> data{};
        bool fromValues = false;
        graphics::Texture texture{};
    };

    class Pool final : public BillboardPool3D<Settings, Source, Points3D> {
      public:
        Pool(const PointComponent3D& pointType, nodes3d::NodeTree3D& owner);

      protected:
        void refresh(Entry& entry) override;

      private:
        std::shared_ptr<StrokeKit3D> kit;
        assets::Manager& assets;
        const graphics::Device& device;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes and loads textures through the assets of the engine.
    PointComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<StrokeKit3D> sharedKit, assets::Manager& manager, const graphics::Device& textureDevice);

    // Shows data in a component of this type, which the components that show the same data share, as the points of a model do. Throws as `nodes::ComponentStore::locate` and `PointData3D::validate` do.
    static void setData(const nodes::Component& component, std::shared_ptr<const PointData3D> data);

    // Shows a texture in a component of this type, which saving names by the package path it loaded from. Throws as `nodes::ComponentStore::locate` does.
    static void setTexture(const nodes::Component& component, const graphics::Texture& texture);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "points3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::vector<Asset> getAssets(const core::Json& options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    // Whether the component holds the points of the data.
    [[nodiscard]] static bool holds(const Settings& settings, const PointData3D& data) noexcept;

    std::shared_ptr<const MeshComponent3D> meshes;
    std::shared_ptr<StrokeKit3D> kit;
    assets::Manager& assets;
    const graphics::Device& device;
};

} // namespace haylen::graphics3d
