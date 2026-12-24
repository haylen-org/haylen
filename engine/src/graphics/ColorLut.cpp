#include "haylen/graphics/ColorLut.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include <fast_float/fast_float.h>

#include "haylen/graphics/Image.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics {

ColorLut::ColorLut(int steps, std::vector<math::Vec3> values) : size(steps), colors(std::move(values)) {}

std::optional<ColorLut> ColorLut::parse(std::span<const std::uint8_t> bytes, std::string_view name) {
    const std::string_view line = findFirstLine(bytes);
    if (std::ranges::find(kCubeKeywords, line.substr(0, line.find_first_of(" \t"))) != kCubeKeywords.end()) {
        return parseCube(bytes, name);
    }

    const bool numbers = !line.empty() && line.find_first_not_of("0123456789.+-eE \t") == std::string_view::npos;
    return numbers ? std::optional(parse3dl(bytes, name)) : std::nullopt;
}

// The keywords come before the steps, and every step is a line of three numbers with red changing fastest.
ColorLut ColorLut::parseCube(std::span<const std::uint8_t> bytes, std::string_view name) {
    long long steps = 0;
    math::Vec3 low{};
    math::Vec3 high{1.0F, 1.0F, 1.0F};
    std::vector<math::Vec3> values;
    for (const std::string_view line : readLines(bytes, name)) {
        const char first = line.front();
        const bool keyword = (first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z');
        if (!keyword) {
            const std::vector<float> numbers = readNumbers(line, name);
            if (steps == 0 || numbers.size() != 3 || values.size() >= static_cast<std::size_t>(steps * steps * steps)) {
                throw std::invalid_argument(std::format("The color table \"{}\" holds a line of steps that is not three numbers after \"LUT_3D_SIZE\" or more steps than its size.", name));
            }

            values.push_back({numbers[0], numbers[1], numbers[2]});
            continue;
        }

        const std::string_view word = line.substr(0, line.find_first_of(" \t"));
        const std::string_view rest = line.substr(word.size());
        if (word == "TITLE") {
            continue;
        }

        if (word == "LUT_1D_SIZE") {
            throw std::invalid_argument(std::format("The color table \"{}\" holds a table of one dimension, and a camera grades only through a table of three dimensions.", name));
        }

        const std::vector<float> numbers = readNumbers(rest, name);
        if (word == "LUT_3D_SIZE" && numbers.size() == 1 && steps == 0 && std::floor(numbers[0]) == numbers[0]) {
            steps = static_cast<long long>(numbers[0]);
            checkSize(steps, name);
            values.reserve(static_cast<std::size_t>(steps * steps * steps));
        } else if (word == "DOMAIN_MIN" && numbers.size() == 3) {
            low = {numbers[0], numbers[1], numbers[2]};
        } else if (word == "DOMAIN_MAX" && numbers.size() == 3) {
            high = {numbers[0], numbers[1], numbers[2]};
        } else if (word == "LUT_3D_INPUT_RANGE" && numbers.size() == 2) {
            low = {numbers[0], numbers[0], numbers[0]};
            high = {numbers[1], numbers[1], numbers[1]};
        } else {
            throw std::invalid_argument(std::format("The color table \"{}\" holds the line \"{}\", which is no keyword of a \".cube\" file with its numbers.", name, line.substr(0, 40)));
        }
    }

    if (low != math::Vec3{} || high != math::Vec3{1.0F, 1.0F, 1.0F}) {
        throw std::invalid_argument(std::format("The domain of the color table \"{}\" is not 0 to 1, so it grades light rather than the colors of a screen, which a camera grades.", name));
    }

    if (steps == 0 || values.size() != static_cast<std::size_t>(steps * steps * steps)) {
        throw std::invalid_argument(std::format("The color table \"{}\" lacks \"LUT_3D_SIZE\" or holds fewer steps than its size asks for.", name));
    }

    return {static_cast<int>(steps), std::move(values)};
}

// The first line of numbers gives the input value of each step, so its count is the size, and every step after it is a line of three whole numbers with blue changing fastest, whose largest value tells the bits of the file: 10, 12 or 16.
ColorLut ColorLut::parse3dl(std::span<const std::uint8_t> bytes, std::string_view name) {
    const std::vector<std::string_view> lines = readLines(bytes, name);
    if (lines.empty()) {
        throw std::invalid_argument(std::format("The color table \"{}\" holds no steps.", name));
    }

    const long long steps = static_cast<long long>(readNumbers(lines.front(), name).size());
    checkSize(steps, name);
    const auto count = static_cast<std::size_t>(steps * steps * steps);
    if (lines.size() != count + 1) {
        throw std::invalid_argument(std::format("The color table \"{}\" holds {} lines of steps, and its size of {} asks for {}.", name, lines.size() - 1, steps, count));
    }

    std::vector<math::Vec3> read(count);
    float largest = 0.0F;
    for (std::size_t index = 0; index < count; ++index) {
        const std::vector<float> numbers = readNumbers(lines[index + 1], name);
        if (numbers.size() != 3 || numbers[0] < 0.0F || numbers[1] < 0.0F || numbers[2] < 0.0F) {
            throw std::invalid_argument(std::format("The color table \"{}\" holds a line of steps that is not three numbers of 0 or more.", name));
        }

        read[index] = {numbers[0], numbers[1], numbers[2]};
        largest = std::max({largest, numbers[0], numbers[1], numbers[2]});
    }

    constexpr std::array<float, 3> kDepths{1023.0F, 4095.0F, 65535.0F};
    const auto depth = std::ranges::find_if(kDepths, [largest](float top) { return largest <= top; });
    if (depth == kDepths.end()) {
        throw std::invalid_argument(std::format("The color table \"{}\" holds values above 65535, the largest of 16 bits.", name));
    }

    const auto side = static_cast<std::size_t>(steps);
    std::vector<math::Vec3> values(count);
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t red = index / (side * side);
        const std::size_t green = (index / side) % side;
        const std::size_t blue = index % side;
        values[red + green * side + blue * side * side] = read[index] * (1.0F / *depth);
    }

    return {static_cast<int>(steps), std::move(values)};
}

ColorLut ColorLut::fromStrip(const Image& image, std::string_view name) {
    const int steps = image.getHeight();
    if (steps < kMinSize || steps > kMaxSize || image.getWidth() != steps * steps) {
        throw std::invalid_argument(std::format("The color table \"{}\" is an image of {} by {} pixels, while a strip of a table is a row of square tiles, as many as their side, from {} to {} pixels.", name, image.getWidth(), image.getHeight(), kMinSize, kMaxSize));
    }

    const auto side = static_cast<std::size_t>(steps);
    std::vector<math::Vec3> values(side * side * side);
    for (int blue = 0; blue < steps; ++blue) {
        for (int green = 0; green < steps; ++green) {
            for (int red = 0; red < steps; ++red) {
                const math::Color pixel = image.getPixel(blue * steps + red, green);
                values[static_cast<std::size_t>(red) + static_cast<std::size_t>(green) * side + static_cast<std::size_t>(blue) * side * side] = {pixel.r, pixel.g, pixel.b};
            }
        }
    }

    return {steps, std::move(values)};
}

ColorLut ColorLut::identity(int size) {
    checkSize(size, "identity");
    const auto side = static_cast<std::size_t>(size);
    const float scale = 1.0F / static_cast<float>(size - 1);
    std::vector<math::Vec3> values(side * side * side);
    for (std::size_t index = 0; index < values.size(); ++index) {
        values[index] = {static_cast<float>(index % side) * scale, static_cast<float>((index / side) % side) * scale, static_cast<float>(index / (side * side)) * scale};
    }

    return {size, std::move(values)};
}

math::Vec3 ColorLut::sample(math::Vec3 color) const noexcept {
    const float last = static_cast<float>(size - 1);
    const math::Vec3 place{std::clamp(color.x, 0.0F, 1.0F) * last, std::clamp(color.y, 0.0F, 1.0F) * last, std::clamp(color.z, 0.0F, 1.0F) * last};
    const auto side = static_cast<std::size_t>(size);
    const auto lowRed = std::min(static_cast<std::size_t>(place.x), side - 2);
    const auto lowGreen = std::min(static_cast<std::size_t>(place.y), side - 2);
    const auto lowBlue = std::min(static_cast<std::size_t>(place.z), side - 2);
    const math::Vec3 blend{place.x - static_cast<float>(lowRed), place.y - static_cast<float>(lowGreen), place.z - static_cast<float>(lowBlue)};

    math::Vec3 result{};
    for (std::size_t corner = 0; corner < 8; ++corner) {
        const std::size_t red = lowRed + (corner & 1U);
        const std::size_t green = lowGreen + ((corner >> 1U) & 1U);
        const std::size_t blue = lowBlue + ((corner >> 2U) & 1U);
        const float weight = ((corner & 1U) != 0 ? blend.x : 1.0F - blend.x) * (((corner >> 1U) & 1U) != 0 ? blend.y : 1.0F - blend.y) * (((corner >> 2U) & 1U) != 0 ? blend.z : 1.0F - blend.z);
        result = result + colors[red + green * side + blue * side * side] * weight;
    }

    return result;
}

std::vector<std::byte> ColorLut::toHalfTexels() const {
    constexpr std::size_t kTexelBytes = 4 * sizeof(std::uint16_t);
    std::vector<std::byte> texels(colors.size() * kTexelBytes);
    const std::uint16_t one = math::HalfFloat::fromFloat(1.0F);
    for (std::size_t index = 0; index < colors.size(); ++index) {
        const std::array<std::uint16_t, 4> texel{math::HalfFloat::fromFloat(colors[index].x), math::HalfFloat::fromFloat(colors[index].y), math::HalfFloat::fromFloat(colors[index].z), one};
        std::memcpy(texels.data() + index * kTexelBytes, texel.data(), kTexelBytes);
    }

    return texels;
}

std::string_view ColorLut::findFirstLine(std::span<const std::uint8_t> bytes) noexcept {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        const std::string_view line = trim(text.substr(start, end - start));
        if (!line.empty()) {
            return line;
        }

        start = end + 1;
    }

    return {};
}

std::string_view ColorLut::trim(std::string_view line) noexcept {
    const std::string_view content = line.substr(0, line.find('#'));
    const std::size_t first = content.find_first_not_of(" \t\r");
    return first == std::string_view::npos ? std::string_view() : content.substr(first, content.find_last_not_of(" \t\r") - first + 1);
}

// The text splits at line ends, a `#` starts a comment to the end of its line, and empty lines leave no line.
std::vector<std::string_view> ColorLut::readLines(std::span<const std::uint8_t> bytes, std::string_view name) {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (text.find('\0') != std::string_view::npos) {
        throw std::invalid_argument(std::format("The color table \"{}\" is no text file.", name));
    }

    std::vector<std::string_view> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        const std::string_view line = trim(text.substr(start, end - start));
        if (!line.empty()) {
            lines.push_back(line);
        }

        start = end + 1;
    }

    return lines;
}

std::vector<float> ColorLut::readNumbers(std::string_view line, std::string_view name) {
    std::vector<float> numbers;
    std::size_t start = line.find_first_not_of(" \t");
    while (start != std::string_view::npos) {
        const std::size_t end = std::min(line.find_first_of(" \t", start), line.size());
        float value = 0.0F;
        const auto [stop, error] = fast_float::from_chars(line.data() + start, line.data() + end, value);
        if (error != std::errc() || stop != line.data() + end || !std::isfinite(value)) {
            throw std::invalid_argument(std::format("The color table \"{}\" holds \"{}\", which is not a number.", name, line.substr(start, std::min<std::size_t>(end - start, 40))));
        }

        numbers.push_back(value);
        start = line.find_first_not_of(" \t", end);
    }

    return numbers;
}

void ColorLut::checkSize(long long steps, std::string_view name) {
    if (steps < kMinSize || steps > kMaxSize) {
        throw std::invalid_argument(std::format("The color table \"{}\" has {} steps on each axis, and a table takes from {} to {}.", name, steps, kMinSize, kMaxSize));
    }
}

} // namespace haylen::graphics
