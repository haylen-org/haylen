#include "gpu/support/android/ImageWindow.hpp"

#include <android/hardware_buffer.h>
#include <media/NdkImage.h>

#include <chrono>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <thread>

namespace haylen::test {

ImageWindow::ImageWindow(int imageWidth, int imageHeight, Alpha alpha) : width(imageWidth), height(imageHeight) {
    constexpr std::uint64_t kUsage = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN;
    constexpr int kImages = 3;
    const int format = alpha == Alpha::Stored ? AIMAGE_FORMAT_RGBA_8888 : AIMAGE_FORMAT_RGBX_8888;
    const media_status_t made = AImageReader_newWithUsage(width, height, format, kUsage, kImages, &reader);
    if (made != AMEDIA_OK) {
        throw std::runtime_error(std::format("Android made no image reader for the surface, with the status {}.", static_cast<int>(made)));
    }

    if (AImageReader_getWindow(reader, &window) != AMEDIA_OK) {
        AImageReader_delete(reader);
        throw std::runtime_error("The image reader of the surface has no window.");
    }
}

ImageWindow::~ImageWindow() {
    AImageReader_delete(reader);
}

std::optional<math::Color> ImageWindow::readMiddle() {
    constexpr std::chrono::seconds kWait{5};
    constexpr std::chrono::milliseconds kPoll{10};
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

} // namespace haylen::test
