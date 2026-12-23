#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "3d/graphics/VolumeImage3D.hpp"
#include "3d/graphics/VolumeTables3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class Shaders3D;

// What the volumes of an engine draw with together: the box whose inner faces start their rays, the values of each data on the GPU, and whether the noise of one drifted in the frame, which asks for the next one.
class VolumeKit3D final {
  public:
    VolumeKit3D(graphics::Device& graphicsDevice, const Shaders3D& shaderPackages) noexcept;

    // Lets go of the device and the mesh, before they end. Volumes that a script still holds draw no more.
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept {
        return device != nullptr;
    }

    // Throws `std::invalid_argument` for data that the 3D textures of the device do not hold.
    void check(const VolumeData3D& data) const;

    [[nodiscard]] std::shared_ptr<VolumeImage3D> getImage(const std::shared_ptr<const VolumeData3D>& data);
    [[nodiscard]] std::shared_ptr<VolumeTables3D> makeTables() const;

    // The box of one meter around its origin, whose faces look inward.
    [[nodiscard]] const Mesh3D& getMesh();
    [[nodiscard]] Material3D makeMaterial(const Volume3D::Options& options) const;
    [[nodiscard]] Material3D::Options makeMaterialOptions(const Volume3D::Options& options) const;

    [[nodiscard]] graphics::Device& getDevice() const noexcept {
        return *device;
    }

    void noteDrift() noexcept {
        drifted = true;
    }

    // Whether a volume that drew since the last call drifts.
    [[nodiscard]] bool takeDrift() noexcept {
        return std::exchange(drifted, false);
    }

    // The faces of a box by the corners of its triangles, whose bits are the largest side along x, y and z, seen from inside.
    static constexpr std::array<std::array<std::uint32_t, 3>, 12> kTriangles{{{0, 1, 3}, {0, 3, 2}, {4, 7, 5}, {4, 6, 7}, {0, 5, 1}, {0, 4, 5}, {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 5, 7}, {1, 7, 3}}};

  private:
    graphics::Device* device = nullptr;
    const Shaders3D* shaders = nullptr;
    Mesh3D mesh;
    std::vector<std::weak_ptr<VolumeImage3D>> images;
    bool drifted = false;
};

} // namespace haylen::graphics3d
