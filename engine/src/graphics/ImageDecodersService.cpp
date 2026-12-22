#include "graphics/ImageDecodersService.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "graphics/ContractImageDecoder.hpp"
#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::graphics {

void ImageDecodersService::stop() noexcept {
    for (auto& [id, connection] : added) {
        connection.disconnect();
    }

    added.clear();
    lifetimes = nullptr;
}

HaylenHandle ImageDecodersService::add(ImageDecoderClient decoder, HaylenOwner owner) {
    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);

    std::shared_ptr<const ImageDecoder> contracted;
    try {
        contracted = std::make_shared<ContractImageDecoder>(decoder);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const HaylenHandle id = next++;
    added.emplace(id, decoders.add(std::move(contracted), lifetime));
    return id;
}

void ImageDecodersService::remove(HaylenHandle decoder) {
    const auto found = added.find(decoder);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The decoder {} was removed or never added.", decoder));
    }

    found->second.disconnect();
    added.erase(found);
}

// A decoder of a plugin that fails keeps its own result, so only a file that no decoder recognizes fails with `unsupported`.
std::shared_ptr<const ImageDecoder> ImageDecodersService::find(std::span<const std::uint8_t> encoded) const {
    try {
        return decoders.find(encoded);
    } catch (const core::ContractError&) {
        throw;
    } catch (const std::runtime_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, failure.what());
    }
}

ImageDecoderClient::Size ImageDecodersService::measure(std::span<const std::byte> file) {
    const std::span encoded(reinterpret_cast<const std::uint8_t*>(file.data()), file.size());
    const ImageDecoder::Size size = find(encoded)->measure(encoded, {});
    const ImageDecoderClient::Pixels pixels = size.pixels == ImageDecoder::Pixels::RgbaFloat ? ImageDecoderClient::Pixels::RgbaFloat : ImageDecoderClient::Pixels::Rgba8;
    return {.width = size.width, .height = size.height, .pixels = pixels};
}

// The view is checked against the measured size before a pixel decodes, and the decode then runs every check of the decoders.
void ImageDecodersService::decode(std::span<const std::byte> file, varn_dataview* target) {
    const std::span encoded(reinterpret_cast<const std::uint8_t*>(file.data()), file.size());
    const ImageDecoder::Size size = find(encoded)->measure(encoded, {});
    if (size.width < 1 || size.height < 1 || size.width > Image::kMaxSide || size.height > Image::kMaxSide) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The image of {} by {} pixels cannot be decoded. An image has from 1 to {} pixels on a side.", size.width, size.height, Image::kMaxSide));
    }

    const std::size_t value = size.pixels == ImageDecoder::Pixels::RgbaFloat ? sizeof(float) : 1U;
    const std::size_t bytes = static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height) * 4U * value;
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    if (view.size() != bytes) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The view of {} bytes cannot take the image of {} by {} pixels, which holds {} bytes.", view.size(), size.width, size.height, bytes));
    }

    const ImageDecoder::Decoded decoded = decoders.decodePixels(encoded, Image::kMaxSide, {});
    std::byte* destination = view.data();
    if (decoded.light.empty()) {
        const std::span<const std::uint8_t> pixels = decoded.image.getPixels();
        std::ranges::copy(std::as_bytes(pixels), destination);
        return;
    }

    std::ranges::copy(std::as_bytes(std::span<const float>(decoded.light)), destination);
}

} // namespace haylen::graphics
