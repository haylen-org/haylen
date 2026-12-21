#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::xr {

// The render targets over the images that an XR runtime hands out for the views and the layers of its frames, which it keeps while the runtime hands them out again, as the images of a swapchain come back every few frames, so a session that draws what it drew before makes no render target.
class RuntimeImages final {
  public:
    // The frames after which a render target over an image that no frame named since then goes, a few more than the images of a swapchain of a runtime.
    static constexpr std::uint64_t kKeptFrames = 8;

    explicit RuntimeImages(graphics::Device& value) noexcept : device(value) {}

    // Returns the render target over the image, which it makes the first time a frame names the image. Throws `std::invalid_argument` for an image that the device does not draw into.
    [[nodiscard]] const graphics::RenderTarget& find(const SessionClient::Target& target, std::uint64_t frame);

    // Lets go of the render targets over images that no frame named for a while, such as those of a session that ended.
    void endFrame(std::uint64_t frame) noexcept;

    void clear() noexcept {
        images.clear();
    }

    // Whether two images of a runtime are the same image of the graphics API, in the same layer, size and formats, whatever viewport each view takes of it.
    [[nodiscard]] static bool isSameImage(const SessionClient::Target& first, const SessionClient::Target& second) noexcept;

  private:
    struct Image {
        SessionClient::Target target{};
        graphics::RenderTarget renderTarget;
        std::uint64_t used = 0;
    };

    [[nodiscard]] static graphics::RenderTarget::External toExternal(const SessionClient::Target& target);
    [[nodiscard]] static gpu::Device::ExternalImage::Kind toKind(SessionClient::TargetKind kind);
    [[nodiscard]] static gpu::Device::PixelFormat toPixelFormat(SessionClient::ColorFormat format);
    [[nodiscard]] static std::optional<gpu::Device::PixelFormat> toPixelFormat(SessionClient::DepthFormat format);

    graphics::Device& device;
    std::vector<Image> images;
};

} // namespace haylen::xr
