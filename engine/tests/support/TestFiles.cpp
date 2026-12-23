#include "support/TestFiles.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>

#include "graphics/KtxWriter.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::test {

std::vector<std::uint8_t> TestFiles::read(const std::filesystem::path& file) {
    const std::string text = readText(file);
    return {text.begin(), text.end()};
}

std::string TestFiles::readText(const std::filesystem::path& file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        throw std::runtime_error("The test could not open the file \"" + file.string() + "\".");
    }

    std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (stream.bad()) {
        throw std::runtime_error("The test could not read the file \"" + file.string() + "\".");
    }

    return text;
}

void TestFiles::write(const std::filesystem::path& file, std::span<const std::uint8_t> bytes) {
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream) {
        throw std::runtime_error("The test could not write the file \"" + file.string() + "\".");
    }
}

void TestFiles::write(const std::filesystem::path& file, std::string_view text) {
    write(file, std::span(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

void TestFiles::append(const std::filesystem::path& file, std::string_view text) {
    std::ofstream stream(file, std::ios::binary | std::ios::app);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.close();
    if (!stream) {
        throw std::runtime_error("The test could not append to the file \"" + file.string() + "\".");
    }
}

void TestFiles::damage(const std::filesystem::path& file, std::uintmax_t offset) {
    std::fstream stream(file, std::ios::binary | std::ios::in | std::ios::out);
    stream.seekg(static_cast<std::streamoff>(offset));
    const int byte = stream.get();
    stream.seekp(static_cast<std::streamoff>(offset));
    stream.put(static_cast<char>(byte ^ 0x01));
    stream.close();
    if (byte == std::char_traits<char>::eof() || !stream) {
        throw std::runtime_error("The test could not damage the byte " + std::to_string(offset) + " of the file \"" + file.string() + "\".");
    }
}

std::vector<std::uint8_t> TestFiles::bytes(const std::string& text) {
    return {text.begin(), text.end()};
}

std::string TestFiles::toText(std::span<const std::uint8_t> data) {
    return {data.begin(), data.end()};
}

std::vector<std::uint8_t> TestFiles::pngImage(int width, int height, std::uint32_t rgba) {
    return graphics::Image(width, height, math::Color::fromHex(rgba)).encodePng();
}

std::vector<std::uint8_t> TestFiles::ktxTexture(int side) {
    std::vector<std::vector<std::uint8_t>> levels;
    for (int size = side; size > 0; size /= 2) {
        levels.push_back(randomBytes(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4, static_cast<std::uint64_t>(size)));
    }

    return graphics::KtxWriter::write(graphics::KtxWriter::Format::rgba8(true), {.width = side, .height = side}, levels, graphics::KtxWriter::kFastestCompression);
}

std::vector<std::uint8_t> TestFiles::wav(std::uint32_t sampleRate, std::uint16_t channels, const std::vector<float>& samples) {
    std::vector<std::int16_t> values(samples.size());
    std::ranges::transform(samples, values.begin(), [](float sample) { return static_cast<std::int16_t>(std::lround(std::clamp(sample, -1.0F, 1.0F) * 32767.0F)); });
    return wavOf(1, sampleRate, channels, sizeof(std::int16_t), std::as_bytes(std::span(values)));
}

std::vector<std::uint8_t> TestFiles::floatWav(std::uint32_t sampleRate, std::uint16_t channels, const std::vector<float>& samples) {
    return wavOf(3, sampleRate, channels, sizeof(float), std::as_bytes(std::span(samples)));
}

std::vector<std::uint8_t> TestFiles::wavOf(std::uint16_t encoding, std::uint32_t sampleRate, std::uint16_t channels, std::size_t sampleBytes, std::span<const std::byte> data) {
    std::vector<std::uint8_t> file;
    // clang-format off
    const auto append = [&file](std::size_t value, int bytes) {
        for (int index = 0; index < bytes; ++index) {
            file.push_back(static_cast<std::uint8_t>((value >> (8 * index)) & 0xFFU));
        }
    };
    // clang-format on
    const auto appendText = [&file](const char* text) { file.insert(file.end(), text, text + 4); };

    appendText("RIFF");
    append(36 + data.size(), 4);
    appendText("WAVE");
    appendText("fmt ");
    append(16, 4);
    append(encoding, 2);
    append(channels, 2);
    append(sampleRate, 4);
    append(sampleRate * channels * sampleBytes, 4);
    append(channels * sampleBytes, 2);
    append(8 * sampleBytes, 2);
    appendText("data");
    append(data.size(), 4);
    std::ranges::transform(data, std::back_inserter(file), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return file;
}

std::vector<std::uint8_t> TestFiles::randomBytes(std::size_t size, std::uint64_t seed) {
    std::vector<std::uint8_t> bytes(size);
    std::uint64_t state = seed;
    for (std::size_t offset = 0; offset < size; offset += sizeof(std::uint64_t)) {
        state += 0x9E3779B97F4A7C15;
        std::uint64_t value = state;
        value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9;
        value = (value ^ (value >> 27)) * 0x94D049BB133111EB;
        value ^= value >> 31;
        for (std::size_t index = 0; index < sizeof(value) && offset + index < size; ++index) {
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
        }
    }

    return bytes;
}

} // namespace haylen::test
