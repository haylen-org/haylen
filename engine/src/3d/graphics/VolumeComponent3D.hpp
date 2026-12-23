#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/BillboardPool3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics3d {

class VolumeKit3D;

// The `volume3d` component type of 3D nodes: a `Volume3D` in the render world of the world of its tree, at the world transform of its node. A component without values shows nothing.
class VolumeComponent3D final : public nodes::ComponentType {
  public:
    // The values of a component, with the words and the meanings of `Volume3D::Options`. The volume loads by its package path, and the transfer function is the list of its values with the list of their colors.
    struct Settings {
        std::string volume{};
        std::optional<math::Vec3> size{};
        std::vector<float> transferValues{0.0F, 1.0F};
        std::vector<math::Color> transferColors{{1.0F, 1.0F, 1.0F, 0.0F}, math::Color::white()};
        math::FloatRange window = Volume3D::Options{}.window;
        float density = Volume3D::Options{}.density;
        math::Color color = math::Color::white();
        float emission = 0.0F;
        Volume3D::Noise noise{};
        math::Box3D crop = Volume3D::Options{}.crop;
        float stepSize = Volume3D::Options{}.stepSize;
        int maxSteps = Volume3D::Options{}.maxSteps;
        bool lit = true;
        bool toneMapped = true;
        bool fog = true;
        int renderOrder = 0;
        std::uint32_t layers = Volume3D::Options{}.layers;
        bool receivesShadows = true;
        bool visible = true;
        bool pickable = false;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // The values of the volume, which other components may share, with the path that they loaded from, empty for values from code.
    struct Source {
        std::shared_ptr<VolumeData3D> data{};
        std::string path{};
    };

    class Pool final : public BillboardPool3D<Settings, Source, Volume3D> {
      public:
        Pool(const VolumeComponent3D& volumeType, nodes3d::NodeTree3D& owner);

      protected:
        void refresh(Entry& entry) override;

      private:
        [[nodiscard]] static std::vector<Volume3D::TransferPoint> readTransfer(const Settings& settings);

        std::shared_ptr<VolumeKit3D> kit;
        assets::Manager& assets;
    };

    // Registers the values of the type in the types of the engine. The type finds the render world of a tree through the attachments of the type of meshes and loads volumes through the assets of the engine.
    VolumeComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<VolumeKit3D> sharedKit, assets::Manager& manager);

    // Shows data in a component of this type in place of the volume of its path, so saving leaves it out. Throws as `nodes::ComponentStore::locate` and `Volume3D::setOptions` do.
    static void setData(const nodes::Component& component, std::shared_ptr<VolumeData3D> data);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "volume3d";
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

    std::shared_ptr<const MeshComponent3D> meshes;
    std::shared_ptr<VolumeKit3D> kit;
    assets::Manager& assets;
};

} // namespace haylen::graphics3d
