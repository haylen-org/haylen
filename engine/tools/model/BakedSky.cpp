#include "model/BakedSky.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Math.hpp"
#include "model/LightSampling.hpp"

namespace haylen::tools::model {

BakedSky::BakedSky(math::Vec3 color) noexcept : tint(color), power(LightSampling::getLuminance(color) * 4.0F * math::Math::kPi) {}

BakedSky::BakedSky(Image panorama, math::Vec3 intensity) : image(std::move(panorama)), tint(intensity) {
    while (image.width > kMaxColumns) {
        image = halve(image);
    }

    prepare();
}

BakedSky::BakedSky(const std::array<Image, 6>& faces, const math::Quat& rotation, math::Vec3 intensity) : image{.width = kFaceColumns, .height = kFaceColumns / 2}, tint(intensity) {
    std::array<Image, 6> sides = faces;
    for (Image& side : sides) {
        while (side.width > kFaceColumns / 2) {
            side = halve(side);
        }
    }

    const math::Quat turn = rotation.getNormalized().getInverse();
    image.light.reserve(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height));
    for (int row = 0; row < image.height; ++row) {
        for (int column = 0; column < image.width; ++column) {
            const math::Vec2 place{(static_cast<float>(column) + 0.5F) / static_cast<float>(image.width), (static_cast<float>(row) + 0.5F) / static_cast<float>(image.height)};
            image.light.push_back(readFaces(sides, turn.rotate(getDirection(place))));
        }
    }

    prepare();
}

BakedSky::Image BakedSky::halve(const Image& source) {
    Image half{.width = source.width / 2, .height = std::max(source.height / 2, 1)};
    half.light.reserve(static_cast<std::size_t>(half.width) * static_cast<std::size_t>(half.height));
    for (int row = 0; row < half.height; ++row) {
        const std::size_t upper = static_cast<std::size_t>(row) * 2 * static_cast<std::size_t>(source.width);
        const std::size_t lower = row * 2 + 1 < source.height ? upper + static_cast<std::size_t>(source.width) : upper;
        for (int column = 0; column < half.width; ++column) {
            const auto left = static_cast<std::size_t>(column) * 2;
            half.light.push_back((source.light[upper + left] + source.light[upper + left + 1] + source.light[lower + left] + source.light[lower + left + 1]) * 0.25F);
        }
    }

    return half;
}

// Every pixel draws as often as its luminance times the part of the sphere that it covers, so the density for each steradian is the luminance over that of the whole sky.
void BakedSky::prepare() {
    const auto width = static_cast<std::size_t>(image.width);
    pixelSums.resize(image.light.size());
    rowSums.resize(static_cast<std::size_t>(image.height));
    double whole = 0.0;
    std::vector<double> rows(rowSums.size());
    for (std::size_t row = 0; row < rows.size(); ++row) {
        double sum = 0.0;
        for (std::size_t column = 0; column < width; ++column) {
            math::Vec3& light = image.light[row * width + column];
            light = light * tint;
            sum += LightSampling::getLuminance(light);
            pixelSums[row * width + column] = static_cast<float>(sum);
        }

        for (std::size_t column = 0; column < width && sum > 0.0; ++column) {
            pixelSums[row * width + column] = static_cast<float>(pixelSums[row * width + column] / sum);
        }

        const auto line = static_cast<int>(row);
        whole += sum * static_cast<double>(getEdge(line) - getEdge(line + 1)) * static_cast<double>(math::Math::kTau) / static_cast<double>(width);
        rows[row] = whole;
    }

    power = static_cast<float>(whole);
    for (std::size_t row = 0; row < rows.size() && whole > 0.0; ++row) {
        rowSums[row] = static_cast<float>(rows[row] / whole);
    }
}

math::Vec3 BakedSky::getLight(math::Vec3 direction) const noexcept {
    return image.light.empty() ? tint : image.light[getPixel(getPlace(direction))];
}

float BakedSky::getDensity(math::Vec3 direction) const noexcept {
    return isBlack() ? 0.0F : LightSampling::getLuminance(getLight(direction)) / power;
}

BakedSky::Sample BakedSky::draw(math::Vec2 numbers) const noexcept {
    if (image.light.empty()) {
        return {.direction = LightSampling::spread(numbers), .light = tint, .density = 1.0F / (4.0F * math::Math::kPi)};
    }

    const auto width = static_cast<std::size_t>(image.width);
    const auto [row, down] = find(rowSums, numbers.y);
    const auto [column, across] = find(std::span(pixelSums).subspan(row * width, width), numbers.x);
    const auto line = static_cast<int>(row);
    const float height = std::lerp(getEdge(line), getEdge(line + 1), down);
    const float radius = std::sqrt(std::max(0.0F, 1.0F - height * height));
    const float turn = ((static_cast<float>(column) + across) / static_cast<float>(image.width) - 0.5F) * math::Math::kTau;
    const math::Vec3 light = image.light[row * width + column];
    return {.direction = {radius * math::Math::sin(turn), height, -radius * math::Math::cos(turn)}, .light = light, .density = LightSampling::getLuminance(light) / power};
}

std::pair<std::size_t, float> BakedSky::find(std::span<const float> sums, float number) noexcept {
    const auto found = std::ranges::upper_bound(sums, number);
    const auto place = std::min(static_cast<std::size_t>(found - sums.begin()), sums.size() - 1);
    const float before = place > 0 ? sums[place - 1] : 0.0F;
    const float part = sums[place] - before;
    return {place, part > 0.0F ? std::clamp((number - before) / part, 0.0F, 1.0F) : 0.5F};
}

float BakedSky::getEdge(int row) const noexcept {
    return math::Math::cos(math::Math::kPi * static_cast<float>(row) / static_cast<float>(image.height));
}

math::Vec3 BakedSky::getDirection(math::Vec2 place) noexcept {
    const float turn = (place.x - 0.5F) * math::Math::kTau;
    const float tilt = place.y * math::Math::kPi;
    const float radius = math::Math::sin(tilt);
    return {radius * math::Math::sin(turn), math::Math::cos(tilt), -radius * math::Math::cos(turn)};
}

math::Vec2 BakedSky::getPlace(math::Vec3 direction) noexcept {
    return {math::Math::atan2(direction.x, -direction.z) / math::Math::kTau + 0.5F, math::Math::acos(std::clamp(direction.y, -1.0F, 1.0F)) / math::Math::kPi};
}

std::size_t BakedSky::getPixel(math::Vec2 place) const noexcept {
    const int column = std::clamp(static_cast<int>(place.x * static_cast<float>(image.width)), 0, image.width - 1);
    const int row = std::clamp(static_cast<int>(place.y * static_cast<float>(image.height)), 0, image.height - 1);
    return static_cast<std::size_t>(row) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(column);
}

// Each face lies across the axis that it is named after, its columns and rows along the two others, as the cubes of the engine read them.
math::Vec3 BakedSky::readFaces(const std::array<Image, 6>& faces, math::Vec3 direction) noexcept {
    const math::Vec3 length{std::abs(direction.x), std::abs(direction.y), std::abs(direction.z)};
    std::size_t face = 0;
    math::Vec2 place{};
    if (length.x >= length.y && length.x >= length.z) {
        face = direction.x > 0.0F ? 0 : 1;
        place = {(direction.x > 0.0F ? direction.z : -direction.z) / length.x, -direction.y / length.x};
    } else if (length.y >= length.z) {
        face = direction.y > 0.0F ? 2 : 3;
        place = {-direction.x / length.y, (direction.y > 0.0F ? direction.z : -direction.z) / length.y};
    } else {
        face = direction.z > 0.0F ? 4 : 5;
        place = {(direction.z > 0.0F ? -direction.x : direction.x) / length.z, -direction.y / length.z};
    }

    const Image& image = faces[face];
    const int column = std::clamp(static_cast<int>((place.x * 0.5F + 0.5F) * static_cast<float>(image.width)), 0, image.width - 1);
    const int row = std::clamp(static_cast<int>((place.y * 0.5F + 0.5F) * static_cast<float>(image.height)), 0, image.height - 1);
    return image.light[static_cast<std::size_t>(row) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(column)];
}

} // namespace haylen::tools::model
