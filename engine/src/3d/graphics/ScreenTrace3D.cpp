#include "3d/graphics/ScreenTrace3D.hpp"

#include <span>
#include <string_view>

#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/TilePlace3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

ScreenTrace3D::ScreenTrace3D(graphics::Device& graphics, bool spreads, const Denoiser3D::Options& denoising) : device(graphics), indirect(spreads), denoiser(graphics, ViewEffect3D::kLightFormat, denoising) {}

void ScreenTrace3D::setDenoising(const Denoiser3D::Options& value) {
    denoiser.setOptions(value);
}

const ScreenTrace3D::Half& ScreenTrace3D::prepareHalf(std::size_t view, int width, int height) {
    if (view >= halves.size()) {
        halves.resize(view + 1);
    }

    Half& half = halves[view];
    const int halfWidth = (width + 1) / 2;
    const int halfHeight = (height + 1) / 2;
    if (half.image.isValid() && half.width == halfWidth && half.height == halfHeight) {
        return half;
    }

    half.image = device.own(device.getGpu().makeImage({.width = halfWidth, .height = halfHeight, .format = ViewEffect3D::kLightFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-reflection3d-half"}));
    half.width = halfWidth;
    half.height = halfHeight;
    return half;
}

// The rays turn every frame while the denoiser gathers them over the frames, and the light of the frame before reaches the rays through the turn of their points from the space of the camera of this frame into the clip space of the frame before. Settings that changed start the gathering of a still view over, and the rays of a view whose denoiser keeps its result trace nothing.
bool ScreenTrace3D::render(const ViewEffect3D::Surfaces& surfaces, const Settings& settings, gpu::Device::Image destination) {
    if (!surfaces.history || !surfaces.previousLight.isValid()) {
        const gpu::Device::ColorAttachment cleared{.image = destination, .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
        surfaces.composer.beginPass({.colors = std::span(&cleared, 1), .label = "haylen-reflection3d-clear-pass"});
        surfaces.composer.endPass();
        return true;
    }

    if (!shader) {
        shader = surfaces.shaders.get("reflection3d");
        shader->prepare(device);
    }

    if (traced != settings) {
        traced = settings;
        denoiser.restart();
    }

    const Half& half = prepareHalf(surfaces.view, surfaces.width, surfaces.height);
    const std::array<float, 16>& view = surfaces.viewMatrix.values;
    const math::Mat4 reproject = surfaces.previousProjection * surfaces.previousViewMatrix * surfaces.viewMatrix.getInverse();
    const std::array<float, 16>& columns = reproject.values;
    const bool turns = surfaces.motion.isValid();
    const std::array<float, 3> place = TilePlace3D::locate(surfaces.tile, 2);
    const Block block{
        .reconstruction = surfaces.reconstruction,
        .viewX = {view[0], view[4], view[8], 0.0F},
        .viewY = {view[1], view[5], view[9], 0.0F},
        .viewZ = {view[2], view[6], view[10], 0.0F},
        .reproject = {{{columns[0], columns[1], columns[2], columns[3]}, {columns[4], columns[5], columns[6], columns[7]}, {columns[8], columns[9], columns[10], columns[11]}, {columns[12], columns[13], columns[14], columns[15]}}},
        .settings = {settings.distance, settings.thickness, settings.maxRoughness, surfaces.farDepth},
        .halfSize = {static_cast<float>(half.width), static_cast<float>(half.height), 0.0F, 0.0F},
        .noise = {turns ? static_cast<float>(surfaces.frame % ViewEffect3D::kNoiseFrames) : 0.0F, place[0], place[1], static_cast<float>(surfaces.tile.reach)},
    };

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings trace;
    trace.textures[kDepthSlot] = surfaces.depth;
    trace.samplers[kDepthSlot] = nearest;
    trace.textures[kNormalsSlot] = surfaces.normals;
    trace.samplers[kNormalsSlot] = nearest;
    trace.textures[kPreviousSlot] = surfaces.previousLight;
    trace.samplers[kPreviousSlot] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const std::string_view program = indirect ? "reflection3d_indirect" : "reflection3d";
    const gpu::Device::ColorAttachment rays{.image = half.image.get(), .load = gpu::Device::Load::DontCare};
    if (!denoiser.keeps(surfaces)) {
        ScreenPass3D::draw(device, surfaces.composer, rays, half.width, half.height, ScreenPass3D::getPipeline(device, *shader, indirect ? 1U : 0U, program, ViewEffect3D::kLightFormat, gpu::Device::ColorMask::All), trace, std::as_bytes(std::span(&block, 1)), "haylen-reflection3d-pass");
    }

    const gpu::Device::Image denoised = denoiser.denoise(surfaces, half.image.get(), half.width, half.height);
    gpu::Device::Bindings upsample;
    upsample.textures[kDepthSlot] = surfaces.depth;
    upsample.samplers[kDepthSlot] = nearest;
    upsample.textures[kHalfSlot] = denoised;
    upsample.samplers[kHalfSlot] = nearest;
    const gpu::Device::ColorAttachment written{.image = destination, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, surfaces.composer, written, surfaces.width, surfaces.height, ScreenPass3D::getPipeline(device, *shader, 2, "reflection3d_upsample", ViewEffect3D::kLightFormat, gpu::Device::ColorMask::All), upsample, std::as_bytes(std::span(&block, 1)), "haylen-reflection3d-upsample-pass");
    return denoiser.isSettling(surfaces);
}

} // namespace haylen::graphics3d
