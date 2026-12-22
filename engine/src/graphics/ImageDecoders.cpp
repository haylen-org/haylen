#include "haylen/graphics/ImageDecoders.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "graphics/EngineImageDecoder.hpp"
#include "graphics/KtxTexture.hpp"
#include "graphics/RadianceImageDecoder.hpp"

namespace haylen::graphics {

// The decoders of the engine belong to no owner, so they answer for as long as the decoders live, after every decoder of a plugin.
ImageDecoders::ImageDecoders() {
    static_cast<void>(add(std::make_shared<EngineImageDecoder>(), {}));
    static_cast<void>(add(std::make_shared<RadianceImageDecoder>(), {}));
}

core::Connection ImageDecoders::add(std::shared_ptr<const ImageDecoder> decoder, core::Lifetime owner) {
    if (!decoder || decoder->getExtensions().empty()) {
        throw std::invalid_argument("An image decoder needs the extensions of the files of its format.");
    }

    for (const std::string_view extension : decoder->getExtensions()) {
        if (!extension.starts_with('.') || extension.size() < 2) {
            throw std::invalid_argument("The image decoder names the extension \"" + std::string(extension) + "\". Name each extension with its dot, such as \".jxl\".");
        }
    }

    auto entry = std::make_shared<Entry>();
    entry->decoder = std::move(decoder);
    entry->owner = std::move(owner);

    const std::scoped_lock lock(mutex);
    std::erase_if(entries, [](const std::shared_ptr<Entry>& added) { return !added->isConnected(); });
    entries.push_back(entry);
    return core::Connection(entry);
}

std::vector<std::shared_ptr<const ImageDecoder>> ImageDecoders::getAnswering() const {
    std::vector<std::shared_ptr<const ImageDecoder>> answering;
    const std::scoped_lock lock(mutex);
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        if ((*entry)->isConnected() && !(*entry)->isBlocked()) {
            answering.push_back((*entry)->decoder);
        }
    }

    return answering;
}

// The formats that Haylen knows and reads in another way get a sentence of their own, unless a decoder of a plugin reads them.
std::shared_ptr<const ImageDecoder> ImageDecoders::find(std::span<const std::uint8_t> encoded, std::string_view file) const {
    for (std::shared_ptr<const ImageDecoder>& decoder : getAnswering()) {
        if (decoder->recognizes(encoded)) {
            return std::move(decoder);
        }
    }

    if (Image::hasSignature(encoded, 4, "ftypavif") || Image::hasSignature(encoded, 4, "ftypavis")) {
        throw std::runtime_error(Image::describe(file) + " is an AVIF image, a format that neither Haylen nor a plugin of the app reads. Save it as a PNG, JPEG or WebP image.");
    }

    // The build of an app converts each OpenEXR image of its content into a KTX2 texture beside it, so no device reads one.
    if (Image::hasSignature(encoded, 0, "v/1\x01")) {
        throw std::runtime_error(Image::describe(file) + " is an OpenEXR image, which the build of the app converts into the KTX2 texture of the same name with the extension \".ktx2\". Load that texture.");
    }

    if (KtxTexture::isKtx(encoded)) {
        throw std::runtime_error(Image::describe(file) + " is a KTX2 texture, whose pixels only the GPU reads. Load it as a \"texture\" asset, and leave the images that the app decodes itself out of the profiles of \"textures\" of \"haylen.json\".");
    }

    std::string extensions;
    for (const std::string& extension : getExtensions()) {
        extensions += (extensions.empty() ? "" : ", ") + extension;
    }

    throw std::runtime_error(Image::describe(file) + " is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are " + extensions + ".");
}

ImageDecoder::Size ImageDecoders::measure(std::span<const std::uint8_t> encoded, std::string_view file) const {
    return find(encoded, file)->measure(encoded, file);
}

Image ImageDecoders::decode(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file) const {
    ImageDecoder::Decoded decoded = decodePixels(encoded, maxSide, file);
    if (!decoded.light.empty()) {
        throw std::runtime_error(Image::describe(file) + " is an image of high dynamic range, whose light a texture keeps as half floats. Load it as a \"texture\" asset.");
    }

    return std::move(decoded.image);
}

ImageDecoder::Decoded ImageDecoders::decodePixels(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file) const {
    if (maxSide < 1 || maxSide > Image::kMaxSide) {
        throw std::invalid_argument("The largest side of a decoded image is from 1 to " + std::to_string(Image::kMaxSide) + " pixels.");
    }

    const std::shared_ptr<const ImageDecoder> decoder = find(encoded, file);
    const ImageDecoder::Size size = decoder->measure(encoded, file);
    if (size.width < 1 || size.height < 1) {
        throw std::runtime_error(Image::describe(file) + " of " + std::to_string(size.width) + " by " + std::to_string(size.height) + " pixels has no pixels to decode.");
    }

    if (size.width > maxSide || size.height > maxSide) {
        throw std::runtime_error(Image::describe(file) + " of " + std::to_string(size.width) + " by " + std::to_string(size.height) + " pixels is too large to decode. The image may have at most " + std::to_string(maxSide) + " pixels on a side.");
    }

    ImageDecoder::Decoded decoded = decoder->decode(encoded, size, file);
    checkDecoded(decoded, size, file);
    return decoded;
}

// A decoder of a plugin is checked like any input, so pixels of another size than its header declared never reach a texture.
void ImageDecoders::checkDecoded(const ImageDecoder::Decoded& decoded, const ImageDecoder::Size& size, std::string_view file) {
    const auto pixels = static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height);
    const bool sized = decoded.width == size.width && decoded.height == size.height;
    const bool colors = size.pixels == ImageDecoder::Pixels::Rgba8 && decoded.light.empty() && decoded.image.getWidth() == size.width && decoded.image.getHeight() == size.height;
    const bool light = size.pixels == ImageDecoder::Pixels::RgbaFloat && decoded.image.isEmpty() && decoded.light.size() == pixels * 4U;
    if (!sized || !(colors || light)) {
        throw std::runtime_error(Image::describe(file) + " did not decode into the pixels of the image of " + std::to_string(size.width) + " by " + std::to_string(size.height) + " pixels that its header declares. Report it to the author of the decoder of its format.");
    }
}

std::vector<std::string> ImageDecoders::getExtensions() const {
    std::vector<std::string> extensions;
    for (const std::shared_ptr<const ImageDecoder>& decoder : getAnswering()) {
        for (const std::string_view extension : decoder->getExtensions()) {
            if (std::ranges::find(extensions, extension) == extensions.end()) {
                extensions.emplace_back(extension);
            }
        }
    }

    return extensions;
}

} // namespace haylen::graphics
