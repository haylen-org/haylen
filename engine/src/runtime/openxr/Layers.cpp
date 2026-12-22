#include "runtime/openxr/Layers.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Rect2D.hpp"
#include "runtime/openxr/Conversions.hpp"

namespace haylen::platform::openxr {

Layers::Layers(const Instance& owner, const Start& start) : instance(owner), session(start.session), binding(start.binding), format(start.format), maxLayers(start.maxLayers) {}

std::uint32_t Layers::countComposed(const haylen::xr::SessionClient::LayerShape& shape) noexcept {
    return shape.layout == haylen::xr::SessionClient::LayerLayout::Mono ? 1U : 2U;
}

void Layers::requireKind(haylen::xr::SessionClient::LayerKind kind) const {
    const char* extension = nullptr;
    switch (kind) {
    case haylen::xr::SessionClient::LayerKind::Quad:
        return;
    case haylen::xr::SessionClient::LayerKind::Cylinder:
        extension = XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME;
        break;
    case haylen::xr::SessionClient::LayerKind::Equirect:
        extension = XR_KHR_COMPOSITION_LAYER_EQUIRECT2_EXTENSION_NAME;
        break;
    case haylen::xr::SessionClient::LayerKind::Cube:
        extension = XR_KHR_COMPOSITION_LAYER_CUBE_EXTENSION_NAME;
        break;
    }

    if (!instance.hasExtension(extension)) {
        const std::string name(core::EnumNames<haylen::xr::SessionClient::LayerKind>::name(kind));
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" composes no layers of the kind \"" + name + "\", so the 3D renderer draws them into the views.");
    }
}

// The views take one layer of the frame, and the layers of the session the rest that the runtime composes.
std::uint64_t Layers::add(const haylen::xr::SessionClient::LayerShape& shape, XrSpace space) {
    requireKind(shape.kind);
    std::uint32_t used = 1;
    for (const Layer& layer : layers) {
        used += countComposed(layer.shape);
    }

    if (used + countComposed(shape) > maxLayers) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" composes at most " + std::to_string(maxLayers) + " layers in a frame, the views included, so the 3D renderer draws this layer into the views.");
    }

    const bool cube = shape.kind == haylen::xr::SessionClient::LayerKind::Cube;
    const XrSwapchainCreateInfo info{
        .type = XR_TYPE_SWAPCHAIN_CREATE_INFO,
        .next = nullptr,
        .createFlags = 0,
        .usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT,
        .format = binding.toFormat(format),
        .sampleCount = 1,
        .width = shape.pixelWidth,
        .height = shape.pixelHeight,
        .faceCount = cube ? 6U : 1U,
        .arraySize = 1,
        .mipCount = 1,
    };
    XrSwapchain made = XR_NULL_HANDLE;
    gpu::openxr::Results::check(xrCreateSwapchain(session, &info, &made), "make the swapchain of a layer");

    Layer added{.id = nextLayer, .shape = shape, .space = space, .swapchain = Handle<XrSwapchain, &xrDestroySwapchain>(made), .images = {}};
    added.images = binding.readImages(made);
    layers.push_back(std::move(added));
    return nextLayer++;
}

void Layers::update(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape) {
    Layer& found = find(layer);
    const haylen::xr::SessionClient::LayerShape& taken = found.shape;
    if (shape.kind != taken.kind || shape.layout != taken.layout || shape.space != taken.space || shape.pixelWidth != taken.pixelWidth || shape.pixelHeight != taken.pixelHeight) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A layer of the session of OpenXR keeps its kind, its layout, its space and the size of its image.");
    }

    found.shape = shape;
}

// A cube holds its six faces in one image, which every face of the frame shares.
haylen::xr::SessionClient::Target Layers::getTarget(std::uint64_t layer, std::uint32_t face) {
    Layer& found = find(layer);
    const bool cube = found.shape.kind == haylen::xr::SessionClient::LayerKind::Cube;
    if (face >= (cube ? 6U : 1U)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The layer " + std::to_string(layer) + " of the session of OpenXR has no face " + std::to_string(face) + ".");
    }

    acquire(found);
    const auto colorFormat = format == gpu::Device::PixelFormat::Rgba16Float ? haylen::xr::SessionClient::ColorFormat::Rgba16Float : haylen::xr::SessionClient::ColorFormat::Rgba8Srgb;
    const math::Rect2D viewport{0.0F, 0.0F, static_cast<float>(found.shape.pixelWidth), static_cast<float>(found.shape.pixelHeight)};
    return {
        .kind = cube ? haylen::xr::SessionClient::TargetKind::Cube : haylen::xr::SessionClient::TargetKind::Texture,
        .api = binding.getApi(),
        .color = found.images[found.acquired],
        .depth = 0,
        .colorFormat = colorFormat,
        .depthFormat = haylen::xr::SessionClient::DepthFormat::None,
        .width = static_cast<std::int32_t>(found.shape.pixelWidth),
        .height = static_cast<std::int32_t>(found.shape.pixelHeight),
        .layer = face,
        .layers = cube ? 6U : 1U,
        .viewport = viewport,
    };
}

void Layers::acquire(Layer& layer) {
    if (layer.held) {
        return;
    }

    const XrSwapchainImageAcquireInfo acquireInfo{.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO, .next = nullptr};
    gpu::openxr::Results::check(xrAcquireSwapchainImage(layer.swapchain.get(), &acquireInfo, &layer.acquired), "hand out the image of a layer");
    layer.held = true;
    const XrSwapchainImageWaitInfo wait{.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, .next = nullptr, .timeout = XR_INFINITE_DURATION};
    gpu::openxr::Results::check(xrWaitSwapchainImage(layer.swapchain.get(), &wait), "wait for the image of a layer");
}

// A layer that holds an image of the frame gives it back before its swapchain goes.
void Layers::remove(std::uint64_t layer) {
    Layer& found = find(layer);
    if (found.held) {
        const XrSwapchainImageReleaseInfo releaseInfo{.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO, .next = nullptr};
        gpu::openxr::Results::check(xrReleaseSwapchainImage(found.swapchain.get(), &releaseInfo), "take back the image of a layer");
    }

    std::erase_if(layers, [layer](const Layer& entry) { return entry.id == layer; });
}

void Layers::release() {
    for (Layer& layer : layers) {
        if (std::exchange(layer.held, false)) {
            const XrSwapchainImageReleaseInfo releaseInfo{.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO, .next = nullptr};
            gpu::openxr::Results::check(xrReleaseSwapchainImage(layer.swapchain.get(), &releaseInfo), "take back the image of a layer");
            layer.shown = true;
        }
    }
}

// A stereo layer shows the left or the top half of its image to the left eye and the right or the bottom half to the right eye, as two layers of the frame.
void Layers::compose(std::vector<const XrCompositionLayerBaseHeader*>& frameLayers) {
    composed.clear();
    composed.reserve(layers.size() * 2);
    for (const Layer& layer : layers) {
        if (!layer.shown) {
            continue;
        }

        const auto width = static_cast<std::int32_t>(layer.shape.pixelWidth);
        const auto height = static_cast<std::int32_t>(layer.shape.pixelHeight);
        if (layer.shape.layout == haylen::xr::SessionClient::LayerLayout::Mono) {
            const XrSwapchainSubImage whole{.swapchain = layer.swapchain.get(), .imageRect = {.offset = {.x = 0, .y = 0}, .extent = {.width = width, .height = height}}, .imageArrayIndex = 0};
            composed.push_back(describe(layer, XR_EYE_VISIBILITY_BOTH, whole));
            continue;
        }

        const bool across = layer.shape.layout == haylen::xr::SessionClient::LayerLayout::SideBySide;
        const std::int32_t halfWidth = across ? width / 2 : width;
        const std::int32_t halfHeight = across ? height : height / 2;
        const XrSwapchainSubImage left{.swapchain = layer.swapchain.get(), .imageRect = {.offset = {.x = 0, .y = 0}, .extent = {.width = halfWidth, .height = halfHeight}}, .imageArrayIndex = 0};
        const XrSwapchainSubImage right{.swapchain = layer.swapchain.get(), .imageRect = {.offset = {.x = across ? halfWidth : 0, .y = across ? 0 : halfHeight}, .extent = {.width = across ? width - halfWidth : width, .height = across ? height : height - halfHeight}}, .imageArrayIndex = 0};
        composed.push_back(describe(layer, XR_EYE_VISIBILITY_LEFT, left));
        composed.push_back(describe(layer, XR_EYE_VISIBILITY_RIGHT, right));
    }

    for (const Composition& composition : composed) {
        frameLayers.push_back(std::visit([](const auto& described) { return reinterpret_cast<const XrCompositionLayerBaseHeader*>(&described); }, composition));
    }
}

// The engine draws the images of layers with their alpha premultiplied, which the runtime blends over the views.
Layers::Composition Layers::describe(const Layer& layer, XrEyeVisibility eye, const XrSwapchainSubImage& image) noexcept {
    constexpr XrCompositionLayerFlags kFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    const haylen::xr::SessionClient::LayerShape& shape = layer.shape;
    const XrPosef pose = Conversions::toXrPose(shape.pose);
    switch (shape.kind) {
    case haylen::xr::SessionClient::LayerKind::Quad:
        return XrCompositionLayerQuad{.type = XR_TYPE_COMPOSITION_LAYER_QUAD, .next = nullptr, .layerFlags = kFlags, .space = layer.space, .eyeVisibility = eye, .subImage = image, .pose = pose, .size = {.width = shape.width, .height = shape.height}};
    case haylen::xr::SessionClient::LayerKind::Cylinder:
        return XrCompositionLayerCylinderKHR{.type = XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR, .next = nullptr, .layerFlags = kFlags, .space = layer.space, .eyeVisibility = eye, .subImage = image, .pose = pose, .radius = shape.radius, .centralAngle = shape.centralAngle, .aspectRatio = shape.aspectRatio};
    case haylen::xr::SessionClient::LayerKind::Equirect:
        return XrCompositionLayerEquirect2KHR{
            .type = XR_TYPE_COMPOSITION_LAYER_EQUIRECT2_KHR,
            .next = nullptr,
            .layerFlags = kFlags,
            .space = layer.space,
            .eyeVisibility = eye,
            .subImage = image,
            .pose = pose,
            .radius = shape.radius,
            .centralHorizontalAngle = shape.centralHorizontalAngle,
            .upperVerticalAngle = shape.upperVerticalAngle,
            .lowerVerticalAngle = shape.lowerVerticalAngle,
        };
    case haylen::xr::SessionClient::LayerKind::Cube:
        break;
    }

    return XrCompositionLayerCubeKHR{.type = XR_TYPE_COMPOSITION_LAYER_CUBE_KHR, .next = nullptr, .layerFlags = kFlags, .space = layer.space, .eyeVisibility = eye, .swapchain = image.swapchain, .imageArrayIndex = 0, .orientation = pose.orientation};
}

Layers::Layer& Layers::find(std::uint64_t layer) {
    const auto found = std::ranges::find(layers, layer, &Layer::id);
    if (found == layers.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR has no layer " + std::to_string(layer) + ".");
    }

    return *found;
}

} // namespace haylen::platform::openxr
