#include "graphics/TextureStream.hpp"

#include <algorithm>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::graphics {

std::shared_ptr<const TextureStream> TextureStream::open(std::shared_ptr<io::PackageReader> source, std::uint64_t offset, std::uint64_t length, const gpu::Device::Capabilities& device, std::string_view file, TextureImage::Sampling sampling) {
    std::optional<KtxLevels> levels = KtxLevels::open(std::move(source), offset, length, Image::kMaxSide, file);
    if (!levels) {
        return nullptr;
    }

    const int small = findSmall(*levels);
    return small > 0 ? std::make_shared<const TextureStream>(std::move(*levels), device, file, sampling, small) : nullptr;
}

TextureStream::TextureStream(KtxLevels source, const gpu::Device::Capabilities& capabilities, std::string_view label, TextureImage::Sampling mode, int small) : levels(std::move(source)), device(capabilities), file(label), sampling(mode), smallLevels(decode(levels.read(small))) {
    const int layers = levels.getDepth() > 0 ? levels.getDepth() : smallLevels.getLayers();
    const gpu::Device::ImageDesc shape{.type = smallLevels.getType(), .width = levels.getWidth(), .height = levels.getHeight(), .layers = layers, .format = smallLevels.getFormat()};
    std::size_t bytes = 0;
    for (int level = levels.getCount() - 1; level >= 0; --level) {
        bytes += gpu::ImageInfo::getLevelBytes(shape, level);
        if (level <= small && levels.canStart(level)) {
            starts.push_back({.level = level, .bytes = bytes});
        }
    }

    std::ranges::reverse(starts);
    if (device.sparseImages && levels.getFormat()) {
        rows = gpu::ImageInfo::getEncoded(*levels.getFormat()) == gpu::ImageInfo::getEncoded(smallLevels.getFormat()) && levels.openRows();
    }
}

TextureImage TextureStream::decode(std::span<const std::uint8_t> encoded) const {
    return TextureImage::prepareKtx(encoded, device, file, sampling);
}

// The largest level whose sides fit the small ones, or the nearest one that an image may start at, which always has a smaller level after it, so the image of every start has mipmaps.
int TextureStream::findSmall(const KtxLevels& source) noexcept {
    int found = 0;
    for (int level = 1; level + 1 < source.getCount(); ++level) {
        if (source.canStart(level)) {
            found = level;
        }

        if (found == level && (std::max(source.getWidth(), source.getHeight()) >> level) <= kSmallSide) {
            break;
        }
    }

    return found;
}

} // namespace haylen::graphics
