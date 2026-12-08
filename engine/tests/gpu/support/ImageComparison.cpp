#include "gpu/support/ImageComparison.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <system_error>

#include "gpu/support/GpuTestFiles.hpp"
#include "support/Environment.hpp"
#include "support/TestFiles.hpp"

namespace haylen::test {

ImageComparison::Result ImageComparison::compare(const graphics::Image& actual, const graphics::Image& expected, int tolerance) {
    if (actual.getWidth() != expected.getWidth() || actual.getHeight() != expected.getHeight()) {
        return {.differing = std::max(actual.getWidth() * actual.getHeight(), expected.getWidth() * expected.getHeight()), .largest = 255};
    }

    Result result;
    const std::span<const std::uint8_t> drawn = actual.getPixels();
    const std::span<const std::uint8_t> wanted = expected.getPixels();
    for (std::size_t pixel = 0; pixel < drawn.size(); pixel += 4) {
        int largest = 0;
        for (std::size_t channel = 0; channel < 4; ++channel) {
            largest = std::max(largest, std::abs(static_cast<int>(drawn[pixel + channel]) - static_cast<int>(wanted[pixel + channel])));
        }

        result.largest = std::max(result.largest, largest);
        result.differing += largest > tolerance ? 1 : 0;
    }

    return result;
}

ImageComparison::LightResult ImageComparison::compareLight(const graphics::Device::TargetLight& actual, const graphics::Device::TargetLight& expected, float relative) {
    LightResult result{.notFinite = countNotFinite(actual)};
    if (actual.width != expected.width || actual.height != expected.height) {
        result.differing = std::max(actual.width * actual.height, expected.width * expected.height);
        result.largest = std::numeric_limits<float>::infinity();
        return result;
    }

    const std::size_t pixels = static_cast<std::size_t>(actual.width) * static_cast<std::size_t>(actual.height);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        if (!isFinite(actual, pixel)) {
            result.differing += 1;
            continue;
        }

        float largest = 0.0F;
        for (std::size_t channel = 0; channel < 3; ++channel) {
            largest = std::max(largest, getRelativeDifference(actual.values[pixel * 4 + channel], expected.values[pixel * 4 + channel]));
        }

        result.largest = std::max(result.largest, largest);
        result.differing += largest > relative ? 1 : 0;
    }

    return result;
}

bool ImageComparison::isWritingReferences() {
    return Environment::get("HAYLEN_GPU_REFERENCES") == "write";
}

bool ImageComparison::isFinite(const graphics::Device::TargetLight& light, std::size_t pixel) {
    const auto channels = std::span(light.values).subspan(pixel * 4, 4);
    return std::ranges::all_of(channels, [](float value) { return std::isfinite(value); });
}

int ImageComparison::countNotFinite(const graphics::Device::TargetLight& light) {
    const std::size_t pixels = static_cast<std::size_t>(light.width) * static_cast<std::size_t>(light.height);
    int count = 0;
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        count += isFinite(light, pixel) ? 0 : 1;
    }

    return count;
}

float ImageComparison::getRelativeDifference(float drawn, float wanted) {
    return std::abs(drawn - wanted) / std::max(std::abs(wanted), kDarkestLight);
}

// The difference shows each pixel in the gray of its largest difference, opaque, so a pixel that differs stands out on black.
graphics::Image ImageComparison::makeDifference(const graphics::Image& actual, const graphics::Image& expected) {
    graphics::Image difference(actual.getWidth(), actual.getHeight(), math::Color::black());
    const std::span<const std::uint8_t> drawn = actual.getPixels();
    const std::span<const std::uint8_t> wanted = expected.getPixels();
    std::span<std::uint8_t> shown = difference.getWritablePixels();
    for (std::size_t pixel = 0; pixel < shown.size(); pixel += 4) {
        int largest = 0;
        for (std::size_t channel = 0; channel < 4; ++channel) {
            largest = std::max(largest, std::abs(static_cast<int>(drawn[pixel + channel]) - static_cast<int>(wanted[pixel + channel])));
        }

        std::fill_n(shown.begin() + static_cast<std::ptrdiff_t>(pixel), 3, static_cast<std::uint8_t>(largest));
    }

    return difference;
}

// The light shows with its colors clamped to the range from 0 to 1 as the bytes of a readback clamp them, opaque, with the pixels that are infinite or not a number in pure red.
graphics::Image ImageComparison::makeLightImage(const graphics::Device::TargetLight& light) {
    graphics::Image image(light.width, light.height, math::Color::black());
    std::span<std::uint8_t> shown = image.getWritablePixels();
    const std::size_t pixels = static_cast<std::size_t>(light.width) * static_cast<std::size_t>(light.height);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        if (!isFinite(light, pixel)) {
            shown[pixel * 4] = 255;
            continue;
        }

        for (std::size_t channel = 0; channel < 3; ++channel) {
            const float value = std::clamp(light.values[pixel * 4 + channel], 0.0F, 1.0F);
            shown[pixel * 4 + channel] = static_cast<std::uint8_t>(std::lround(value * 255.0F));
        }
    }

    return image;
}

// The difference shows each pixel in the gray of its largest relative difference, where a difference of the whole reference or more is white, and the pixels that are infinite or not a number in pure red.
graphics::Image ImageComparison::makeLightDifference(const graphics::Device::TargetLight& actual, const graphics::Device::TargetLight& expected) {
    graphics::Image difference(actual.width, actual.height, math::Color::black());
    std::span<std::uint8_t> shown = difference.getWritablePixels();
    const std::size_t pixels = static_cast<std::size_t>(actual.width) * static_cast<std::size_t>(actual.height);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        if (!isFinite(actual, pixel)) {
            shown[pixel * 4] = 255;
            continue;
        }

        float largest = 0.0F;
        for (std::size_t channel = 0; channel < 3; ++channel) {
            largest = std::max(largest, getRelativeDifference(actual.values[pixel * 4 + channel], expected.values[pixel * 4 + channel]));
        }

        const auto gray = static_cast<std::uint8_t>(std::lround(std::min(largest, 1.0F) * 255.0F));
        std::fill_n(shown.begin() + static_cast<std::ptrdiff_t>(pixel * 4), 3, gray);
    }

    return difference;
}

std::optional<graphics::Device::TargetLight> ImageComparison::decodeLight(std::span<const std::uint8_t> bytes) {
    // The header is three lines of text: the kind, the size and the scale, whose sign gives the byte order.
    std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::array<std::string_view, 3> lines{};
    for (std::string_view& line : lines) {
        const std::size_t end = text.find('\n');
        if (end == std::string_view::npos) {
            return std::nullopt;
        }

        line = text.substr(0, end);
        text.remove_prefix(end + 1);
    }

    const std::size_t space = lines[1].find(' ');
    const std::optional<int> width = readNumber(lines[1].substr(0, space));
    const std::optional<int> height = space == std::string_view::npos ? std::nullopt : readNumber(lines[1].substr(space + 1));
    if (lines[0] != "PF" || !width || !height || !lines[2].starts_with('-')) {
        return std::nullopt;
    }

    if (*width < 1 || *height < 1 || *width > kMaxLightSide || *height > kMaxLightSide) {
        return std::nullopt;
    }

    // The colors follow the header, three little endian floats a pixel with the bottom row first.
    const std::size_t pixels = static_cast<std::size_t>(*width) * static_cast<std::size_t>(*height);
    if (text.size() != pixels * 3 * sizeof(float)) {
        return std::nullopt;
    }

    graphics::Device::TargetLight light{.width = *width, .height = *height, .values = std::vector<float>(pixels * 4, 1.0F)};
    const std::span<const std::uint8_t> colors = bytes.subspan(bytes.size() - text.size());
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        const std::size_t row = pixel / static_cast<std::size_t>(*width);
        const std::size_t column = pixel % static_cast<std::size_t>(*width);
        const std::size_t target = (static_cast<std::size_t>(*height) - 1 - row) * static_cast<std::size_t>(*width) + column;
        for (std::size_t channel = 0; channel < 3; ++channel) {
            light.values[target * 4 + channel] = std::bit_cast<float>(readWord(colors.data() + (pixel * 3 + channel) * sizeof(float)));
        }

        if (!isFinite(light, target)) {
            return std::nullopt;
        }
    }

    return light;
}

std::vector<std::uint8_t> ImageComparison::encodeLight(const graphics::Device::TargetLight& light) {
    const std::string header = "PF\n" + std::to_string(light.width) + " " + std::to_string(light.height) + "\n-1.0\n";
    const std::size_t pixels = static_cast<std::size_t>(light.width) * static_cast<std::size_t>(light.height);
    std::vector<std::uint8_t> bytes(header.begin(), header.end());
    bytes.reserve(header.size() + pixels * 3 * sizeof(float));

    for (int row = light.height - 1; row >= 0; --row) {
        for (int column = 0; column < light.width; ++column) {
            const std::size_t pixel = static_cast<std::size_t>(row) * static_cast<std::size_t>(light.width) + static_cast<std::size_t>(column);
            for (std::size_t channel = 0; channel < 3; ++channel) {
                writeWord(bytes, std::bit_cast<std::uint32_t>(light.values[pixel * 4 + channel]));
            }
        }
    }

    return bytes;
}

std::optional<int> ImageComparison::readNumber(std::string_view text) {
    int value = 0;
    const char* end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || last != end) {
        return std::nullopt;
    }

    return value;
}

std::uint32_t ImageComparison::readWord(const std::uint8_t* bytes) {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8U) | (static_cast<std::uint32_t>(bytes[2]) << 16U) | (static_cast<std::uint32_t>(bytes[3]) << 24U);
}

void ImageComparison::writeWord(std::vector<std::uint8_t>& bytes, std::uint32_t word) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((word >> shift) & 0xFFU));
    }
}

void ImageComparison::write(const graphics::Image& image, const std::filesystem::path& path) {
    write(image.encodePng(), path);
}

void ImageComparison::write(std::span<const std::uint8_t> bytes, const std::filesystem::path& path) {
    std::filesystem::create_directories(path.parent_path());
    TestFiles::write(path, bytes);
}

void ImageComparison::expectReference(const graphics::Image& actual, std::string_view name, Tolerance tolerance) {
    const std::filesystem::path reference = GpuTestFiles::getReferencesDirectory() / (std::string(name) + ".png");
    if (isWritingReferences()) {
        write(actual, reference);
        std::cout << "Wrote the reference image \"" << reference.generic_string() << "\". Look at it before you commit it.\n";
        return;
    }

    if (!std::filesystem::exists(reference)) {
        ADD_FAILURE() << "The reference image \"" << reference.generic_string() << "\" does not exist. Run the GPU tests with \"HAYLEN_GPU_REFERENCES=write\" on a device that draws the scene right, look at the image and commit it.";
        return;
    }

    const graphics::Image expected = graphics::Image::decode(TestFiles::read(reference));
    const Result result = compare(actual, expected, tolerance.channel);
    if (result.differing <= tolerance.allowedPixels) {
        return;
    }

    const std::filesystem::path output = GpuTestFiles::getOutputDirectory() / std::string(name);
    write(actual, output / "drawn.png");

    if (actual.getWidth() == expected.getWidth() && actual.getHeight() == expected.getHeight()) {
        write(makeDifference(actual, expected), output / "difference.png");
    }

    ADD_FAILURE() << "The image of \"" << name << "\" differs from its reference in " << result.differing << " pixels, by up to " << result.largest << ", and allows " << tolerance.allowedPixels << " pixels past " << tolerance.channel << ". The image it drew and the difference are in \"" << output.generic_string() << "\".";
}

void ImageComparison::expectLightReference(const graphics::Device::TargetLight& actual, std::string_view name, LightTolerance tolerance) {
    const std::filesystem::path reference = GpuTestFiles::getReferencesDirectory() / (std::string(name) + ".pfm");
    const std::filesystem::path output = GpuTestFiles::getOutputDirectory() / std::string(name);
    const int notFinite = countNotFinite(actual);
    if (notFinite > 0) {
        write(makeLightImage(actual), output / "drawn.png");
        ADD_FAILURE() << "The light of \"" << name << "\" holds " << notFinite << " pixels that are infinite or not a number, which show in red in \"" << (output / "drawn.png").generic_string() << "\".";
        return;
    }

    if (isWritingReferences()) {
        write(encodeLight(actual), reference);
        write(makeLightImage(actual), output / "drawn.png");
        std::cout << "Wrote the reference light \"" << reference.generic_string() << "\". Look at it, and at \"" << (output / "drawn.png").generic_string() << "\", before you commit it.\n";
        return;
    }

    if (!std::filesystem::exists(reference)) {
        ADD_FAILURE() << "The reference light \"" << reference.generic_string() << "\" does not exist. Run the GPU tests with \"HAYLEN_GPU_REFERENCES=write\" on a device that draws the scene right, look at the light and commit it.";
        return;
    }

    const std::optional<graphics::Device::TargetLight> expected = decodeLight(TestFiles::read(reference));
    if (!expected) {
        ADD_FAILURE() << "The reference light \"" << reference.generic_string() << "\" is damaged. It must be a Portable FloatMap of finite little endian colors, so write it again with \"HAYLEN_GPU_REFERENCES=write\".";
        return;
    }

    const LightResult result = compareLight(actual, *expected, tolerance.relative);
    if (result.differing <= tolerance.allowedPixels) {
        return;
    }

    write(makeLightImage(actual), output / "drawn.png");
    write(encodeLight(actual), output / "drawn.pfm");

    if (actual.width == expected->width && actual.height == expected->height) {
        write(makeLightDifference(actual, *expected), output / "difference.png");
    }

    ADD_FAILURE() << "The light of \"" << name << "\" differs from its reference in " << result.differing << " pixels, by up to " << result.largest << " of the reference, and allows " << tolerance.allowedPixels << " pixels past " << tolerance.relative << ". The light it drew and the difference are in \"" << output.generic_string() << "\".";
}

} // namespace haylen::test
