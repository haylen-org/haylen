#include "gpu/support/MotionProbe.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::test {

graphics3d::PostEffect3D::Result MotionProbe::render(const Frame& frame) {
    motion = frame.motion;
    width = frame.width;
    height = frame.height;
    return {.light = frame.light, .settling = false};
}

std::vector<float> MotionProbe::read(EngineFixture& fixture) const {
    if (!motion.isValid()) {
        ADD_FAILURE() << "The view kept no motion image for its effects.";
        return {};
    }

    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    const std::unique_ptr<gpu::Device::Readback> copy = fixture.engine().getGraphics().getGpu().readImage(motion, width, height, gpu::Device::ReadbackLayout::RgbaFloat);
    std::optional<std::vector<std::uint8_t>> bytes;
    // clang-format off
    const bool finished = fixture.frameUntil([&copy, &bytes] {
        bytes = copy->poll();
        return bytes.has_value();
    });
    // clang-format on
    if (!finished || bytes->size() != count * sizeof(float)) {
        ADD_FAILURE() << "The read of the motion image never finished or gave another size than the image.";
        return {};
    }

    std::vector<float> pixels(count);
    std::memcpy(pixels.data(), bytes->data(), bytes->size());
    return pixels;
}

} // namespace haylen::test
