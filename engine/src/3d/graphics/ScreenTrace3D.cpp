#include "3d/graphics/ScreenTrace3D.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/TilePlace3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

ScreenTrace3D::ScreenTrace3D(graphics::Device& graphics, Source origin, bool spreads, const Denoiser3D::Options& denoising) : device(graphics), source(origin), indirect(spreads), denoiser(graphics, ViewEffect3D::kLightFormat, denoising) {}

void ScreenTrace3D::setDenoising(const Denoiser3D::Options& value) {
    denoiser.setOptions(value);
}

// The image of half the size covers every pixel of the view, so a view of an odd size takes one more row or column, and a view of two eyes keeps a layer of it for each eye.
const ScreenTrace3D::Half& ScreenTrace3D::prepareHalf(std::size_t view, int width, int height, int views) {
    if (view >= halves.size()) {
        halves.resize(view + 1);
    }

    Half& half = halves[view];
    const int halfWidth = (width + 1) / 2;
    const int halfHeight = (height + 1) / 2;
    if (half.image.isValid() && half.width == halfWidth && half.height == halfHeight && half.views == views) {
        return half;
    }

    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    half.image = device.makeImage({.type = type, .width = halfWidth, .height = halfHeight, .layers = views, .format = ViewEffect3D::kLightFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-reflection3d-half"});
    half.width = halfWidth;
    half.height = halfHeight;
    half.views = views;
    return half;
}

std::span<const std::string_view> ScreenTrace3D::getFeatures(Program program) noexcept {
    const std::span<const std::string_view> voxelIndirect(kVoxelIndirectFeatures);
    switch (program) {
    case Program::Reflections:
        return {};
    case Program::Indirect:
        return voxelIndirect.first(1);
    case Program::Upsample:
        return kUpsampleFeatures;
    case Program::VoxelReflections:
        return voxelIndirect.last(1);
    case Program::VoxelIndirect:
        return voxelIndirect;
    }

    return {};
}

ScreenTrace3D::Program ScreenTrace3D::getGathering() const noexcept {
    if (source == Source::Voxels) {
        return indirect ? Program::VoxelIndirect : Program::VoxelReflections;
    }

    return indirect ? Program::Indirect : Program::Reflections;
}

bool ScreenTrace3D::hasSource(const ViewEffect3D::Surfaces& surfaces) const noexcept {
    if (source == Source::Voxels) {
        return surfaces.voxels != nullptr;
    }

    return surfaces.history && surfaces.previousLight.isValid();
}

gpu::Device::Pipeline ScreenTrace3D::getPipeline(graphics::FrameComposer& composer, Program program, int views, ScreenPass3D::Layering layering) {
    const auto index = static_cast<std::size_t>(program);
    std::string& name = programs[static_cast<std::size_t>(views - 1)][index];
    if (name.empty()) {
        name = ScreenPass3D::getVariant(*shader, "reflection3d", getFeatures(program), views);
    }

    return ScreenPass3D::getPipeline(composer, *shader, name, ViewEffect3D::kLightFormat, gpu::Device::ColorMask::All, views, layering);
}

std::array<std::array<float, 4>, 4> ScreenTrace3D::getReprojection(const ViewEffect3D::Eye& eye, const ViewEffect3D::Eye& previous) {
    const math::Mat4 reproject = previous.projection * previous.viewMatrix * eye.viewMatrix.getInverse();
    const std::array<float, 16>& columns = reproject.values;
    return {{{columns[0], columns[1], columns[2], columns[3]}, {columns[4], columns[5], columns[6], columns[7]}, {columns[8], columns[9], columns[10], columns[11]}, {columns[12], columns[13], columns[14], columns[15]}}};
}

// The rows that each eye has of its own take the numbers and the matrix of its camera and the matrix of its frame before, and the rows that the eyes share stay those of the block of one view.
ScreenTrace3D::StereoBlock ScreenTrace3D::makeStereoBlock(const Block& block, std::span<const ViewEffect3D::Eye> eyes, std::span<const ViewEffect3D::Eye> previousEyes) {
    StereoBlock stereo{.settings = block.settings, .halfSize = block.halfSize, .noise = block.noise};
    for (std::size_t eye = 0; eye < eyes.size(); ++eye) {
        const ViewEffect3D::Reconstruction& numbers = eyes[eye].reconstruction;
        const std::array<float, 16>& view = eyes[eye].viewMatrix.values;
        const std::array<std::array<float, 4>, 4> reproject = getReprojection(eyes[eye], previousEyes[eye]);
        stereo.size[eye] = numbers.size;
        stereo.projection[eye] = numbers.projection;
        stereo.offsets[eye] = numbers.offsets;
        stereo.depth[eye] = numbers.depth;
        stereo.viewX[eye] = {view[0], view[4], view[8], view[12]};
        stereo.viewY[eye] = {view[1], view[5], view[9], view[13]};
        stereo.viewZ[eye] = {view[2], view[6], view[10], view[14]};
        stereo.reprojectX[eye] = reproject[0];
        stereo.reprojectY[eye] = reproject[1];
        stereo.reprojectZ[eye] = reproject[2];
        stereo.reprojectW[eye] = reproject[3];
    }

    return stereo;
}

// The rays turn every frame while the denoiser gathers them over the frames, and the light of the frame before reaches the rays through the turn of their points from the space of the camera of this frame into the clip space of the frame before. Settings that changed start the gathering of a still view over, and the rays of a view whose denoiser keeps its result trace nothing. The cones through the voxels turn and gather the same way. A view of two eyes draws every pass as a pass of two views, each eye in its layer through its own numbers, camera and frame before.
bool ScreenTrace3D::render(const ViewEffect3D::Surfaces& surfaces, const Settings& settings, gpu::Device::Image destination) {
    const int views = static_cast<int>(surfaces.eyes.size());
    const bool covers = indirect ? surfaces.written.indirect : surfaces.written.reflections;
    if (!hasSource(surfaces)) {
        // The next frame holds the light of this one, while a volume asks for the frames of its own work and stays empty in a world without surfaces.
        const bool settling = source == Source::Screen;
        if (covers) {
            return settling;
        }

        const gpu::Device::ColorAttachment cleared{.image = destination, .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
        surfaces.composer.beginPass({.colors = std::span(&cleared, 1), .label = "haylen-reflection3d-clear-pass", .views = views});
        surfaces.composer.endPass();
        return settling;
    }

    if (!shader) {
        shader = surfaces.shaders.get("reflection3d");
        shader->prepare(device);
    }

    if (traced != settings) {
        traced = settings;
        denoiser.restart();
    }

    const Half& half = prepareHalf(surfaces.view, surfaces.width, surfaces.height, views);
    const ViewEffect3D::Eye& first = surfaces.eyes.front();
    const std::array<float, 16>& view = first.viewMatrix.values;
    const bool turns = surfaces.motion.isValid();
    const std::array<float, 3> place = TilePlace3D::locate(surfaces.tile, 2);
    const Block block{
        .reconstruction = first.reconstruction,
        .viewX = {view[0], view[4], view[8], view[12]},
        .viewY = {view[1], view[5], view[9], view[13]},
        .viewZ = {view[2], view[6], view[10], view[14]},
        .reproject = getReprojection(first, surfaces.previousEyes.front()),
        .settings = {settings.distance, settings.thickness, settings.roughness, surfaces.farDepth},
        .halfSize = {static_cast<float>(half.width), static_cast<float>(half.height), 0.0F, 0.0F},
        .noise = {turns ? static_cast<float>(surfaces.frame % ViewEffect3D::kNoiseFrames) : 0.0F, place[0], place[1], static_cast<float>(surfaces.tile.reach)},
    };
    const StereoBlock stereo = views > 1 ? makeStereoBlock(block, surfaces.eyes, surfaces.previousEyes) : StereoBlock{};
    const std::span<const std::byte> uniforms = views > 1 ? std::as_bytes(std::span(&stereo, 1)) : std::as_bytes(std::span(&block, 1));

    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings trace;
    trace.textures[kDepthSlot] = surfaces.depth;
    trace.samplers[kDepthSlot] = nearest;
    trace.textures[kNormalsSlot] = surfaces.normals;
    trace.samplers[kNormalsSlot] = nearest;
    std::array<ScreenPass3D::Uniforms, 2> blocks{{{.slot = kBlockSlot, .bytes = uniforms}, {}}};
    std::size_t blockCount = 1;
    if (source == Source::Voxels) {
        surfaces.voxels->bind(trace);
        blocks[1] = {.slot = ViewEffect3D::Voxels::kBlockSlot, .bytes = std::as_bytes(std::span(&surfaces.voxels->block, 1))};
        blockCount = 2;
    } else {
        trace.textures[kPreviousSlot] = surfaces.previousLight;
        trace.samplers[kPreviousSlot] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    }

    const gpu::Device::ColorAttachment rays{.image = half.image.get(), .load = gpu::Device::Load::DontCare};
    if (!denoiser.keeps(surfaces)) {
        ScreenPass3D::drawUniforms(device, surfaces.composer, rays, half.width, half.height, getPipeline(surfaces.composer, getGathering(), views), trace, std::span(blocks).first(blockCount), "haylen-reflection3d-pass", views);
    }

    const gpu::Device::Image denoised = denoiser.denoise(surfaces, half.image.get(), half.width, half.height);
    gpu::Device::Bindings upsample;
    upsample.textures[kDepthSlot] = surfaces.depth;
    upsample.samplers[kDepthSlot] = nearest;
    upsample.textures[kHalfSlot] = denoised;
    upsample.samplers[kHalfSlot] = nearest;
    const gpu::Device::ColorAttachment written{.image = destination, .load = covers ? gpu::Device::Load::Keep : gpu::Device::Load::DontCare};
    const ScreenPass3D::Layering joined = source == Source::Voxels ? ScreenPass3D::Layering::Under : ScreenPass3D::Layering::Over;
    const ScreenPass3D::Layering layering = covers ? joined : ScreenPass3D::Layering::Replace;
    ScreenPass3D::draw(device, surfaces.composer, written, surfaces.width, surfaces.height, getPipeline(surfaces.composer, Program::Upsample, views, layering), upsample, uniforms, "haylen-reflection3d-upsample-pass", views);
    return denoiser.isSettling(surfaces);
}

} // namespace haylen::graphics3d
