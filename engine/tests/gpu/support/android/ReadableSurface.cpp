#include "gpu/support/ReadableSurface.hpp"

#include <android/hardware_buffer.h>
#include <media/NdkImage.h>
#include <media/NdkImageReader.h>

#include <chrono>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <thread>

#include "gpu/DeviceFactory.hpp"

namespace haylen::test {

// The image reader whose window the device presents into, the way a plugin hands the engine the surface of a car display or of an image reader.
class ReadableSurface::Native final {
  public:
    Native(int imageWidth, int imageHeight) : width(imageWidth), height(imageHeight) {
        const media_status_t made = AImageReader_newWithUsage(width, height, AIMAGE_FORMAT_RGBA_8888, kUsage, kImages, &reader);
        if (made != AMEDIA_OK) {
            throw std::runtime_error(std::format("Android made no image reader for the surface, with the status {}.", static_cast<int>(made)));
        }

        if (AImageReader_getWindow(reader, &window) != AMEDIA_OK) {
            AImageReader_delete(reader);
            throw std::runtime_error("The image reader of the surface has no window.");
        }
    }

    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        AImageReader_delete(reader);
    }

    [[nodiscard]] ANativeWindow* getWindow() const noexcept {
        return window;
    }

    // Takes the newest image, waiting for one within the bound, and reads its middle pixel.
    [[nodiscard]] std::optional<math::Color> readMiddle() {
        const auto deadline = std::chrono::steady_clock::now() + kWait;
        AImage* image = nullptr;
        while (AImageReader_acquireLatestImage(reader, &image) != AMEDIA_OK || image == nullptr) {
            if (std::chrono::steady_clock::now() > deadline) {
                return std::nullopt;
            }

            std::this_thread::sleep_for(kPoll);
        }

        std::uint8_t* data = nullptr;
        int length = 0;
        std::int32_t rowStride = 0;
        std::int32_t pixelStride = 0;
        AImage_getPlaneData(image, 0, &data, &length);
        AImage_getPlaneRowStride(image, 0, &rowStride);
        AImage_getPlanePixelStride(image, 0, &pixelStride);
        const std::uint8_t* pixel = data + (height / 2) * rowStride + (width / 2) * pixelStride;
        const math::Color color{pixel[0] / 255.0F, pixel[1] / 255.0F, pixel[2] / 255.0F, pixel[3] / 255.0F};
        AImage_delete(image);
        return color;
    }

  private:
    static constexpr std::uint64_t kUsage = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN;
    static constexpr int kImages = 3;
    static constexpr std::chrono::seconds kWait{5};
    static constexpr std::chrono::milliseconds kPoll{10};

    int width;
    int height;
    AImageReader* reader = nullptr;
    ANativeWindow* window = nullptr;
};

ReadableSurface::ReadableSurface(const gpu::Device& device, OffscreenSurface& offscreen, int width, int height) : native(std::make_unique<Native>(width, height)) {
    if (gpu::DeviceFactory::usesGlContext(device.getApi())) {
        drawable = offscreen.makeWindowDrawable(native->getWindow());
        surface = {.kind = gpu::Surface::Kind::Gl, .gl = drawable.get()};
    } else {
        surface = {.kind = gpu::Surface::Kind::Android, .window = native->getWindow()};
    }

    surface.size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height};
}

// The drawable lets go of the window before the reader that owns it.
ReadableSurface::~ReadableSurface() {
    drawable.reset();
}

std::optional<math::Color> ReadableSurface::readMiddle() {
    return native->readMiddle();
}

} // namespace haylen::test
