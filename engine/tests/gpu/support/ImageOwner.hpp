#pragma once

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::test {

// An image of the graphics API of a device that the test owns, as an XR runtime owns the images of the eyes: a color image in RGBA8 or a depth image of 32 bit floats, of one layer, an array of several or the six faces of a cube, that the test makes with the API on the GPU of the device, in the state that the device draws into, hands the device through `importImage` and releases, and whose colors it reads back with the API. Each device brings the owner of its API to the GPU tests.
class ImageOwner {
  public:
    struct Layout {
        int width = 0;
        int height = 0;
        int layers = 1;
        bool depth = false;
        bool cube = false;
    };

    // Makes the image of the layout for the device, which draws into the surface. Throws `std::runtime_error` when the tests make no image of the API of the device.
    [[nodiscard]] static std::unique_ptr<ImageOwner> make(const gpu::Device& device, OffscreenSurface& surface, const Layout& value);

    explicit ImageOwner(const Layout& value) : layout(value) {}
    ImageOwner(const ImageOwner&) = delete;
    ImageOwner& operator=(const ImageOwner&) = delete;
    virtual ~ImageOwner() = default;

    // The first layer of the image as `importImage` takes it.
    [[nodiscard]] gpu::Device::ExternalImage describe() const;

    // The pixels of a layer of a color image, four bytes a pixel and row after row in the order the API keeps them, once the GPU ran what the device submitted before, on the queue or in the context of the device.
    [[nodiscard]] virtual std::vector<std::uint8_t> read(int layer) = 0;

    // Releases the image, which fails where the API counts the references to the image and something besides its owner still holds one.
    [[nodiscard]] virtual ::testing::AssertionResult release() = 0;

  protected:
    // The image as the graphics API names it, in the handle that `importImage` takes.
    [[nodiscard]] virtual std::uint64_t getHandle() const = 0;

    Layout layout;

  private:
    // The image of the context of the surface, or none when the surface draws through no `gpu::GlContext`.
    [[nodiscard]] static std::unique_ptr<ImageOwner> makeOpenGl(OffscreenSurface& surface, gpu::Api api, const Layout& value);
};

} // namespace haylen::test
