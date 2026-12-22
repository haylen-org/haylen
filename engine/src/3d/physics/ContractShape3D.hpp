#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"

namespace haylen::physics3d {

// A shape that a backend of a plugin made through `haylen.physics3d.Shape3D`, which keeps the settings it was made of and the facts of the plugin, and releases the shape of the plugin as it ends.
class ContractShape3D final : public CollisionShape3D {
  public:
    ContractShape3D(Shape3DClient shape, Settings made, std::string_view backend);
    ~ContractShape3D() override;

    ContractShape3D(const ContractShape3D&) = delete;
    ContractShape3D& operator=(const ContractShape3D&) = delete;

    // The object of a shape of a backend of a plugin, which the world checked to be one, or an object without its table for no shape.
    [[nodiscard]] static Shape3DClient clientOf(const std::shared_ptr<const CollisionShape3D>& shape);
    [[nodiscard]] static Shape3DClient clientOf(const CollisionShape3D& shape);

    [[nodiscard]] std::string_view getBackendName() const noexcept override;
    [[nodiscard]] math::Box3D getBounds() const override;
    [[nodiscard]] math::Vec3 getCenterOfMass() const override;
    [[nodiscard]] float getVolume() const override;
    [[nodiscard]] float getMass() const override;
    [[nodiscard]] bool isSolid() const noexcept override;
    [[nodiscard]] std::vector<math::Vec3> getTriangles() const override;
    [[nodiscard]] Geometry getGeometry() const override;

  private:
    Shape3DClient client;
    Settings settings;
    std::string backendName;
    Shape3DClient::Facts facts;
};

} // namespace haylen::physics3d
