#include "3d/graphics/CameraEffect3D.hpp"

#include <algorithm>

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
