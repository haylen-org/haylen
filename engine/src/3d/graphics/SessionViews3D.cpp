#include "3d/graphics/SessionViews3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>

#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/GpuApi.hpp"

namespace haylen::graphics3d {

// The views that share one image draw into it as one group, and a frame that nobody sees draws nothing.
void SessionViews3D::render(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, const Camera3D& camera, const Renderer3D::SessionOptions& options, std::uint64_t frame) {
    if (camera.stereo) {
        throw std::invalid_argument("The camera of an XR session draws the eyes that the runtime gives, so it takes no stereo.");
    }

    const std::span<const xr::Session::Target> targets = session.getTargets();
    if (targets.size() > kMaxViews) {
        throw std::invalid_argument("The frame of the XR session has more views than the 3D renderer draws.");
    }

    const std::string_view api = core::EnumNames<gpu::Device::Api>::name(device.getGpu().getApi());
    for (const xr::Session::Target& target : targets) {
        const bool window = target.kind == xr::SessionClient::TargetKind::Window;
        if (!window && core::EnumNames<platform::GpuApi>::name(target.api) != api) {
            throw std::invalid_argument("The XR runtime \"" + session.getRuntime() + "\" hands images of the graphics API \"" + std::string(core::EnumNames<platform::GpuApi>::name(target.api)) + "\", while the app draws through \"" + std::string(api) + "\".");
        }
    }

    if (!targets.empty()) {
        placeEyes(session, camera);
        placeGroup(camera);
    }

    for (std::size_t index = 0; index < targets.size(); ++index) {
        const auto earlier = targets.begin() + static_cast<std::ptrdiff_t>(index);
        const bool first = std::none_of(targets.begin(), earlier, [&](const xr::Session::Target& other) { return isSameImage(other, targets[index]); });
        if (first) {
            drawImage(renderer, world, session, index, options, frame);
        }
    }

    if (options.mirror && !targets.empty()) {
        mirror(renderer, world, camera, options);
    }
}

// Each eye looks from the camera moved and turned by the pose of its view, through the angles of its edges, into its viewport of its image.
void SessionViews3D::placeEyes(const xr::Session& session, const Camera3D& camera) {
    const std::span<const xr::Session::View> views = session.getViews();
    const std::span<const xr::Session::Target> targets = session.getTargets();
    viewCount = targets.size();
    for (std::size_t index = 0; index < viewCount; ++index) {
        const xr::Session::View& view = views[index];
        const xr::Session::Target& target = targets[index];
        Camera3D& eye = eyes[index];
        eye = camera;
        eye.position = camera.position + camera.rotation.rotate(view.pose.position);
        eye.rotation = camera.rotation * view.pose.orientation;
        eye.projection = Camera3D::Projection::Frustum;
        eye.edges = {.left = view.fov.x, .right = view.fov.y, .bottom = view.fov.w, .top = view.fov.z};
        const auto width = static_cast<float>(target.width);
        const auto height = static_cast<float>(target.height);
        eye.viewport = {target.viewport.x / width, target.viewport.y / height, target.viewport.width / width, target.viewport.height / height};
        eye.scissor.reset();
    }
}

// The group camera looks from behind the eyes, as far back as the outer edges of the eyes need to meet its own edges, so its sight holds the sight of every eye from its near plane on.
void SessionViews3D::placeGroup(const Camera3D& camera) {
    const std::span<const Camera3D> placed(eyes.data(), viewCount);
    math::Vec3 middle;
    Camera3D::Edges edges = placed.front().edges;
    for (const Camera3D& eye : placed) {
        middle = middle + eye.position;
        edges.left = std::min(edges.left, eye.edges.left);
        edges.right = std::max(edges.right, eye.edges.right);
        edges.bottom = std::min(edges.bottom, eye.edges.bottom);
        edges.top = std::max(edges.top, eye.edges.top);
    }

    middle = middle / static_cast<float>(viewCount);
    const math::Quat head = placed.front().rotation;
    const math::Quat inverse = head.getInverse();
    float back = 0.0F;
    for (const Camera3D& eye : placed) {
        const math::Vec3 offset = inverse.rotate(eye.position - middle);
        const float sideways = std::abs(offset.x) / std::tan(std::abs(offset.x < 0.0F ? edges.left : edges.right));
        const float upwards = std::abs(offset.y) / std::tan(std::abs(offset.y < 0.0F ? edges.bottom : edges.top));
        back = std::max({back, offset.x == 0.0F ? 0.0F : sideways, offset.y == 0.0F ? 0.0F : upwards});
    }

    group = camera;
    group.position = middle + head.rotate(math::Vec3{0.0F, 0.0F, back});
    group.rotation = head;
    group.projection = Camera3D::Projection::Frustum;
    group.edges = edges;
    group.nearPlane = camera.nearPlane + back;
    group.farPlane = camera.farPlane + back;
    group.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    group.scissor.reset();
}

// The window takes the views of an inline session as the destination of the frame, and every other image is a capture of its own.
void SessionViews3D::drawImage(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, std::size_t first, const Renderer3D::SessionOptions& options, std::uint64_t frame) {
    const std::span<const xr::Session::Target> targets = session.getTargets();
    const xr::Session::Target& image = targets[first];
    std::size_t count = 0;
    for (std::size_t index = first; index < targets.size(); ++index) {
        if (isSameImage(targets[index], image)) {
            drawn[count] = &eyes[index];
            ++count;
        }
    }

    const std::span<const Camera3D* const> subcameras(drawn.data(), count);
    const Renderer3D::ViewOptions viewOptions{.order = options.order};
    if (image.kind == xr::SessionClient::TargetKind::Window) {
        renderer.renderGroup(world, group, subcameras, viewOptions);
        return;
    }

    composer.beginCapture(findTarget(image, frame));
    renderer.renderGroup(world, group, subcameras, viewOptions);
    composer.endCapture();
}

// The mirror shows the first eye with its vertical field of view in the shape of the viewport of the camera, so the window never stretches it.
void SessionViews3D::mirror(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const Renderer3D::SessionOptions& options) {
    const Camera3D& eye = eyes.front();
    mirrored = eye;
    mirrored.projection = Camera3D::Projection::Perspective;
    mirrored.fieldOfView = eye.edges.top - eye.edges.bottom;
    mirrored.fovAxis = Camera3D::FovAxis::Vertical;
    mirrored.viewport = camera.viewport;
    mirrored.scissor = camera.scissor;
    renderer.render(world, mirrored, {.order = options.order});
}

const graphics::RenderTarget& SessionViews3D::findTarget(const xr::Session::Target& target, std::uint64_t frame) {
    const auto found = std::ranges::find_if(images, [&](const Image& image) { return isSameImage(image.target, target); });
    if (found != images.end()) {
        found->used = frame;
        return found->renderTarget;
    }

    images.push_back({.target = target, .renderTarget = device.importRenderTarget(toExternal(target)), .used = frame});
    return images.back().renderTarget;
}

void SessionViews3D::endFrame(std::uint64_t frame) noexcept {
    std::erase_if(images, [frame](const Image& image) { return image.used + kKeptFrames < frame; });
}

bool SessionViews3D::isSameImage(const xr::Session::Target& first, const xr::Session::Target& second) noexcept {
    return first.kind == second.kind && first.color == second.color && first.depth == second.depth && first.layer == second.layer && first.width == second.width && first.height == second.height && first.colorFormat == second.colorFormat && first.depthFormat == second.depthFormat;
}

graphics::RenderTarget::External SessionViews3D::toExternal(const xr::Session::Target& target) {
    const bool framebuffer = target.kind == xr::SessionClient::TargetKind::Framebuffer;
    const gpu::Device::ExternalImage color{.kind = framebuffer ? gpu::Device::ExternalImage::Kind::Framebuffer : gpu::Device::ExternalImage::Kind::Texture, .handle = target.color, .width = target.width, .height = target.height, .layer = static_cast<int>(target.layer), .layers = static_cast<int>(target.layers), .format = toPixelFormat(target.colorFormat), .label = "haylen-xr-color"};
    graphics::RenderTarget::External external{.color = color};
    if (const std::optional<gpu::Device::PixelFormat> depth = toPixelFormat(target.depthFormat)) {
        external.depth = gpu::Device::ExternalImage{.handle = target.depth, .width = target.width, .height = target.height, .layer = static_cast<int>(target.layer), .layers = static_cast<int>(target.layers), .format = *depth, .label = "haylen-xr-depth"};
    }

    return external;
}

// A runtime names its formats through the contract, so a value outside the enum is a defect of the runtime.
gpu::Device::PixelFormat SessionViews3D::toPixelFormat(xr::SessionClient::ColorFormat format) {
    switch (format) {
    case xr::SessionClient::ColorFormat::Rgba8:
        return gpu::Device::PixelFormat::Rgba8;
    case xr::SessionClient::ColorFormat::Rgba8Srgb:
        return gpu::Device::PixelFormat::Rgba8Srgb;
    case xr::SessionClient::ColorFormat::Bgra8:
        return gpu::Device::PixelFormat::Bgra8;
    case xr::SessionClient::ColorFormat::Rgba16Float:
        return gpu::Device::PixelFormat::Rgba16Float;
    }

    throw std::invalid_argument("The XR runtime named a color format of an image that the engine does not know.");
}

std::optional<gpu::Device::PixelFormat> SessionViews3D::toPixelFormat(xr::SessionClient::DepthFormat format) {
    switch (format) {
    case xr::SessionClient::DepthFormat::None:
        return std::nullopt;
    case xr::SessionClient::DepthFormat::Depth16:
        return gpu::Device::PixelFormat::Depth16;
    case xr::SessionClient::DepthFormat::Depth24Stencil8:
        return gpu::Device::PixelFormat::Depth24Stencil8;
    case xr::SessionClient::DepthFormat::Depth32Float:
        return gpu::Device::PixelFormat::Depth32Float;
    case xr::SessionClient::DepthFormat::Depth32FloatStencil8:
        return gpu::Device::PixelFormat::Depth32FloatStencil8;
    }

    throw std::invalid_argument("The XR runtime named a depth format of an image that the engine does not know.");
}

} // namespace haylen::graphics3d
