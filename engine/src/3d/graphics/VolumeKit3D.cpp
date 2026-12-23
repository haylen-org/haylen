#include "3d/graphics/VolumeKit3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

VolumeKit3D::VolumeKit3D(graphics::Device& graphicsDevice, const Shaders3D& shaderPackages) noexcept : device(&graphicsDevice), shaders(&shaderPackages) {}

void VolumeKit3D::stop() noexcept {
    device = nullptr;
    shaders = nullptr;
    mesh = {};
    images.clear();
}

void VolumeKit3D::check(const VolumeData3D& data) const {
    const VolumeData3D::Size size = data.getSize();
    const int most = device->getGpu().getCapabilities().maxVolumeSize;
    if (std::max({size.width, size.height, size.depth}) > most) {
        throw std::invalid_argument(std::format("The volume has {} by {} by {} values, but this device holds at most {} along each side. Make the volume of fewer values.", size.width, size.height, size.depth, most));
    }
}

std::shared_ptr<VolumeImage3D> VolumeKit3D::getImage(const std::shared_ptr<const VolumeData3D>& data) {
    std::erase_if(images, [](const std::weak_ptr<VolumeImage3D>& held) { return held.expired(); });
    for (const std::weak_ptr<VolumeImage3D>& held : images) {
        if (std::shared_ptr<VolumeImage3D> image = held.lock(); image->getData() == data) {
            return image;
        }
    }

    auto made = std::make_shared<VolumeImage3D>(data);
    device->follow(made);
    images.push_back(made);
    return made;
}

std::shared_ptr<VolumeTables3D> VolumeKit3D::makeTables() const {
    auto tables = std::make_shared<VolumeTables3D>();
    device->follow(tables);
    return tables;
}

const Mesh3D& VolumeKit3D::getMesh() {
    if (mesh.isValid()) {
        return mesh;
    }

    constexpr std::uint32_t kCorners = 8;
    MeshData3D data;
    for (std::uint32_t corner = 0; corner < kCorners; ++corner) {
        data.positions.push_back({(corner & 1U) != 0 ? 0.5F : -0.5F, (corner & 2U) != 0 ? 0.5F : -0.5F, (corner & 4U) != 0 ? 0.5F : -0.5F});
    }

    for (const std::array<std::uint32_t, 3>& triangle : kTriangles) {
        data.indices.insert(data.indices.end(), triangle.begin(), triangle.end());
    }

    mesh = Mesh3D::create(*device, data, {.contour = false});
    return mesh;
}

// The ray of a volume ends at the opaque surfaces by itself, so its faces test no depth, and the soft distance only makes the view draw the depth that the ray reads.
Material3D::Options VolumeKit3D::makeMaterialOptions(const Volume3D::Options& options) const {
    Material3D::Options material;
    material.model = options.lit ? Material3D::Model::Lit : Material3D::Model::Unlit;
    material.alphaMode = Material3D::AlphaMode::Blend;
    material.depthWrite = Material3D::DepthWrite::Never;
    material.depthTest = Material3D::DepthTest::Always;
    material.renderOrder = options.renderOrder;
    material.toneMapped = options.toneMapped;
    material.fog = options.fog;
    material.softDistance = 1.0F;
    material.shader = shaders->get("volume3d");
    return material;
}

Material3D VolumeKit3D::makeMaterial(const Volume3D::Options& options) const {
    return Material3D::create(makeMaterialOptions(options));
}

} // namespace haylen::graphics3d
