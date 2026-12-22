#include "3d/physics/ContractSoftBodyShape3D.hpp"

namespace haylen::physics3d {

ContractSoftBodyShape3D::ContractSoftBodyShape3D(SoftBodyShape3DClient shape, const Settings& made, std::string_view backend) : SoftBodyShape3D(made.vertices, made.faces, made.pinned, made.inverseBinds.size()), client(shape), backendName(backend) {}

ContractSoftBodyShape3D::~ContractSoftBodyShape3D() {
    client.release();
}

SoftBodyShape3DClient ContractSoftBodyShape3D::clientOf(const std::shared_ptr<const SoftBodyShape3D>& shape) {
    return dynamic_cast<const ContractSoftBodyShape3D&>(*shape).client;
}

std::string_view ContractSoftBodyShape3D::getBackendName() const noexcept {
    return backendName;
}

} // namespace haylen::physics3d
