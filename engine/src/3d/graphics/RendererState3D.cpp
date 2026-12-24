#include "3d/graphics/RendererState3D.hpp"

#include "3d/graphics/CloudVolumes3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

RendererState3D::RendererState3D(graphics::Device& graphics, core::JobSystem& workers, graphics::FrameComposer& frames, const Shaders3D& packages, const RenderSettings3D& settings) : device(graphics), jobs(workers), composer(frames), pipelineWaits(frames.getPipelineWaits()), shaders(packages), lightBudget(settings.lights), quality(settings.quality), depth(DepthConvention3D::of(graphics.getGpu().getCapabilities())), deviceSupport(graphics.getGpu().getCapabilities()) {}

const Mesh3D& RendererState3D::getDrawMesh(const RenderWorld3D::Instances& instances, const DrawItem3D& draw) const noexcept {
    const bool faces = draw.part == DrawItem3D::Part::CapFace || draw.part == DrawItem3D::Part::CapWipe;
    return faces ? capMesh : instances.meshes[draw.place];
}

// The eye of a pass with 1, or the direction that a pass of parallel rays looks along with 0, which its matrix gives through its inverse.
std::array<float, 4> RendererState3D::getRay(const std::array<float, 16>& viewProjection) const {
    const math::Vec4 eye = math::Mat4{viewProjection}.getInverse() * math::Vec4{0.0F, 0.0F, 1.0F, 0.0F};
    const bool parallel = viewProjection[3] == 0.0F && viewProjection[7] == 0.0F && viewProjection[11] == 0.0F;
    if (parallel) {
        const math::Vec3 along = eye.getXyz().getNormalized() * (depth.reversedDepth ? -1.0F : 1.0F);
        return {along.x, along.y, along.z, 0.0F};
    }

    return {eye.x / eye.w, eye.y / eye.w, eye.z / eye.w, 1.0F};
}

// A texture folds its number, the revision of its pixels and, where the GPU draws into it, its last write, and tells whether it streams. The passes of a frame write after its views fold, so what they draw into a texture starts the next frame over.
bool RendererState3D::foldTexture(std::uint64_t& digest, const graphics::Texture& texture) const {
    if (!texture.isValid()) {
        return false;
    }

    const graphics::TextureResource& resource = *texture.getResource();
    digest = ViewState3D::fold(ViewState3D::fold(digest, resource.getId()), resource.getRevision());
    if (resource.isTarget()) {
        digest = ViewState3D::fold(digest, device.getLastWrite(texture));
    }

    return resource.isStreamed();
}

// The pipelines of the surfaces compile asynchronously on a device that compiles them in the background, so the draws of a view start them side by side, and a draw whose pipeline still compiles is skipped and counted.
bool RendererState3D::waitsForPipeline(gpu::Device::Pipeline pipeline) {
    return pipelineWaits.waitsFor(pipeline);
}

// The screen covers the visible area of the frame, and a capture its whole image.
math::Rect2D RendererState3D::getDestination(std::size_t destination) const {
    if (destination == 0) {
        return composer.getViewport().getPixelRect();
    }

    const math::Vec2 size = composer.getCaptureTarget(destination).getSize();
    return {0.0F, 0.0F, size.x, size.y};
}

// An image of a step between the surfaces of a view and its output holds one layer, or a layer for each eye of a view of two eyes, which the steps draw in passes of two views.
graphics::GpuObject<gpu::Device::Image> RendererState3D::makeStepImage(const ViewState3D& view, int width, int height, gpu::Device::PixelFormat format, std::string_view label) {
    const int layers = ViewState3D::getViews(view);
    const gpu::Device::TextureType type = layers > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    return device.makeImage({.type = type, .width = width, .height = height, .layers = layers, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = label});
}

// The draws of a view of a group camera are those of the view leading it, so they draw the runs of its stream.
const RecordStream3D& RendererState3D::getStream(const ViewState3D& view) const noexcept {
    return views[view.leader].stream;
}

// A texel takes the place of each image of the light of the screen that a surface has none of: black for reflections and indirect light that nothing found, and white for shares that hold no light back. An array of a texel for each eye takes it in a pass of two views.
void RendererState3D::prepareScreenTexels() {
    if (blackTexel.isValid()) {
        return;
    }

    constexpr std::size_t kTexelBytes = 4;
    constexpr std::array<std::byte, kTexelBytes * gpu::Device::kMultiviewViews> kBlack{};
    std::array<std::byte, kBlack.size()> white{};
    white.fill(std::byte{0xFF});
    // clang-format off
    const auto make = [&](std::span<const std::byte> layers, std::string_view label) {
        const std::array<std::span<const std::byte>, 1> levels{layers};
        const auto count = static_cast<int>(layers.size() / kTexelBytes);
        return device.makeImage({.type = count > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat, .width = 1, .height = 1, .layers = count, .format = ViewEffect3D::kOcclusionFormat, .levels = levels, .label = label});
    };
    // clang-format on
    blackTexel = make(std::span(kBlack).first(kTexelBytes), "haylen-light3d-black");
    blackLayers = make(kBlack, "haylen-light3d-black-layers");
    whiteTexel = make(std::span(white).first(kTexelBytes), "haylen-light3d-white");
    whiteLayers = make(white, "haylen-light3d-white-layers");
}

// The widths of outlines and contours are in points of the screen, and a view drawn at a resolution scale has fewer pixels in each of them.
float RendererState3D::getViewPixelsPerPoint(const ViewState3D& view) const noexcept {
    return pixelsPerPoint * static_cast<float>(view.width) / static_cast<float>(view.areaWidth);
}

// The numbers of `ViewEffect3D::Reconstruction`: the size of the view and whether its depth is logarithmic, the entries of the projection, stored by columns, that place a point along x and y and give the w of clip space, and the numbers that turn a depth of the depth image into a distance: the entries of the projection that give the depth of clip space with the scale and offset of the range of depth of the graphics API, or the settings of logarithmic depth.
ViewEffect3D::Reconstruction RendererState3D::makeReconstruction(const ViewState3D& view) const noexcept {
    const std::array<float, 16>& projection = view.projection.values;
    const bool negativeOne = depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    ViewEffect3D::Reconstruction reconstruction{
        .size = {static_cast<float>(view.width), static_cast<float>(view.height), 0.0F, view.logarithmicDepth ? 1.0F : 0.0F},
        .projection = {projection[0], projection[5], projection[8], projection[9]},
        .offsets = {projection[12], projection[13], projection[11], projection[15]},
        .depth = {projection[10], projection[14], negativeOne ? 0.5F : 1.0F, negativeOne ? 0.5F : 0.0F},
    };

    if (view.logarithmicDepth) {
        reconstruction.depth = view.logDepth;
    }

    return reconstruction;
}

// The eyes that the steps of a view see in the order of the layers of its images: the view, and the second eye of a pair that draws both eyes in one pass, with the projection that the frame drew through, which holds the jitter of the frame, or the steady projection without it.
std::span<const ViewEffect3D::Eye> RendererState3D::makeEyes(const ViewState3D& view, bool steady, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept {
    const auto count = static_cast<std::size_t>(ViewState3D::getViews(view));
    for (std::size_t index = 0; index < count; ++index) {
        const ViewState3D& eye = index == 0 ? view : views[*view.partner];
        eyes[index] = {.viewMatrix = eye.viewMatrix, .projection = steady ? eye.steadyProjection : eye.projection, .reconstruction = makeReconstruction(eye)};
    }

    return std::span<const ViewEffect3D::Eye>(eyes.data(), count);
}

// The eyes of a view in the frame before, as many as it sees in this frame, which hold this frame where the view has no frame before.
std::span<const ViewEffect3D::Eye> RendererState3D::makePreviousEyes(const ViewState3D& view, std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews>& eyes) const noexcept {
    const auto count = static_cast<std::size_t>(ViewState3D::getViews(view));
    for (std::size_t index = 0; index < count; ++index) {
        const ViewState3D& eye = index == 0 ? view : views[*view.partner];
        eyes[index] = {.viewMatrix = eye.previousViewMatrix, .projection = eye.previousProjection, .reconstruction = eye.previousReconstruction};
    }

    return std::span<const ViewEffect3D::Eye>(eyes.data(), count);
}

// The color of the pass of a view: cleared as the camera says in its first pass and kept in the passes after it, and with several samples, kept for the passes after it, and resolved into the image of the view at the end of its last pass or of a pass that the copy of its light reads, unless a pass of its own resolves them.
gpu::Device::ColorAttachment RendererState3D::getViewColor(const ViewState3D& view, bool first, bool last, bool resolves) const {
    const Camera3D::Clear clear = view.camera.clear;
    const bool clearsColor = clear == Camera3D::Clear::Color || clear == Camera3D::Clear::Image || clear == Camera3D::Clear::Environment;
    const math::Color background = clearsColor ? ViewState3D::getClearLight(view) : math::Color::transparent();
    const gpu::Device::Image image = view.eyeLayer == 0 ? view.stereoColor.get() : view.target.getColorAttachment(0);
    gpu::Device::ColorAttachment color{.image = image, .load = first && !ViewState3D::keepsColors(view) ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = background};
    if (view.samples > 1 && !view.weighted && (last || resolves)) {
        color.store = last && view.target.getOptions().memoryless ? gpu::Device::Store::Discard : gpu::Device::Store::Store;
        color.resolve = view.target.getTexture().getResource()->getImage();
    }

    return color;
}

// The depth of the pass of a view, with the stencil of a view that holds one: cleared in its first pass unless the view keeps the one of the frame before, and kept for the passes after it, for the pass of its surfaces without tone mapping and for a camera that clears nothing.
gpu::Device::DepthStencilAttachment RendererState3D::getViewDepth(const ViewState3D& view, bool first, bool last) const {
    const bool stores = view.camera.clear == Camera3D::Clear::None;
    gpu::Device::Image image = view.weighted ? view.sampleDepth.get() : view.target.getDepthAttachment();
    if (view.eyeLayer == 0) {
        image = view.stereoDepth.get();
    }

    gpu::Device::DepthStencilAttachment attachment{
        .image = image,
        .depthLoad = first && !ViewState3D::keepsDepth(view) ? gpu::Device::Load::Clear : gpu::Device::Load::Keep,
        .depthStore = stores || !last || view.untonedDraws > 0 ? gpu::Device::Store::Store : gpu::Device::Store::Discard,
        .clearDepth = depth.reversedDepth ? 0.0F : 1.0F,
    };
    if (view.stencilDepth) {
        attachment.stencilLoad = attachment.depthLoad;
        attachment.stencilStore = attachment.depthStore;
    }

    return attachment;
}

// The reference of a stencil goes with every pipeline, as the blocks of a draw do, and with every draw whose material names another.
void RendererState3D::applyStencilReference(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, AppliedState3D& applied) {
    if (DrawItem3D::isCap(draw)) {
        applyStencilReference(0, applied);
    } else if (DrawItem3D::testsStencil(view, material)) {
        applyStencilReference(material.getOptions().stencil->reference, applied);
    }
}

void RendererState3D::applyStencilReference(std::uint8_t reference, AppliedState3D& applied) {
    if (applied.stencilReference != reference) {
        device.getGpu().applyStencilReference(reference);
        applied.stencilReference = reference;
    }
}

// A face of a sky or of a probe, a cell of a model atlas or an impostor, a view that traces its paths and one without a perspective show the flat form of the clouds, as every view does by a quality without volumes.
bool RendererState3D::asksForCloudVolume(const ViewState3D& view) const noexcept {
    const bool shown = !view.skyFace && !view.probeFace && !view.impostor && !view.cells && !view.traces;
    if (!shown || !quality.clouds.volumes || view.camera.projection == Camera3D::Projection::Orthographic || !ViewState3D::showsClouds(view)) {
        return false;
    }

    const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
    return CloudVolumes3D::findVolume(options) < options.clouds.size();
}

// The matrix from the corners of the view to the near plane in the world, through the projection and the turn of the view without its position, so the camera of the matrix stands at the origin.
math::Mat4 RendererState3D::getSkyToWorld(const ViewState3D& view) const {
    return getSkyToWorld(view.projection, view.viewMatrix);
}

math::Mat4 RendererState3D::getSkyToWorld(const math::Mat4& projection, const math::Mat4& viewMatrix) const {
    const float nearDepth = depth.reversedDepth ? 1.0F : depth.depthRange == math::Mat4::DepthRange::ZeroToOne ? 0.0F : -1.0F;
    math::Mat4 nearPlane = math::Mat4::identity();
    nearPlane.values[10] = nearDepth;
    return (projection * ViewState3D::getTurn(viewMatrix)).getInverse() * nearPlane;
}

const Quality3D& RendererState3D::getPlannedQuality(const ViewState3D& view) const noexcept {
    return view.prepares && qualityChange ? qualityChange->value : quality;
}

// The captures, the cells, which keep their pictures over many frames, and the views that gather paths of light draw the whole shadows.
ShadowPlanner3D::Shares RendererState3D::getShadowShares(const ViewState3D& view) const noexcept {
    if (view.capture != 0 || view.cells || view.traces) {
        return {};
    }

    return {.sun = adaptation.sunShadowScale, .local = adaptation.localShadowScale};
}

} // namespace haylen::graphics3d
