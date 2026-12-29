#include "graphics/ContractImageDecoder.hpp"

#include <cstddef>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::graphics {

ContractImageDecoder::ContractImageDecoder(ImageDecoderClient decoder) : client(decoder) {
    client.listExtensions(HaylenSink{.write = &ContractImageDecoder::collect, .user = &extensions});
    if (extensions.empty()) {
        throw std::invalid_argument("A decoder of images of a plugin lists no extension of the files of its format.");
    }

    for (const std::string& extension : extensions) {
        if (!extension.starts_with('.')) {
            throw std::invalid_argument("The extension \"" + extension + "\" of a decoder of images of a plugin does not start with a dot.");
        }

        views.emplace_back(extension);
    }
}

std::span<const std::string_view> ContractImageDecoder::getExtensions() const noexcept {
    return views;
}

bool ContractImageDecoder::recognizes(std::span<const std::uint8_t> encoded) const {
    return calls->ask([&] { return client.recognizes(std::as_bytes(encoded)); });
}

ImageDecoder::Size ContractImageDecoder::measure(std::span<const std::uint8_t> encoded, std::string_view) const {
    const ImageDecoderClient::Size size = calls->run([&] { return client.measure(std::as_bytes(encoded)); });
    return {.width = size.width, .height = size.height, .layout = core::ContractEnums::convert<gpu::PixelLayout>(size.layout, "layout of pixels")};
}

ImageDecoder::Decoded ContractImageDecoder::decode(std::span<const std::uint8_t> encoded, const Size& size, std::string_view) const {
    const std::size_t values = static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height) * 4U;
    if (size.layout == gpu::PixelLayout::RgbaFloat) {
        std::vector<float> light(values);
        const varn::dataview::DataView view = varn::dataview::DataView::wrap(light.data(), light.size() * sizeof(float), {});
        calls->run([&] { client.decode(std::as_bytes(encoded), view.handle()); });
        return {.light = std::move(light), .width = size.width, .height = size.height};
    }

    std::vector<std::uint8_t> colors(values);
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(colors.data(), colors.size(), {});
    calls->run([&] { client.decode(std::as_bytes(encoded), view.handle()); });
    return {.image = Image(size.width, size.height, std::move(colors)), .width = size.width, .height = size.height};
}

void ContractImageDecoder::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const ImageDecoderClient::Extension extension = core::ContractStruct::read<ImageDecoderClient::Extension>(item);
        static_cast<std::vector<std::string>*>(user)->emplace_back(extension.text);
    });
    // clang-format on
}

} // namespace haylen::graphics
