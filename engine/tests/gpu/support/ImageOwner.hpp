#pragma once

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::test {

// An image of the graphics API of a device that the test owns, as an XR runtime owns the image of an eye: a color image in RGBA8 that the test makes with the API on the GPU of the device, in the state that the device draws into, hands the device through `importImage`, reads back with the API and releases. Each device brings the owner of its API to the GPU tests.
class ImageOwner {
  public:
    // Makes the image of the size for the device, which draws into the surface. Throws `std::runtime_error` when the tests make no image of the API of the device.
    [[nodiscard]] static std::unique_ptr<ImageOwner> make(const gpu::Device& device, OffscreenSurface& surface, int width, int height);

    ImageOwner() = default;
    ImageOwner(const ImageOwner&) = delete;
    ImageOwner& operator=(const ImageOwner&) = delete;
    virtual ~ImageOwner() = default;

    // The image as `importImage` takes it.
    [[nodiscard]] virtual gpu::Device::ExternalImage describe() const = 0;

    // The pixels, four bytes a pixel and row after row in the order the API keeps them, once the GPU ran what the device submitted before, on the queue or in the context of the device.
    [[nodiscard]] virtual std::vector<std::uint8_t> read() = 0;

    // Releases the image, which fails where the API counts the references to the image and something besides its owner still holds one.
    [[nodiscard]] virtual ::testing::AssertionResult release() = 0;

  private:
    // The image of the context of the surface, or none when the surface draws through no `gpu::GlContext`.
    [[nodiscard]] static std::unique_ptr<ImageOwner> makeOpenGl(OffscreenSurface& surface, gpu::Api api, int width, int height);
};

} // namespace haylen::test
