#include "haylen/3d/particles/VectorField3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::particles3d {

VectorField3D::VectorField3D(const Options& value, std::vector<math::Vec3> samples) : options(check(value)), values(std::move(samples)) {
    if (values.size() != getCount(options)) {
        throw std::invalid_argument(std::format("A vector field of {} by {} by {} samples takes {} vectors and got {}.", options.width, options.height, options.depth, getCount(options), values.size()));
    }

    for (const math::Vec3& vector : values) {
        if (!vector.isFinite()) {
            throw std::invalid_argument("The vectors of a vector field must be finite.");
        }

        longest = std::max(longest, vector.getLength());
    }
}

VectorField3D::VectorField3D(const Options& value, const std::function<math::Vec3(math::Vec3)>& sample) : VectorField3D(value, fill(check(value), sample)) {}

VectorField3D::Options VectorField3D::check(const Options& value) {
    for (const int side : {value.width, value.height, value.depth}) {
        if (side < kMinSide || side > kMaxSide) {
            throw std::invalid_argument(std::format("The sides of a vector field hold from {} to {} samples.", kMinSide, kMaxSide));
        }
    }

    if (getCount(value) > kMaxSamples) {
        throw std::invalid_argument(std::format("A vector field holds at most {} samples.", kMaxSamples));
    }

    const math::Vec3 size = value.area.getSize();
    if (!value.area.min.isFinite() || !value.area.max.isFinite() || size.x <= 0.0F || size.y <= 0.0F || size.z <= 0.0F) {
        throw std::invalid_argument("The area of a vector field must be a finite box with a width, a height and a depth above 0.");
    }

    return value;
}

std::vector<math::Vec3> VectorField3D::fill(const Options& value, const std::function<math::Vec3(math::Vec3)>& sample) {
    const math::Vec3 size = value.area.getSize();
    const math::Vec3 step{size.x / static_cast<float>(value.width - 1), size.y / static_cast<float>(value.height - 1), size.z / static_cast<float>(value.depth - 1)};
    std::vector<math::Vec3> samples;
    samples.reserve(getCount(value));
    for (int z = 0; z < value.depth; ++z) {
        for (int y = 0; y < value.height; ++y) {
            for (int x = 0; x < value.width; ++x) {
                samples.push_back(sample(value.area.min + math::Vec3{static_cast<float>(x) * step.x, static_cast<float>(y) * step.y, static_cast<float>(z) * step.z}));
            }
        }
    }

    return samples;
}

std::size_t VectorField3D::getCount(const Options& value) noexcept {
    return static_cast<std::size_t>(value.width) * static_cast<std::size_t>(value.height) * static_cast<std::size_t>(value.depth);
}

std::optional<math::Vec3> VectorField3D::getValue(math::Vec3 point) const noexcept {
    if (!options.area.contains(point)) {
        return std::nullopt;
    }

    const math::Vec3 size = options.area.getSize();
    const math::Vec3 inside = point - options.area.min;
    const math::Vec3 place{inside.x / size.x * static_cast<float>(options.width - 1), inside.y / size.y * static_cast<float>(options.height - 1), inside.z / size.z * static_cast<float>(options.depth - 1)};
    const int column = std::min(static_cast<int>(place.x), options.width - 2);
    const int row = std::min(static_cast<int>(place.y), options.height - 2);
    const int layer = std::min(static_cast<int>(place.z), options.depth - 2);

    // clang-format off
    const auto blendRow = [&](int up, int deep) {
        const std::size_t first = (static_cast<std::size_t>(layer + deep) * static_cast<std::size_t>(options.height) + static_cast<std::size_t>(row + up)) * static_cast<std::size_t>(options.width) + static_cast<std::size_t>(column);
        return math::Vec3::lerp(values[first], values[first + 1], place.x - static_cast<float>(column));
    };
    const auto blendLayer = [&](int deep) {
        return math::Vec3::lerp(blendRow(0, deep), blendRow(1, deep), place.y - static_cast<float>(row));
    };
    // clang-format on
    return math::Vec3::lerp(blendLayer(0), blendLayer(1), place.z - static_cast<float>(layer));
}

} // namespace haylen::particles3d
