#include "3d/graphics/CameraEffect3D.hpp"

#include <algorithm>
#include <array>

#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

CameraEffect3D::Rows CameraEffect3D::getRows(const PostEffect3D::Frame& frame) noexcept {
    return {
        .place = {static_cast<float>(frame.tile.x), static_cast<float>(frame.tile.y), 1.0F / static_cast<float>(frame.tile.width), 1.0F / static_cast<float>(frame.tile.height)},
        .view = {static_cast<float>(frame.width), static_cast<float>(frame.height), 0.0F, frame.compresses ? 1.0F : 0.0F},
    };
}

int CameraEffect3D::getViews(const PostEffect3D::Frame& frame) noexcept {
    return static_cast<int>(frame.eyes.size());
}

// The jitter adds a share of the row of w to the rows of x and y, which the numbers of the reconstruction hold at the columns of z and of the offset, so the column where w is not 0 gives the share.
math::Vec2 CameraEffect3D::getJitter(const PostEffect3D::Frame& frame) noexcept {
    const ViewEffect3D::Eye& eye = frame.eyes.front();
    const ViewEffect3D::Reconstruction& drawn = eye.reconstruction;
    const std::array<float, 16>& steady = eye.projection.values;
    const bool perspective = steady[11] != 0.0F;
    const float w = perspective ? steady[11] : steady[15];
    const float right = perspective ? drawn.projection[2] - steady[8] : drawn.offsets[0] - steady[12];
    const float up = perspective ? drawn.projection[3] - steady[9] : drawn.offsets[1] - steady[13];
    return {right / w * drawn.size[0] * 0.5F, up / w * drawn.size[1] * -0.5F};
}

graphics::Shader& CameraEffect3D::loadShader(graphics::Device& device, const Shaders3D& shaders, std::optional<graphics::Shader>& shader) {
    if (!shader) {
        shader = shaders.get("camera3d");
        shader->prepare(device);
    }

    return *shader;
}

float CameraEffect3D::bound(float pixels, int reach) noexcept {
    return reach > 0 ? std::min(pixels, static_cast<float>(reach)) : pixels;
}

} // namespace haylen::graphics3d
