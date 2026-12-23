#include "3d/graphics/InstanceAssembly3D.hpp"

#include "3d/graphics/InstanceKernels3D.hpp"
#include "math/Float4.hpp"

namespace haylen::graphics3d {

void InstanceAssembly3D::writeInstances(const Instances& instances, std::span<InstanceRecord3D> records) noexcept {
    InstanceKernels3D::writeInstances<math::Float4>(instances, records);
}

bool InstanceAssembly3D::writeCopies(const Copies& copies, std::span<InstanceRecord3D> records) noexcept {
    return InstanceKernels3D::writeCopies<math::Float4>(copies, records);
}

} // namespace haylen::graphics3d
