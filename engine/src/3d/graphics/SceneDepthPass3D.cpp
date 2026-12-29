#include "3d/graphics/SceneDepthPass3D.hpp"

#include <span>
#include <string_view>
#include <utility>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

SceneDepthPass3D::SceneDepthPass3D(graphics::Device& graphics) noexcept : device(graphics) {}

SceneDepth3D::Sight SceneDepthPass3D::getSight(const math::Mat4& viewMatrix, const ViewEffect3D::Reconstruction& reconstruction) noexcept {
    const std::array<float, 16>& values = viewMatrix.values;
    const math::Vec3 right{values[0], values[4], values[8]};
    const math::Vec3 up{values[1], values[5], values[9]};
    const math::Vec3 back{values[2], values[6], values[10]};
    return {.eye = (right * values[12] + up * values[13] + back * values[14]) * -1.0F, .axes = {right, up, back}, .projection = reconstruction.projection, .offsets = reconstruction.offsets};
}

// The image keeps its place while the view keeps its size, and the dispatches that already read the one from before hold it until they ran.
void SceneDepthPass3D::draw(const Request& request) {
    if (!shader) {
        shader = request.shaders.get("scenedepth3d");
        shader->prepare(device);
    }

    static constexpr std::array<std::string_view, 1> kLayer{"layer"};
    const std::span<const std::string_view> features = request.layered ? std::span<const std::string_view>(kLayer) : std::span<const std::string_view>{};
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(request.composer, *shader, "scenedepth3d", features, kFormat, gpu::Device::ColorMask::All, 1);
    if (request.composer.getPipelineWaits().leavesOut(pipeline)) {
        return;
    }

    const int width = static_cast<int>(request.reconstruction.size[0]);
    const int height = static_cast<int>(request.reconstruction.size[1]);
    graphics::Texture image = request.target.getTexture();
    if (!image.isValid() || image.getWidth() != width || image.getHeight() != height) {
        image = device.createAttachment({.width = width, .height = height, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-scenedepth3d"}, "3D depth of a scene", graphics::Texture::Filter::Nearest);
    }

    gpu::Device::Bindings bindings;
    bindings.textures[0] = request.depth;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});

    const Block block{.empty = {request.farDepth, 0.0F, 0.0F, 0.0F}, .reconstruction = request.reconstruction};
    const gpu::Device::ColorAttachment color{.image = image.getResource()->getImage(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, request.composer, color, width, height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-scenedepth3d-pass");
    request.target.take(std::move(image), getSight(request.viewMatrix, request.reconstruction));
}

} // namespace haylen::graphics3d
