#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The views of the XR sessions that `Renderer3D::renderSession` draws: the camera of each eye, the group camera that spans them and the render targets over the images of the runtime, which it keeps while the runtime hands them out again, as the images of a swapchain come back every few frames, so a session that draws what it drew before makes no render target.
class SessionViews3D final {
  public:
    // The frames after which a render target over images that no frame named since then goes, a few more than the images of a swapchain of a runtime.
    static constexpr std::uint64_t kKeptFrames = 8;

    // The most views of one frame of a session.
    static constexpr std::size_t kMaxViews = 4;

    SessionViews3D(graphics::Device& value, graphics::FrameComposer& frames) noexcept : device(value), composer(frames) {}

    void render(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, const Camera3D& camera, const Renderer3D::SessionOptions& options, std::uint64_t frame);

    // Lets go of the render targets over images that no frame named for a while, such as those of a session that ended.
    void endFrame(std::uint64_t frame) noexcept;

  private:
    struct Image {
        xr::Session::Target target{};
        graphics::RenderTarget renderTarget;
        std::uint64_t used = 0;
    };

    void placeEyes(const xr::Session& session, const Camera3D& camera);
    void placeGroup(const Camera3D& camera);
    void drawImage(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, std::size_t first, const Renderer3D::SessionOptions& options, std::uint64_t frame);
    void mirror(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const Renderer3D::SessionOptions& options);
    [[nodiscard]] const graphics::RenderTarget& findTarget(const xr::Session::Target& target, std::uint64_t frame);

    [[nodiscard]] static bool isSameImage(const xr::Session::Target& first, const xr::Session::Target& second) noexcept;
    [[nodiscard]] static graphics::RenderTarget::External toExternal(const xr::Session::Target& target);
    [[nodiscard]] static gpu::Device::PixelFormat toPixelFormat(xr::SessionClient::ColorFormat format);
    [[nodiscard]] static std::optional<gpu::Device::PixelFormat> toPixelFormat(xr::SessionClient::DepthFormat format);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    std::array<Camera3D, kMaxViews> eyes{};
    std::array<const Camera3D*, kMaxViews> drawn{};
    Camera3D group{};
    Camera3D mirrored{};
    std::size_t viewCount = 0;
    std::vector<Image> images;
};

} // namespace haylen::graphics3d
