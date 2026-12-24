#include "3d/graphics/ImageTransitions3D.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

std::size_t ImageTransitions3D::addTransition(const Renderer3D::Transition& transition) {
    transitions.push_back({.transition = transition, .area = shared.getDestination(shared.composer.getCurrentDestination())});
    return transitions.size() - 1;
}

void ImageTransitions3D::endTransitions() {
    transitions.clear();
    lensImages.resize(lenses.size());
    lenses.clear();
}

// The transition replaces the pixels of the destination with the mix of its images, so the frame under it shows only through the images.
void ImageTransitions3D::compositeTransition(const TransitionDraw& draw, const graphics::FramePass& pass) {
    if (!transitionShader) {
        transitionShader = shared.shaders.get("transition3d");
        transitionShader->prepare(shared.device);
    }

    const Renderer3D::Transition& transition = draw.transition;
    const graphics::RenderTarget& outgoing = transition.frames.outgoing;
    const graphics::RenderTarget& incoming = transition.frames.incoming;
    gpu::Device& gpu = shared.device.getGpu();
    gpu.applyViewport(draw.area);
    gpu.applyScissor(draw.area.intersection(pass.bounds));
    gpu.applyPipeline(viewOutput.getCoverPipeline(*transitionShader, "transition3d", pass));

    const gpu::Device::Sampler linear = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Sampler nearest = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings bindings;
    bindings.textures[0] = outgoing.getTexture().getResource()->getImage();
    bindings.samplers[0] = linear;
    bindings.textures[1] = incoming.getTexture().getResource()->getImage();
    bindings.samplers[1] = linear;
    bindings.textures[2] = outgoing.getDepthTexture().getResource()->getImage();
    bindings.samplers[2] = nearest;
    bindings.textures[3] = incoming.getDepthTexture().getResource()->getImage();
    bindings.samplers[3] = nearest;
    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(ViewImages3D::kIdentity, gpu.getPassTurns());
    const ViewOutput3D::TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    const math::Color color = transition.color;
    const TransitionBlock block{
        .settings = {static_cast<float>(transition.kind), std::clamp(transition.progress, 0.0F, 1.0F), kTransitionEdge, 0.0F},
        .color = {color.r, color.g, color.b, color.a},
        .outgoing = targetDepth.getTransitionRows(outgoing),
        .incoming = targetDepth.getTransitionRows(incoming),
    };
    gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&block, 1)));
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
}

// The tangents of the left and the top edge and the whole width and height between the edges, downward as the pixels of an image run.
std::array<float, 4> ImageTransitions3D::makeTangents(const Camera3D::Edges& edges) noexcept {
    const float left = std::tan(edges.left);
    const float top = std::tan(edges.top);
    return {left, -top, std::tan(edges.right) - left, top - std::tan(edges.bottom)};
}

// The first eye takes the left half of the view, and each eye joins the frame as a view of an image of its own and an entry that bends the image against its lens.
void ImageTransitions3D::drawLenses(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const ViewPlanner3D::Placement& placed, const math::Rect2D& destination, const Renderer3D::ViewOptions& options) {
    const math::Rect2D& area = placed.area;
    const math::Rect2D shown = camera.scissor ? ViewState3D::placePart(*camera.scissor, destination).intersection(area) : area;
    const math::Rect2D first{area.x, area.y, std::round(area.width * 0.5F), area.height};
    const math::Rect2D second{first.getRight(), area.y, std::max(1.0F, area.width - first.width), area.height};
    const bool swapped = camera.stereo->swapEyes;
    drawLens(renderer, world, camera, swapped ? Camera3D::Eye::Right : Camera3D::Eye::Left, placed, {.area = first, .scissor = shown}, options);
    drawLens(renderer, world, camera, swapped ? Camera3D::Eye::Left : Camera3D::Eye::Right, placed, {.area = second, .scissor = shown}, options);
}

// The image of an eye holds a pixel for each pixel of the display at the center of the lens, where the eye looks most and the lens magnifies least.
void ImageTransitions3D::drawLens(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, Camera3D::Eye eye, const ViewPlanner3D::Placement& placed, LensDraw draw, const Renderer3D::ViewOptions& options) {
    const Camera3D::Lenses& viewer = camera.stereo->lenses;
    const float aspect = placed.size.x / placed.size.y;
    draw.block.display = makeTangents(viewer.getDisplayEdges(eye, aspect));
    draw.block.image = makeTangents(viewer.getEyeEdges(eye, aspect));
    draw.block.lens = {viewer.distortion.x, viewer.distortion.y, viewer.aberration.x, viewer.aberration.y};

    const float pixels = placed.size.x * viewer.displayDistance / viewer.displayWidth;
    const auto largest = static_cast<float>(shared.device.getGpu().getCapabilities().maxImageSize);
    const math::Vec2 size{std::clamp(std::round(draw.block.image[2] * pixels), 1.0F, largest), std::clamp(std::round(draw.block.image[3] * pixels), 1.0F, largest)};
    const std::size_t index = lenses.size();
    if (index == lensImages.size()) {
        lensImages.emplace_back();
    }

    graphics::RenderTarget& image = lensImages[index];
    const int width = static_cast<int>(size.x);
    const int height = static_cast<int>(size.y);
    if (!image.isValid() || image.getWidth() != width || image.getHeight() != height) {
        image = shared.device.createRenderTarget(width, height, {.filter = graphics::Texture::Filter::Linear}, {.announcesLoss = false});
    }

    Camera3D through = camera;
    through.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    through.scissor.reset();
    const math::Rect2D whole{0.0F, 0.0F, size.x, size.y};
    const ViewSight3D sight{.camera = &through, .position = camera.getEyePosition(eye), .width = width, .height = height, .viewMatrix = camera.getEyeViewMatrix(eye), .projection = camera.getEyeProjectionMatrix(eye, placed.size, shared.depth.depthRange, shared.depth.reversedDepth), .area = whole, .eye = eye, .feedsWorld = options.feedsWorld, .without = ViewState3D::getWithout(options)};
    shared.captureInto(image, math::Color::black(), [&] { shared.composer.addEntry(renderer, viewPlanner.addView(world, sight, whole, placed.samples, placed.format), std::nullopt); });

    draw.image = image;
    lenses.push_back(std::move(draw));
    shared.composer.addEntry(renderer, kLensEntry + index, options.order);
}

void ImageTransitions3D::compositeLens(const LensDraw& draw, const graphics::FramePass& pass) {
    const math::Rect2D clip = draw.area.intersection(draw.scissor).intersection(pass.bounds);
    if (clip.isEmpty()) {
        return;
    }

    if (!lensShader) {
        lensShader = shared.shaders.get("lens3d");
        lensShader->prepare(shared.device);
    }

    gpu::Device& gpu = shared.device.getGpu();
    gpu.applyViewport(draw.area);
    gpu.applyScissor(clip);
    gpu.applyPipeline(viewOutput.getCoverPipeline(*lensShader, "lens3d", pass));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = draw.image.getTexture().getResource()->getImage();
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(ViewImages3D::kIdentity, gpu.getPassTurns());
    const ViewOutput3D::TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&draw.block, 1)));
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
}

} // namespace haylen::graphics3d
