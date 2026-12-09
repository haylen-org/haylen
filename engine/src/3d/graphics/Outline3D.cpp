#include "3d/graphics/Outline3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

void Outline3D::begin() noexcept {
    count = 0;
    bounds = {};
    bounded = false;
}

float Outline3D::addStyle(const RenderWorld3D::Outline& outline) {
    const auto kept = std::span(styles.data(), count);
    const auto match = std::ranges::find(kept, outline);
    if (match != kept.end()) {
        return static_cast<float>(match - kept.begin()) / static_cast<float>(kMaxStyles - 1);
    }

    if (count == kMaxStyles) {
        throw std::invalid_argument(std::format("A 3D view draws at most {} different outlines in a frame, and its mesh instances ask for more. Give more of them the same outline, with the same color, width and hidden opacity.", kMaxStyles));
    }

    styles[count] = outline;
    ++count;
    return static_cast<float>(count - 1) / static_cast<float>(kMaxStyles - 1);
}

void Outline3D::addBounds(const math::Rect& pixels) noexcept {
    bounds = bounded ? bounds.merged(pixels) : pixels;
    bounded = true;
}

float Outline3D::getWidestWidth() const noexcept {
    float widest = 0.0F;
    for (std::size_t index = 0; index < count; ++index) {
        widest = std::max(widest, styles[index].width);
    }

    return widest;
}

void Outline3D::prepare(graphics::Device& device, int viewWidth, int viewHeight, int viewSamples, gpu::Device::PixelFormat depthFormat) {
    if (mask.isValid() && width == viewWidth && height == viewHeight && samples == viewSamples) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    width = viewWidth;
    height = viewHeight;
    samples = viewSamples;
    constexpr auto kTarget = gpu::Device::ImageKind::RenderTarget;
    mask = device.own(gpu.makeImage({.width = width, .height = height, .format = kMaskFormat, .kind = kTarget, .label = "haylen-outline3d-mask"}));
    found = device.own(gpu.makeImage({.width = width, .height = height, .format = kMaskFormat, .kind = kTarget, .label = "haylen-outline3d-search"}));
    depth = device.own(gpu.makeImage({.width = width, .height = height, .sampleCount = samples, .format = depthFormat, .kind = gpu::Device::ImageKind::DepthStencil, .transient = true, .label = "haylen-outline3d-depth"}));
    maskSamples = {};
    if (samples > 1) {
        maskSamples = device.own(gpu.makeImage({.width = width, .height = height, .sampleCount = samples, .format = kMaskFormat, .kind = kTarget, .transient = true, .label = "haylen-outline3d-samples"}));
    }
}

void Outline3D::release() noexcept {
    mask = {};
    maskSamples = {};
    depth = {};
    found = {};
    width = 0;
    height = 0;
    samples = 0;
}

gpu::Device::ColorAttachment Outline3D::getMaskAttachment() const noexcept {
    if (samples > 1) {
        return {.image = maskSamples.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Discard, .clear = math::Color::transparent(), .resolve = mask.get()};
    }

    return {.image = mask.get(), .load = gpu::Device::Load::Clear, .store = gpu::Device::Store::Store, .clear = math::Color::transparent()};
}

gpu::Device::DepthStencilAttachment Outline3D::getDepthAttachment(float clearDepth) const noexcept {
    return {.image = depth.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Discard, .clearDepth = clearDepth};
}

// The pixels that no search reaches keep the clear color, which says that no covered pixel lies within the radius.
void Outline3D::search(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, float pixelsPerPoint) const {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, shader, 0, "outline3d_search", kMaskFormat, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment color{.image = found.get(), .clear = math::Color{1.0F, 0.0F, 1.0F, 0.0F}};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-outline3d-search"});

    const int radius = getRadius(pixelsPerPoint);
    const math::Rect pixels{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(bounds.expanded(static_cast<float>(radius)).intersection(pixels));
    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[0] = mask.get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    constexpr std::array<float, 4> kTurn{kIdentity[0], kIdentity[1], kIdentity[4], kIdentity[5]};
    const SearchBlock block{.settings = {static_cast<float>(radius), 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
    gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    composer.endPass();
}

// The colors of the styles take the primaries and the encoding of the output on the CPU, so the edge blends premultiplied over the output of the view as the output blends over what lies behind it.
bool Outline3D::drawEdge(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const {
    const int radius = getRadius(edge.pixelsPerPoint);
    const math::Vec2 scale{edge.area.width / static_cast<float>(width), edge.area.height / static_cast<float>(height)};
    const math::Rect reach = bounds.expanded(static_cast<float>(radius));
    const math::Rect placed{edge.area.x + reach.x * scale.x, edge.area.y + reach.y * scale.y, reach.width * scale.x, reach.height * scale.y};
    const math::Rect scissor = placed.intersection(edge.clip);
    if (scissor.isEmpty()) {
        return false;
    }

    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(edge.area);
    gpu.applyScissor(scissor);
    gpu.applyPipeline(getEdgePipeline(device, shader, edge));

    gpu::Device::Bindings bindings;
    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    bindings.textures[kSearchSlot] = found.get();
    bindings.samplers[kSearchSlot] = nearest;
    bindings.textures[kMaskSlot] = mask.get();
    bindings.samplers[kMaskSlot] = nearest;
    gpu.applyBindings(bindings);

    EdgeBlock block{
        .settings = {edge.rowsFromBottom ? 1.0F : 0.0F, static_cast<float>(radius), static_cast<float>(width), static_cast<float>(height)},
        .area = {edge.area.x, edge.area.y, edge.area.width, edge.area.height},
        .lines = {edge.lines, edge.parity, 0.0F, 0.0F},
    };
    for (std::size_t index = 0; index < count; ++index) {
        const RenderWorld3D::Outline& style = styles[index];
        const math::Color linear = style.color.getLinear();
        const math::Vec3 output = edge.toOutput * math::Vec3{linear.r, linear.g, linear.b};
        std::array<float, 3> channels{std::clamp(output.x, 0.0F, 1.0F), std::clamp(output.y, 0.0F, 1.0F), std::clamp(output.z, 0.0F, 1.0F)};
        if (edge.encodes) {
            for (float& channel : channels) {
                channel = math::ColorSpace::encodeSrgb(channel);
            }
        }

        block.styles[index * 2] = {channels[0], channels[1], channels[2], style.color.a};
        block.styles[index * 2 + 1] = {style.width * edge.pixelsPerPoint, style.hiddenOpacity, 0.0F, 0.0F};
    }

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(kIdentity, gpu.getPassTurns());
    const std::array<float, 4> turn{turned[0], turned[1], turned[4], turned[5]};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(turn)));
    gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    return true;
}

// A distance of the search is a byte of the image of the search, whose largest value says that no covered pixel lies within the radius.
int Outline3D::getRadius(float pixelsPerPoint) const noexcept {
    const auto radius = static_cast<int>(std::ceil(getWidestWidth() * pixelsPerPoint)) + 1;
    return std::clamp(radius, 1, 254);
}

// The pipelines of the edge live with the shader, one for each kind of destination, format, sample count and the channels that the view writes. The swapchain of an opaque window keeps an alpha of 1.
gpu::Device::Pipeline Outline3D::getEdgePipeline(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const {
    const graphics::FramePass& pass = edge.pass;
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const std::uint64_t key = (1ULL << 48U) | (swapchain ? 1U : 0U) | (pass.transparent ? 2U : 0U) | (static_cast<std::uint64_t>(pass.color) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U) | (static_cast<std::uint64_t>(edge.channels) << 32U);
    if (const gpu::Device::Pipeline kept = shader.findPipeline(key); kept.isValid()) {
        return kept;
    }

    using Factor = gpu::Device::BlendFactor;
    const gpu::Device::ColorMask written = swapchain && !pass.transparent ? gpu::Device::ColorMask::Rgb : gpu::Device::ColorMask::All;
    const auto channels = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(written) & static_cast<std::uint8_t>(edge.channels));
    const gpu::Device::ColorTarget color{
        .format = pass.color,
        .writeMask = channels,
        .blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha},
    };
    const graphics::Shader::Program& program = shader.getProgram(device, "outline3d_edge");
    graphics::GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = pass.samples, .swapchain = swapchain, .label = "haylen-outline3d-edge"}));
    return shader.keepPipeline(key, std::move(made));
}

} // namespace haylen::graphics3d
