#include "content/ExrConverter.hpp"

#include <exr.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "content/KtxFileWriter.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::tools::content {

void ExrConverter::Release::operator()(void* memory) const noexcept {
    std::free(memory);
}

void ExrConverter::ContextRelease::operator()(exr_context* context) const noexcept {
    exr_context_destroy(context);
}

void ExrConverter::ImageRelease::operator()(exr_image* image) const noexcept {
    exr_image_free(image);
    delete image;
}

ExrConverter::Result ExrConverter::convert(const std::filesystem::path& input, const std::filesystem::path& output) {
    const std::string name = input.generic_string();
    std::ifstream stream(input, std::ios::binary);
    if (!stream) {
        throw std::runtime_error(std::format("The OpenEXR image \"{}\" could not be read.", name));
    }

    const std::vector<std::uint8_t> encoded{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    const graphics::HdrImage image = decode(encoded, graphics::Image::kMaxSide, name);
    const std::vector<std::vector<std::uint16_t>> levels = image.toHalfLevels(true);
    const std::vector<std::uint8_t> texture = KtxFileWriter::writeHalfFloats(image.getWidth(), image.getHeight(), levels);

    const std::filesystem::path temporary = output.parent_path() / (output.filename().string() + ".converting");
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(texture.data()), static_cast<std::streamsize>(texture.size()));
        if (!file) {
            throw std::runtime_error(std::format("The texture \"{}\" could not be written.", output.generic_string()));
        }
    }

    std::filesystem::rename(temporary, output);
    return {.width = image.getWidth(), .height = image.getHeight(), .levels = levels.size()};
}

// The reader checks every offset, size and count of the file, loads no more than four floats for each pixel of the largest image, or twice the bytes of the half floats of the largest texture, and the image then keeps within the side and the bytes of a texture of the engine before its light is read.
graphics::HdrImage ExrConverter::decode(std::span<const std::uint8_t> encoded, int maxSide, std::string_view file) {
    const std::string subject = describe(file);
    const std::unique_ptr<exr_context, ContextRelease> context(exr_context_create(nullptr, nullptr));
    if (context == nullptr) {
        throw std::bad_alloc();
    }

    const auto side = static_cast<std::uint64_t>(maxSide);
    const std::uint64_t maxImageBytes = std::min(side * side * 16U, std::uint64_t{graphics::KtxTexture::kMaxBytes} * 2U);
    check(exr_context_set_max_image_bytes(context.get(), maxImageBytes), subject);
    const std::unique_ptr<exr_image, ImageRelease> image(new exr_image{});
    check(exr_load_from_memory_ctx(context.get(), encoded.data(), encoded.size(), nullptr, image.get()), subject);
    if (image->num_parts < 1 || image->parts == nullptr) {
        throw std::runtime_error(subject + " is damaged, or it is not an OpenEXR file.");
    }

    const exr_part& part = image->parts[0];
    if (part.is_deep != 0) {
        throw std::runtime_error(subject + " holds deep samples, which no texture keeps. Save it as a flat image.");
    }

    if (part.width < 1 || part.height < 1 || part.width > maxSide || part.height > maxSide) {
        throw std::runtime_error(std::format("{} of {} by {} pixels cannot be converted. The image may have from 1 to {} pixels on a side.", subject, part.width, part.height, maxSide));
    }

    if (getTextureBytes(part.width, part.height) > graphics::KtxTexture::kMaxBytes) {
        throw std::runtime_error(std::format("{} of {} by {} pixels makes a texture larger than the {} MiB that a texture may take. Save it smaller.", subject, part.width, part.height, graphics::KtxTexture::kMaxBytes / (1024U * 1024U)));
    }

    std::vector<float> light = readLight(part, subject);
    const std::optional<math::Mat3> toSrgb = part.header.has_chromaticities != 0 ? std::optional(getToSrgb(std::to_array(part.header.chromaticities), subject)) : std::nullopt;
    for (std::size_t index = 0; index < light.size(); index += 4) {
        const bool finite = std::isfinite(light[index]) && std::isfinite(light[index + 1]) && std::isfinite(light[index + 2]) && std::isfinite(light[index + 3]);
        if (!finite) {
            const std::size_t pixel = index / 4;
            const auto width = static_cast<std::size_t>(part.width);
            throw std::runtime_error(std::format("{} holds a value that is infinite or not a number at the pixel {} of the row {}. Save it with finite values.", subject, pixel % width, pixel / width));
        }

        if (toSrgb) {
            const math::Vec3 color = *toSrgb * math::Vec3{light[index], light[index + 1], light[index + 2]};
            light[index] = color.x;
            light[index + 1] = color.y;
            light[index + 2] = color.z;
        }
    }

    return {part.width, part.height, std::move(light)};
}

void ExrConverter::check(int result, const std::string& subject) {
    switch (static_cast<exr_result>(result)) {
    case EXR_SUCCESS:
        return;
    case EXR_ERROR_OUT_OF_MEMORY:
        throw std::bad_alloc();
    case EXR_ERROR_UNSUPPORTED:
        throw std::runtime_error(subject + " uses a part of OpenEXR that Haylen does not convert, such as the compressions DWAA and DWAB. Save it with the compression ZIP, PIZ or none.");
    case EXR_ERROR_LIMIT_EXCEEDED:
        throw std::runtime_error(subject + " holds more pixels or more data than Haylen converts. Save it smaller.");
    default:
        throw std::runtime_error(subject + " is damaged, or it is not an OpenEXR file.");
    }
}

// The reader widens every channel to floats in the order of their names, from which the color takes red, green, blue and alpha, or the luminance as gray, while the luminance and chroma of an image without those channels come back as red, green, blue and alpha.
std::vector<float> ExrConverter::readLight(const exr_part& part, const std::string& subject) {
    const std::size_t pixels = static_cast<std::size_t>(part.width) * static_cast<std::size_t>(part.height);
    float* read = nullptr;
    int width = 0;
    int height = 0;
    int channels = 4;
    const bool chroma = exr_part_is_luminance_chroma(&part) != 0;
    const exr_result result = chroma ? exr_part_yc_to_rgba_float(nullptr, &part, &read, &width, &height) : exr_part_to_rgba_float(nullptr, &part, &read, &width, &height, &channels);
    const std::unique_ptr<float, Release> owned(read);
    check(result, subject);
    if (owned == nullptr || width != part.width || height != part.height || (!chroma && channels != part.header.num_channels)) {
        throw std::runtime_error(subject + " is damaged, or it is not an OpenEXR file.");
    }

    const std::span<const float> values(owned.get(), pixels * static_cast<std::size_t>(channels));
    std::vector<float> light(pixels * 4U);
    if (chroma) {
        std::ranges::copy(values, light.begin());
        return light;
    }

    const std::span<const exr_channel> named(part.header.channels, static_cast<std::size_t>(part.header.num_channels));
    const std::optional<std::size_t> red = findChannel(named, "R");
    const std::optional<std::size_t> green = findChannel(named, "G");
    const std::optional<std::size_t> blue = findChannel(named, "B");
    const std::optional<std::size_t> luminance = findChannel(named, "Y");
    const std::optional<std::size_t> alpha = findChannel(named, "A");
    const bool color = red && green && blue;
    if (!color && !luminance) {
        throw std::runtime_error(subject + " holds no channels \"R\", \"G\" and \"B\" and no channel \"Y\" in its first part, so it has no color to convert.");
    }

    const std::array<std::size_t, 3> sources = color ? std::array{*red, *green, *blue} : std::array{*luminance, *luminance, *luminance};
    const auto stride = static_cast<std::size_t>(channels);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        const float* in = &values[pixel * stride];
        float* out = &light[pixel * 4U];
        out[0] = in[sources[0]];
        out[1] = in[sources[1]];
        out[2] = in[sources[2]];
        out[3] = alpha ? in[*alpha] : 1.0F;
    }

    return light;
}

std::optional<std::size_t> ExrConverter::findChannel(std::span<const exr_channel> channels, std::string_view name) {
    for (std::size_t index = 0; index < channels.size(); ++index) {
        if (name == channels[index].name) {
            return index;
        }
    }

    return std::nullopt;
}

// The light moves through the space of XYZ, with the white point of the file adapted to the white of sRGB through the cone responses of Bradford, so a white of the file stays white.
math::Mat3 ExrConverter::getToSrgb(const Chromaticities& chromaticities, const std::string& subject) {
    static constexpr math::Mat3 kBradford = math::Mat3::fromColumns({0.8951F, -0.7502F, 0.0389F}, {0.2664F, 1.7135F, -0.0685F}, {-0.1614F, 0.0367F, 1.0296F});

    const bool finite = std::ranges::all_of(chromaticities, [](float value) { return std::isfinite(value); });
    const bool positive = chromaticities[1] > 0.0F && chromaticities[3] > 0.0F && chromaticities[5] > 0.0F && chromaticities[7] > 0.0F;
    if (!finite || !positive || !getToXyz(chromaticities).isInvertible()) {
        throw std::runtime_error(subject + " declares chromaticities that make no colors. Save it with the primaries and the white point of its color space.");
    }

    const math::Mat3 source = getToXyz(chromaticities);
    const math::Vec3 sourceCone = kBradford * toXyz(chromaticities[6], chromaticities[7]);
    const math::Vec3 targetCone = kBradford * toXyz(kSrgb[6], kSrgb[7]);
    const math::Mat3 adaptation = kBradford.getInverse() * math::Mat3::scaling(targetCone / sourceCone) * kBradford;
    return getToXyz(kSrgb).getInverse() * adaptation * source;
}

// The columns are the XYZ of the primaries, each scaled so that the three together make the white point.
math::Mat3 ExrConverter::getToXyz(const Chromaticities& chromaticities) {
    const math::Mat3 primaries = math::Mat3::fromColumns(toXyz(chromaticities[0], chromaticities[1]), toXyz(chromaticities[2], chromaticities[3]), toXyz(chromaticities[4], chromaticities[5]));
    if (!primaries.isInvertible()) {
        return primaries;
    }

    const math::Vec3 scale = primaries.getInverse() * toXyz(chromaticities[6], chromaticities[7]);
    return primaries * math::Mat3::scaling(scale);
}

// The XYZ of a chromaticity at a luminance of 1.
math::Vec3 ExrConverter::toXyz(float x, float y) {
    return {x / y, 1.0F, (1.0F - x - y) / y};
}

// The bytes of the half floats of every level of the texture, which the reader of KTX2 files bounds.
std::size_t ExrConverter::getTextureBytes(int width, int height) noexcept {
    std::size_t bytes = 0;
    int columns = width;
    int rows = height;
    while (true) {
        bytes += static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows) * 8U;
        if (columns == 1 && rows == 1) {
            return bytes;
        }

        columns = std::max(1, columns / 2);
        rows = std::max(1, rows / 2);
    }
}

std::string ExrConverter::describe(std::string_view file) {
    return file.empty() ? std::string("The OpenEXR image") : "The OpenEXR image \"" + std::string(file) + "\"";
}

} // namespace haylen::tools::content
