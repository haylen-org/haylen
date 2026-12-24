#include "haylen/3d/graphics/VolumeData3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <stdexcept>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics3d {

VolumeData3D::VolumeData3D(Size counts, Format kept) : size(counts), format(kept) {
    if (format == Format::Byte) {
        bytes.resize(static_cast<std::size_t>(count(size)));
    } else {
        halves.resize(static_cast<std::size_t>(count(size)));
    }
}

std::uint64_t VolumeData3D::count(Size size) noexcept {
    return static_cast<std::uint64_t>(size.width) * static_cast<std::uint64_t>(size.height) * static_cast<std::uint64_t>(size.depth);
}

void VolumeData3D::check(Size size, std::size_t given) {
    // Sides of 16 bits keep every count of values within 64 bits.
    constexpr int kMostSide = std::numeric_limits<std::uint16_t>::max();
    const auto fits = [](int side) { return side >= 1 && side <= kMostSide; };
    if (!fits(size.width) || !fits(size.height) || !fits(size.depth)) {
        throw std::invalid_argument(std::format("A volume needs from 1 to {} values along each side, not {} by {} by {}.", kMostSide, size.width, size.height, size.depth));
    }

    if (given != count(size)) {
        throw std::invalid_argument(std::format("A volume of {} by {} by {} takes {} values, not {}.", size.width, size.height, size.depth, count(size), given));
    }
}

bool VolumeData3D::areValid(std::span<const float> values) noexcept {
    return std::ranges::all_of(values, [](float value) { return std::abs(value) <= kLargest; });
}

void VolumeData3D::check(std::span<const float> values) {
    if (!areValid(values)) {
        throw std::invalid_argument(std::format("The values of a volume must be finite numbers from {} to {}.", -kLargest, kLargest));
    }
}

std::shared_ptr<VolumeData3D> VolumeData3D::fromValues(Size size, std::span<const float> values) {
    check(size, values.size());
    check(values);
    std::shared_ptr<VolumeData3D> data(new VolumeData3D(size, Format::Half));
    std::ranges::transform(values, data->halves.begin(), math::HalfFloat::fromFloat);
    data->finish();
    return data;
}

std::shared_ptr<VolumeData3D> VolumeData3D::fromBytes(Size size, std::span<const std::uint8_t> values) {
    check(size, values.size());
    std::shared_ptr<VolumeData3D> data(new VolumeData3D(size, Format::Byte));
    std::ranges::copy(values, data->bytes.begin());
    data->finish();
    return data;
}

std::shared_ptr<VolumeData3D> VolumeData3D::fromImage(const graphics::TextureImage& image, std::string_view file) {
    using PixelFormat = gpu::Device::PixelFormat;
    const PixelFormat pixels = image.getFormat();
    const bool known = pixels == PixelFormat::R8 || pixels == PixelFormat::R16Float || pixels == PixelFormat::R32Float;
    if (image.getType() != gpu::Device::TextureType::Volume || image.getFileLevels().empty() || !known) {
        throw std::invalid_argument(std::format("The file \"{}\" holds no volume of one number for each cell. Save it as a KTX2 file of a 3D texture in the format \"r8\", \"r16Float\" or \"r32Float\".", file));
    }

    const Size size{.width = image.getWidth(), .height = image.getHeight(), .depth = image.getDepth()};
    const std::vector<std::byte>& level = image.getFileLevels().front();
    if (pixels == PixelFormat::R8) {
        return fromBytes(size, std::span(reinterpret_cast<const std::uint8_t*>(level.data()), level.size()));
    }

    std::vector<float> values(level.size() / (pixels == PixelFormat::R32Float ? sizeof(float) : sizeof(std::uint16_t)));
    if (pixels == PixelFormat::R32Float) {
        std::memcpy(values.data(), level.data(), values.size() * sizeof(float));
    } else {
        std::vector<std::uint16_t> read(values.size());
        std::memcpy(read.data(), level.data(), read.size() * sizeof(std::uint16_t));
        std::ranges::transform(read, values.begin(), math::HalfFloat::toFloat);
    }

    if (!areValid(values)) {
        throw std::invalid_argument(std::format("The file \"{}\" holds a volume with values that are not finite numbers from {} to {}. Scale its values into that range and save it again.", file, -kLargest, kLargest));
    }

    return fromValues(size, values);
}

void VolumeData3D::finish() {
    const int longest = std::max({size.width, size.height, size.depth});
    // A volume too large for every side takes the last one.
    blockSide = *std::ranges::find_if(kBlockSides.begin(), kBlockSides.end() - 1, [longest](int side) { return longest <= side * kMostBlocks; });
    const auto countBlocks = [this](int cells) { return (cells + blockSide - 1) / blockSide; };
    blockCounts = {.width = countBlocks(size.width), .height = countBlocks(size.height), .depth = countBlocks(size.depth)};
    blocks.resize(static_cast<std::size_t>(count(blockCounts)));
    sliceVersions.assign(static_cast<std::size_t>(size.depth), 0);
    gatherBlocks({.size = size});
}

// A block blends in the values one cell past its sides, so a value that changes reaches the blocks beside its own too.
void VolumeData3D::gatherBlocks(const Region& region) {
    const auto first = [this](int cell) { return std::max(cell - 1, 0) / blockSide; };
    const auto last = [this](int cell, int length, int most) { return std::min((cell + length) / blockSide, most - 1); };
    for (int z = first(region.z); z <= last(region.z, region.size.depth, blockCounts.depth); ++z) {
        for (int y = first(region.y); y <= last(region.y, region.size.height, blockCounts.height); ++y) {
            for (int x = first(region.x); x <= last(region.x, region.size.width, blockCounts.width); ++x) {
                blocks[static_cast<std::size_t>((z * blockCounts.height + y) * blockCounts.width + x)] = gatherBlock(x, y, z);
            }
        }
    }

    range = blocks.front();
    for (const math::FloatRange& block : blocks) {
        range = {.min = std::min(range.min, block.min), .max = std::max(range.max, block.max)};
    }
}

math::FloatRange VolumeData3D::gatherBlock(int x, int y, int z) const noexcept {
    const auto first = [this](int block) { return std::max(block * blockSide - 1, 0); };
    const auto last = [this](int block, int cells) { return std::min((block + 1) * blockSide, cells - 1); };
    math::FloatRange found{.min = std::numeric_limits<float>::infinity(), .max = -std::numeric_limits<float>::infinity()};
    for (int slice = first(z); slice <= last(z, size.depth); ++slice) {
        for (int row = first(y); row <= last(y, size.height); ++row) {
            const std::size_t start = getPlace(0, row, slice);
            for (int column = first(x); column <= last(x, size.width); ++column) {
                const float value = get(start + static_cast<std::size_t>(column));
                found = {.min = std::min(found.min, value), .max = std::max(found.max, value)};
            }
        }
    }

    return found;
}

void VolumeData3D::update(const Region& region, std::span<const float> values) {
    const auto fits = [](int first, int length, int most) { return first >= 0 && length <= most - first; };
    if (!fits(region.x, region.size.width, size.width) || !fits(region.y, region.size.height, size.height) || !fits(region.z, region.size.depth, size.depth)) {
        throw std::invalid_argument(std::format("The box of values reaches past the volume, which has {} by {} by {} of them.", size.width, size.height, size.depth));
    }

    check(region.size, values.size());
    check(values);

    ++version;
    std::size_t next = 0;
    for (int z = region.z; z < region.z + region.size.depth; ++z) {
        sliceVersions[static_cast<std::size_t>(z)] = version;
        for (int y = region.y; y < region.y + region.size.height; ++y) {
            const std::size_t start = getPlace(region.x, y, z);
            for (int x = 0; x < region.size.width; ++x) {
                put(start + static_cast<std::size_t>(x), values[next]);
                ++next;
            }
        }
    }

    gatherBlocks(region);
}

float VolumeData3D::sample(math::Vec3 place) const noexcept {
    // The cells before and after the place along an axis, with the share of the second one.
    struct Blend {
        int first = 0;
        int second = 0;
        float share = 0.0F;
    };
    // clang-format off
    const auto find = [](float along, int cells) {
        const float cell = std::clamp(along * static_cast<float>(cells) - 0.5F, 0.0F, static_cast<float>(cells - 1));
        const int first = static_cast<int>(cell);
        return Blend{.first = first, .second = std::min(first + 1, cells - 1), .share = cell - static_cast<float>(first)};
    };
    // clang-format on
    const Blend x = find(place.x, size.width);
    const Blend y = find(place.y, size.height);
    const Blend z = find(place.z, size.depth);
    const auto along = [this, &x](int row, int slice) { return std::lerp(get(getPlace(x.first, row, slice)), get(getPlace(x.second, row, slice)), x.share); };
    const auto across = [&along, &y](int slice) { return std::lerp(along(y.first, slice), along(y.second, slice), y.share); };
    return std::lerp(across(z.first), across(z.second), z.share);
}

std::span<const std::byte> VolumeData3D::getBytes() const noexcept {
    return format == Format::Byte ? std::as_bytes(std::span(bytes)) : std::as_bytes(std::span(halves));
}

std::span<const std::byte> VolumeData3D::getSliceBytes(int slice) const {
    const std::span<const std::byte> all = getBytes();
    const std::size_t one = all.size() / static_cast<std::size_t>(size.depth);
    return all.subspan(one * static_cast<std::size_t>(slice), one);
}

void VolumeData3D::put(std::size_t place, float value) noexcept {
    if (format == Format::Byte) {
        bytes[place] = static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
    } else {
        halves[place] = math::HalfFloat::fromFloat(value);
    }
}

float VolumeData3D::get(std::size_t place) const noexcept {
    return format == Format::Byte ? static_cast<float>(bytes[place]) / 255.0F : math::HalfFloat::toFloat(halves[place]);
}

std::size_t VolumeData3D::getPlace(int x, int y, int z) const noexcept {
    return (static_cast<std::size_t>(z) * static_cast<std::size_t>(size.height) + static_cast<std::size_t>(y)) * static_cast<std::size_t>(size.width) + static_cast<std::size_t>(x);
}

} // namespace haylen::graphics3d
