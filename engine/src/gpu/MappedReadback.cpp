#include "gpu/MappedReadback.hpp"

#include <cstring>
#include <format>
#include <stdexcept>
#include <utility>

#include "gpu/PixelConverter.hpp"

namespace haylen::gpu {

MappedReadback::MappedReadback(std::unique_ptr<Staging> copy, std::size_t bytes) noexcept : staging(std::move(copy)), size(bytes) {}

MappedReadback::MappedReadback(std::unique_ptr<Staging> copy, const Pixels& image) noexcept : staging(std::move(copy)), pixels(image) {}

std::unique_ptr<MappedReadback> MappedReadback::lostImage() {
    return std::make_unique<MappedReadback>(nullptr, Pixels{});
}

std::unique_ptr<MappedReadback> MappedReadback::lostBuffer() {
    return std::make_unique<MappedReadback>(nullptr, std::size_t{0});
}

std::optional<std::vector<std::uint8_t>> MappedReadback::poll() {
    if (delivered) {
        return std::nullopt;
    }

    Mapping mapping;
    const Staging::Status status = staging != nullptr ? staging->map(mapping) : Staging::Status::Failed;
    if (status == Staging::Status::Copying) {
        return std::nullopt;
    }

    if (status == Staging::Status::Failed) {
        delivered = true;
        throw std::runtime_error(std::format(kFailure, pixels ? "the pixels of a render target" : "the bytes of a buffer"));
    }

    std::vector<std::uint8_t> bytes = convert(mapping);
    staging->unmap();
    delivered = true;
    return bytes;
}

std::vector<std::uint8_t> MappedReadback::convert(const Mapping& mapping) const {
    if (!pixels) {
        std::vector<std::uint8_t> bytes(size);
        std::memcpy(bytes.data(), mapping.bytes.data(), size);
        return bytes;
    }

    std::vector<std::uint8_t> converted(static_cast<std::size_t>(pixels->width) * static_cast<std::size_t>(pixels->height) * PixelConverter::getPixelBytes(pixels->layout));
    PixelConverter::convertImage(pixels->format, pixels->layout, pixels->width, pixels->height, mapping.bytes, mapping.rowPitch, converted);
    return converted;
}

} // namespace haylen::gpu
