#include "haylen/graphics/TextureWriter.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <stdexcept>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/ExrWriter.hpp"
#include "graphics/KtxWriter.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics {

struct TextureWriter::Ktx2File {
    using Layers = std::vector<std::vector<std::uint8_t>>;

    Device& device;
    core::JobSystem& jobs;
    Texture texture;
    KtxWriter::Shape shape;
    KtxWriter::Format format;
    bool bytes = false;
    Colors colors;
    int compression = 0;
    Callback done;
    core::Lifetime owner;

    // The blocks of every layer of every level as they arrive, the next layer to read, the layers that have not arrived and the bytes of those that are on their way.
    std::vector<Layers> levels{};
    Device::TextureLayer next{};
    std::size_t missing = 0;
    std::size_t readBytes = 0;
    bool failed = false;

    [[nodiscard]] int getWidth(int level) const noexcept {
        return std::max(1, shape.width >> level);
    }
    [[nodiscard]] int getHeight(int level) const noexcept {
        return std::max(1, shape.height >> level);
    }
    [[nodiscard]] int countLayers(int level) const noexcept {
        return shape.type == gpu::Device::TextureType::Volume ? std::max(1, shape.depth >> level) : shape.layers;
    }

    // Whether the texture still has the shape that the file started with, which a texture whose image an app replaces may lose while its layers are read.
    [[nodiscard]] bool isWhole() const noexcept {
        return texture.getWidth() == shape.width && texture.getHeight() == shape.height && texture.getMipLevels() == static_cast<int>(levels.size());
    }
};

std::optional<TextureWriter::Format> TextureWriter::findFormat(std::string_view path) noexcept {
    std::string_view extension = io::Path::extension(path);
    if (extension.empty()) {
        return std::nullopt;
    }

    extension.remove_prefix(1);
    if (extension == "jpg") {
        return Format::Jpeg;
    }

    return core::EnumNames<Format>::fromName(extension);
}

void TextureWriter::encode(Device& device, core::JobSystem& jobs, const Texture& texture, Format format, const Options& options, Callback done, core::Lifetime owner) {
    checkOptions(format, options);

    switch (format) {
    case Format::Png:
    case Format::Jpeg:
        encodeImage(device, jobs, texture, format, options, std::move(done), owner);
        return;
    case Format::Exr:
        encodeExr(device, jobs, texture, options.place, std::move(done), owner);
        return;
    case Format::Ktx2:
        encodeKtx2(device, jobs, texture, options.compression.value_or(kDefaultCompression), std::move(done), owner);
        return;
    }
}

void TextureWriter::checkOptions(Format format, const Options& options) {
    const std::string_view name = core::EnumNames<Format>::name(format);
    if (options.compression && format != Format::Ktx2) {
        throw std::invalid_argument(std::format("The option \"compression\" belongs to a \"ktx2\" file, and a \"{}\" file does not take it.", name));
    }

    if (options.quality && format != Format::Jpeg) {
        throw std::invalid_argument(std::format("The option \"quality\" belongs to a \"jpeg\" file, and a \"{}\" file does not take it.", name));
    }

    if (options.compression && (*options.compression < KtxWriter::kFastestCompression || *options.compression > KtxWriter::kSmallestCompression)) {
        throw std::invalid_argument(std::format("The compression of a KTX2 file goes from {} to {}, and {} is outside it.", KtxWriter::kFastestCompression, KtxWriter::kSmallestCompression, *options.compression));
    }

    if (options.quality) {
        Image::checkJpegQuality(*options.quality);
    }

    if (format == Format::Ktx2 && (options.place.mipLevel != 0 || options.place.layer != 0)) {
        throw std::invalid_argument("A KTX2 file holds every mip level and every layer of its texture, so it takes no mip level and no layer.");
    }
}

TextureWriter::Colors TextureWriter::getColors(const Texture& texture) noexcept {
    return {.encoded = texture.getColorSpace() == Texture::ColorSpace::Srgb, .premultiplied = texture.getResource()->isPremultiplied()};
}

bool TextureWriter::holdsWholeFloats(gpu::Device::PixelFormat format) noexcept {
    return format == gpu::Device::PixelFormat::R32Float || format == gpu::Device::PixelFormat::Rg32Float || format == gpu::Device::PixelFormat::Rgba32Float;
}

void TextureWriter::encodeImage(Device& device, core::JobSystem& jobs, const Texture& texture, Format format, const Options& options, Callback done, const core::Lifetime& owner) {
    // clang-format off
    device.readTexture(texture, options.place, [&jobs, done = std::move(done), owner, format, quality = options.quality.value_or(Image::kDefaultJpegQuality)](std::optional<Image> image, const std::string& error) {
        if (!image) {
            done(std::nullopt, error);
            return;
        }

        jobs.run([pixels = std::move(*image), format, quality] {
            return format == Format::Jpeg ? pixels.encodeJpeg(quality) : pixels.encodePng();
        }, [done](core::JobSystem::Result<std::vector<std::uint8_t>> result) {
            done(std::move(result.value), result.error);
        }, {.owner = owner});
    }, owner);
    // clang-format on
}

void TextureWriter::encodeExr(Device& device, core::JobSystem& jobs, const Texture& texture, Device::TextureLayer place, Callback done, const core::Lifetime& owner) {
    // The device refuses a texture that is not valid before anything reads what it holds.
    const Colors colors = texture.isValid() ? getColors(texture) : Colors{};
    const ExrWriter::Precision precision = holdsWholeFloats(texture.getFormat()) ? ExrWriter::Precision::Float : ExrWriter::Precision::Half;
    // clang-format off
    device.readTextureLight(texture, place, [&jobs, done = std::move(done), owner, colors, precision](std::optional<Device::TargetLight> light, const std::string& error) {
        if (!light) {
            done(std::nullopt, error);
            return;
        }

        jobs.run([values = std::move(light->values), width = light->width, height = light->height, colors, precision]() mutable {
            toLight(values, colors, true);
            return ExrWriter::write(width, height, values, precision);
        }, [done](core::JobSystem::Result<std::vector<std::uint8_t>> result) {
            done(std::move(result.value), result.error);
        }, {.owner = owner});
    }, owner);
    // clang-format on
}

void TextureWriter::encodeKtx2(Device& device, core::JobSystem& jobs, const Texture& texture, int compression, Callback done, const core::Lifetime& owner) {
    if (!texture.isValid()) {
        throw std::invalid_argument("A read needs a valid texture.");
    }

    const Colors colors = getColors(texture);
    const bool bytes = gpu::ImageInfo::fitsBytes(texture.getFormat());
    const KtxWriter::Format floats = holdsWholeFloats(texture.getFormat()) ? KtxWriter::Format::rgba32Float() : KtxWriter::Format::rgba16Float();
    const KtxWriter::Shape shape{.type = texture.getType(), .width = texture.getWidth(), .height = texture.getHeight(), .layers = texture.getLayers(), .depth = texture.getDepth()};
    const auto file = std::make_shared<Ktx2File>(Ktx2File{.device = device, .jobs = jobs, .texture = texture, .shape = shape, .format = bytes ? KtxWriter::Format::rgba8(colors.encoded) : floats, .bytes = bytes, .colors = colors, .compression = compression, .done = std::move(done), .owner = owner});
    file->levels.resize(static_cast<std::size_t>(texture.getMipLevels()));
    for (std::size_t level = 0; level < file->levels.size(); ++level) {
        file->levels[level].resize(static_cast<std::size_t>(file->countLayers(static_cast<int>(level))));
        file->missing += file->levels[level].size();
    }

    readLayers(file);
}

// Reads the next layers while their bytes fit the bound, and at least one.
void TextureWriter::readLayers(const std::shared_ptr<Ktx2File>& file) {
    while (file->next.mipLevel < static_cast<int>(file->levels.size())) {
        const Device::TextureLayer place = file->next;
        const std::size_t pixels = static_cast<std::size_t>(file->getWidth(place.mipLevel)) * static_cast<std::size_t>(file->getHeight(place.mipLevel));
        const std::size_t readBytes = pixels * 4U * (file->bytes ? 1U : sizeof(float));
        if (file->readBytes > 0 && file->readBytes + readBytes > kMaxReadBytes) {
            return;
        }

        if (!file->isWhole()) {
            fail(*file, "The texture took another size while its KTX2 file was written. Write it again.");
            return;
        }

        file->readBytes += readBytes;
        ++file->next.layer;
        if (file->next.layer == file->countLayers(place.mipLevel)) {
            file->next = {.mipLevel = place.mipLevel + 1, .layer = 0};
        }

        readLayer(file, place, readBytes);
    }
}

void TextureWriter::readLayer(const std::shared_ptr<Ktx2File>& file, Device::TextureLayer place, std::size_t readBytes) {
    if (file->bytes) {
        // clang-format off
        file->device.readTexture(file->texture, place, [file, place, readBytes](std::optional<Image> image, const std::string& error) {
            if (!image) {
                fail(*file, error);
                return;
            }

            const std::span<const std::uint8_t> pixels = image->getPixels();
            keepLayer(file, place, readBytes, {pixels.begin(), pixels.end()});
        }, file->owner);
        // clang-format on
        return;
    }

    // clang-format off
    file->device.readTextureLight(file->texture, place, [file, place, readBytes](std::optional<Device::TargetLight> light, const std::string& error) {
        if (!light) {
            fail(*file, error);
            return;
        }

        const bool whole = file->format.kind == KtxWriter::Kind::Rgba32Float;
        file->jobs.run([values = std::move(light->values), colors = file->colors, whole]() mutable {
            toLight(values, colors, false);
            return packFloats(values, whole);
        }, [file, place, readBytes](core::JobSystem::Result<std::vector<std::uint8_t>> result) {
            if (!result.isOk()) {
                fail(*file, result.error);
                return;
            }

            keepLayer(file, place, readBytes, std::move(*result.value));
        }, {.owner = file->owner});
    }, file->owner);
    // clang-format on
}

void TextureWriter::keepLayer(const std::shared_ptr<Ktx2File>& file, Device::TextureLayer place, std::size_t readBytes, std::vector<std::uint8_t> pixels) {
    if (file->failed) {
        return;
    }

    file->levels[static_cast<std::size_t>(place.mipLevel)][static_cast<std::size_t>(place.layer)] = std::move(pixels);
    file->readBytes -= readBytes;
    if (--file->missing == 0) {
        finish(file);
        return;
    }

    readLayers(file);
}

// The task takes the layers alone, so the texture and the callback stay on the frame thread.
void TextureWriter::finish(const std::shared_ptr<Ktx2File>& file) {
    // clang-format off
    file->jobs.run([levels = std::move(file->levels), format = file->format, shape = file->shape, compression = file->compression]() mutable {
        std::vector<std::vector<std::uint8_t>> joined;
        joined.reserve(levels.size());
        for (Ktx2File::Layers& layers : levels) {
            std::vector<std::uint8_t> level = std::move(layers.front());
            for (std::size_t layer = 1; layer < layers.size(); ++layer) {
                level.insert(level.end(), layers[layer].begin(), layers[layer].end());
                layers[layer] = {};
            }

            joined.push_back(std::move(level));
        }

        return KtxWriter::write(format, shape, joined, compression);
    }, [done = std::move(file->done)](core::JobSystem::Result<std::vector<std::uint8_t>> result) {
        done(std::move(result.value), result.error);
    }, {.owner = file->owner});
    // clang-format on
}

// The first failure reaches the callback, and the layers that arrive after it go.
void TextureWriter::fail(Ktx2File& file, const std::string& error) {
    if (std::exchange(file.failed, true)) {
        return;
    }

    file.done(std::nullopt, error);
}

void TextureWriter::toLight(std::vector<float>& values, Colors colors, bool multiplied) noexcept {
    if (!colors.encoded && colors.premultiplied == multiplied) {
        return;
    }

    for (std::size_t pixel = 0; pixel + 3 < values.size(); pixel += 4) {
        const float alpha = values[pixel + 3];
        const bool divides = colors.premultiplied && alpha > 0.0F;
        const bool multiplies = multiplied && (alpha > 0.0F || !colors.premultiplied);
        for (std::size_t channel = pixel; channel < pixel + 3; ++channel) {
            float color = divides ? values[channel] / alpha : values[channel];
            color = colors.encoded ? math::ColorSpace::decodeSrgb(color) : color;
            values[channel] = multiplies ? color * alpha : color;
        }
    }
}

std::vector<std::uint8_t> TextureWriter::packFloats(const std::vector<float>& values, bool whole) {
    const std::size_t size = whole ? 4 : 2;
    std::vector<std::uint8_t> bytes(values.size() * size);
    for (std::size_t index = 0; index < values.size(); ++index) {
        const std::uint32_t bits = whole ? std::bit_cast<std::uint32_t>(values[index]) : math::HalfFloat::fromAnyFloat(values[index]);
        for (std::size_t byte = 0; byte < size; ++byte) {
            bytes[index * size + byte] = static_cast<std::uint8_t>((bits >> (8U * byte)) & 0xFFU);
        }
    }

    return bytes;
}

} // namespace haylen::graphics
