#include "haylen/xr/RuntimeImages.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/graphics/Device.hpp"

namespace haylen::xr {

const graphics::RenderTarget& RuntimeImages::find(const SessionClient::Target& target, std::uint64_t frame) {
    const auto found = std::ranges::find_if(images, [&](const Image& image) { return isSameImage(image.target, target); });
    if (found != images.end()) {
        found->used = frame;
        return found->renderTarget;
    }

    images.push_back({.target = target, .renderTarget = device.importRenderTarget(toExternal(target)), .used = frame});
    return images.back().renderTarget;
}

void RuntimeImages::endFrame(std::uint64_t frame) noexcept {
    std::erase_if(images, [frame](const Image& image) { return image.used + kKeptFrames < frame; });
}

bool RuntimeImages::isSameImage(const SessionClient::Target& first, const SessionClient::Target& second) noexcept {
    return first.kind == second.kind && first.color == second.color && first.depth == second.depth && first.layer == second.layer && first.width == second.width && first.height == second.height && first.colorFormat == second.colorFormat && first.depthFormat == second.depthFormat && first.foveation == second.foveation;
}

graphics::RenderTarget::External RuntimeImages::toExternal(const SessionClient::Target& target) {
    const gpu::Device::ExternalImage color{.kind = toKind(target.kind), .handle = target.color, .width = target.width, .height = target.height, .layer = static_cast<int>(target.layer), .layers = static_cast<int>(target.layers), .format = toPixelFormat(target.colorFormat), .foveation = target.foveation, .label = "haylen-xr-color"};
    graphics::RenderTarget::External external{.color = color};
    if (const std::optional<gpu::Device::PixelFormat> depth = toPixelFormat(target.depthFormat)) {
        external.depth = gpu::Device::ExternalImage{.handle = target.depth, .width = target.width, .height = target.height, .layer = static_cast<int>(target.layer), .layers = static_cast<int>(target.layers), .format = *depth, .foveation = target.foveation, .label = "haylen-xr-depth"};
    }

    return external;
}

// The window is no image of a runtime, so only an inline view names it, which never reaches the render targets.
gpu::Device::ExternalImage::Kind RuntimeImages::toKind(SessionClient::TargetKind kind) {
    switch (kind) {
    case SessionClient::TargetKind::Texture:
        return gpu::Device::ExternalImage::Kind::Texture;
    case SessionClient::TargetKind::Cube:
        return gpu::Device::ExternalImage::Kind::Cube;
    case SessionClient::TargetKind::Framebuffer:
        return gpu::Device::ExternalImage::Kind::Framebuffer;
    case SessionClient::TargetKind::Window:
        break;
    }

    throw std::invalid_argument("The XR runtime named the window as an image that the engine draws into apart.");
}

// A runtime names its formats through the contract, so a value outside the enum is a defect of the runtime.
gpu::Device::PixelFormat RuntimeImages::toPixelFormat(SessionClient::ColorFormat format) {
    switch (format) {
    case SessionClient::ColorFormat::Rgba8:
        return gpu::Device::PixelFormat::Rgba8;
    case SessionClient::ColorFormat::Rgba8Srgb:
        return gpu::Device::PixelFormat::Rgba8Srgb;
    case SessionClient::ColorFormat::Bgra8:
        return gpu::Device::PixelFormat::Bgra8;
    case SessionClient::ColorFormat::Rgba16Float:
        return gpu::Device::PixelFormat::Rgba16Float;
    }

    throw std::invalid_argument("The XR runtime named a color format of an image that the engine does not know.");
}

std::optional<gpu::Device::PixelFormat> RuntimeImages::toPixelFormat(SessionClient::DepthFormat format) {
    switch (format) {
    case SessionClient::DepthFormat::None:
        return std::nullopt;
    case SessionClient::DepthFormat::Depth16:
        return gpu::Device::PixelFormat::Depth16;
    case SessionClient::DepthFormat::Depth24Stencil8:
        return gpu::Device::PixelFormat::Depth24Stencil8;
    case SessionClient::DepthFormat::Depth32Float:
        return gpu::Device::PixelFormat::Depth32Float;
    case SessionClient::DepthFormat::Depth32FloatStencil8:
        return gpu::Device::PixelFormat::Depth32FloatStencil8;
    }

    throw std::invalid_argument("The XR runtime named a depth format of an image that the engine does not know.");
}

} // namespace haylen::xr
