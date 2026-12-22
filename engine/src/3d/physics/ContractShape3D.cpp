#include "3d/physics/ContractShape3D.hpp"

#include <utility>

#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

// The facts of a shape never change, so they are read once as the shape arrives.
ContractShape3D::ContractShape3D(Shape3DClient shape, Settings made, std::string_view backend) : CollisionShape3D(static_cast<Kind>(made.geometry.index())), client(shape), settings(std::move(made)), backendName(backend), facts(shape.getFacts()) {}

ContractShape3D::~ContractShape3D() {
    client.release();
}

Shape3DClient ContractShape3D::clientOf(const std::shared_ptr<const CollisionShape3D>& shape) {
    if (!shape) {
        return Shape3DClient();
    }

    return clientOf(*shape);
}

Shape3DClient ContractShape3D::clientOf(const CollisionShape3D& shape) {
    return dynamic_cast<const ContractShape3D&>(shape).client;
}

std::string_view ContractShape3D::getBackendName() const noexcept {
    return backendName;
}

math::Box3D ContractShape3D::getBounds() const {
    return facts.bounds;
}

math::Vec3 ContractShape3D::getCenterOfMass() const {
    return facts.centerOfMass;
}

float ContractShape3D::getVolume() const {
    return facts.volume;
}

float ContractShape3D::getMass() const {
    return facts.mass;
}

bool ContractShape3D::isSolid() const noexcept {
    return facts.solid;
}

std::vector<math::Vec3> ContractShape3D::getTriangles() const {
    std::vector<math::Vec3> corners;
    client.readTriangles(ContractTypes3D::appendTo<Shape3DClient::Corner>(corners));
    return corners;
}

CollisionShape3D::Geometry ContractShape3D::getGeometry() const {
    return settings.geometry;
}

} // namespace haylen::physics3d
