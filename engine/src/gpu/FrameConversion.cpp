#include "gpu/FrameConversion.hpp"

#include <cstdint>
#include <cstring>

namespace haylen::gpu {

// Every frame of video that reaches a device whose languages read the planes apart names its matrix and its range, since only the buffers of Android leave them to the driver. A plane of 8 bits holds its code values over 255, and a plane of P010 holds them in the high 10 of 16 bits, over 65535 / 64. The video range puts the luma from 16 to 235 and the chroma from 16 to 240 around 128, in units of 8 bits, and the full range spreads both over every code value with the chroma around half of them.
FrameConversion::Block FrameConversion::make(const ImageRules::Description& image) {
    using Frame = Device::ExternalFrame;
    std::array<float, 12> rows{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};
    std::int32_t planes = 1;
    if (image.isVideo()) {
        const bool deep = image.frameFormat == Frame::Format::P010;
        const double codes = deep ? 65535.0 / 64.0 : 255.0;
        const double steps = deep ? 4.0 : 1.0;
        const double largest = deep ? 1023.0 : 255.0;
        const bool full = image.frameRange.value() == Frame::Range::Full;
        const double lumaScale = full ? codes / largest : codes / (219.0 * steps);
        const double lumaOffset = full ? 0.0 : -16.0 / 219.0;
        const double chromaScale = full ? codes / largest : codes / (224.0 * steps);
        const double chromaOffset = full ? -(largest + 1.0) / 2.0 / largest : -128.0 / 224.0;

        // The colors follow from the luma and the two differences of blue and red, which the weights of the matrix give.
        const Weights weights = getWeights(image.frameMatrix.value());
        const double green = 1.0 - weights.red - weights.blue;
        const double redFromRed = 2.0 * (1.0 - weights.red);
        const double blueFromBlue = 2.0 * (1.0 - weights.blue);
        const double greenFromBlue = -blueFromBlue * weights.blue / green;
        const double greenFromRed = -redFromRed * weights.red / green;
        const std::array<std::array<double, 2>, 3> chroma{{{0.0, redFromRed}, {greenFromBlue, greenFromRed}, {blueFromBlue, 0.0}}};
        for (std::size_t row = 0; row < 3; ++row) {
            const double fromBlue = chroma[row][0];
            const double fromRed = chroma[row][1];
            rows[row * 4] = static_cast<float>(lumaScale);
            rows[(row * 4) + 1] = static_cast<float>(fromBlue * chromaScale);
            rows[(row * 4) + 2] = static_cast<float>(fromRed * chromaScale);
            rows[(row * 4) + 3] = static_cast<float>(lumaOffset + ((fromBlue + fromRed) * chromaOffset));
        }

        planes = 2;
    }

    Block block{};
    std::memcpy(block.data(), rows.data(), sizeof(rows));
    std::memcpy(block.data() + sizeof(rows), &planes, sizeof(planes));
    return block;
}

FrameConversion::Weights FrameConversion::getWeights(Device::ExternalFrame::Matrix matrix) noexcept {
    switch (matrix) {
    case Device::ExternalFrame::Matrix::Bt601:
        return {.red = 0.299, .blue = 0.114};
    case Device::ExternalFrame::Matrix::Bt709:
        return {.red = 0.2126, .blue = 0.0722};
    case Device::ExternalFrame::Matrix::Bt2020:
        return {.red = 0.2627, .blue = 0.0593};
    }

    return {.red = 0.2126, .blue = 0.0722};
}

} // namespace haylen::gpu
