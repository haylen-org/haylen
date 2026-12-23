#include "model/ImpostorRasterizer.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::tools::model {

ImpostorRasterizer::ImpostorRasterizer(const ModelSurfaces& shown, std::size_t viewSize, float sphereRadius) : model(shown), size(viewSize), radius(sphereRadius), samples(viewSize * viewSize * kSamples * kSamples) {
    for (std::size_t side = size; levels.empty() || levels.back().size() > 1; side = (side + 1) / 2) {
        levels.emplace_back(side * side);
    }
}

std::span<const ImpostorRasterizer::Pixel> ImpostorRasterizer::draw(const graphics3d::ImpostorViews3D::Frame& frame) {
    std::ranges::fill(samples, Sample{});
    for (std::size_t index = 0; index < model.getTriangles().size(); ++index) {
        drawTriangle(frame, index);
    }

    resolve(frame);
    fill(frame);
    return levels.front();
}

ImpostorRasterizer::Corner ImpostorRasterizer::project(const graphics3d::ImpostorViews3D::Frame& frame, math::Vec3 position) const noexcept {
    const math::Vec3 place = (position - model.getBox().getCenter()) / radius;
    const auto side = static_cast<double>(size * kSamples);
    return {.x = (0.5 + 0.5 * math::Vec3::dot(place, frame.right)) * side, .y = (0.5 - 0.5 * math::Vec3::dot(place, frame.up)) * side, .height = math::Vec3::dot(place, frame.toward)};
}

void ImpostorRasterizer::drawTriangle(const graphics3d::ImpostorViews3D::Frame& frame, std::size_t index) {
    const ModelSurfaces::Triangle& triangle = model.getTriangles()[index];
    std::array<Corner, 3> corners;
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        corners[corner] = project(frame, model.getPositions()[triangle.vertices[corner]]);
    }

    // The rows run down the view, so a triangle that shows its front runs clockwise in them and has an area below 0.
    const auto& [first, second, third] = corners;
    const double area = (second.x - first.x) * (third.y - first.y) - (third.x - first.x) * (second.y - first.y);
    const bool front = area < 0.0;
    if (std::abs(area) < 1.0e-9 || (!front && !model.isDoubleSided(triangle))) {
        return;
    }

    const std::size_t side = size * kSamples;
    const auto clampSample = [side](double place) { return static_cast<std::size_t>(std::clamp(place, 0.0, static_cast<double>(side))); };
    const std::size_t left = clampSample(std::floor(std::min({first.x, second.x, third.x})));
    const std::size_t right = clampSample(std::ceil(std::max({first.x, second.x, third.x})));
    const std::size_t top = clampSample(std::floor(std::min({first.y, second.y, third.y})));
    const std::size_t bottom = clampSample(std::ceil(std::max({first.y, second.y, third.y})));
    for (std::size_t row = top; row < bottom; ++row) {
        const double y = static_cast<double>(row) + 0.5;
        for (std::size_t column = left; column < right; ++column) {
            const double x = static_cast<double>(column) + 0.5;
            const double secondShare = ((x - first.x) * (third.y - first.y) - (third.x - first.x) * (y - first.y)) / area;
            const double thirdShare = ((second.x - first.x) * (y - first.y) - (x - first.x) * (second.y - first.y)) / area;
            const double firstShare = 1.0 - secondShare - thirdShare;
            if (firstShare < 0.0 || secondShare < 0.0 || thirdShare < 0.0) {
                continue;
            }

            const math::Vec3 shares{static_cast<float>(firstShare), static_cast<float>(secondShare), static_cast<float>(thirdShare)};
            const float height = first.height * shares.x + second.height * shares.y + third.height * shares.z;
            Sample& sample = samples[row * side + column];
            const ModelSurfaces::Point point{.triangle = index, .shares = shares, .front = front, .samples = static_cast<float>(std::abs(area) * 0.5)};
            if (height > sample.height && model.covers(point, kThresholds[row % kSamples * kSamples + column % kSamples])) {
                sample = {.height = height, .point = point};
            }
        }
    }
}

void ImpostorRasterizer::resolve(const graphics3d::ImpostorViews3D::Frame& frame) {
    const std::size_t side = size * kSamples;
    for (std::size_t row = 0; row < size; ++row) {
        for (std::size_t column = 0; column < size; ++column) {
            Pixel sum{.look = {.surface = {}}};
            float covered = 0.0F;
            for (std::size_t index = 0; index < kSamples * kSamples; ++index) {
                const Sample& sample = samples[(row * kSamples + index / kSamples) * side + column * kSamples + index % kSamples];
                if (sample.height > kEmpty) {
                    add(sum, {.height = sample.height, .look = model.getLook(sample.point)});
                    covered += 1.0F;
                }
            }

            Pixel pixel = average(sum, covered, frame);
            pixel.coverage = covered / static_cast<float>(kSamples * kSamples);
            levels.front()[row * size + column] = pixel;
        }
    }
}

void ImpostorRasterizer::fill(const graphics3d::ImpostorViews3D::Frame& frame) {
    std::size_t side = size;
    std::vector<std::size_t> sides{side};
    for (std::size_t level = 1; level < levels.size(); ++level) {
        const std::size_t half = (side + 1) / 2;
        for (std::size_t place = 0; place < half * half; ++place) {
            const std::size_t column = place % half * 2;
            const std::size_t row = place / half * 2;
            Pixel sum{.look = {.surface = {}}};
            float covered = 0.0F;
            for (std::size_t below = row; below < std::min(row + 2, side); ++below) {
                for (std::size_t across = column; across < std::min(column + 2, side); ++across) {
                    const Pixel& source = levels[level - 1][below * side + across];
                    if (source.coverage > 0.0F) {
                        add(sum, source);
                        covered += 1.0F;
                    }
                }
            }

            Pixel pixel = average(sum, covered, frame);
            pixel.coverage = covered > 0.0F ? 1.0F : 0.0F;
            levels[level][place] = pixel;
        }

        side = half;
        sides.push_back(side);
    }

    for (std::size_t level = levels.size() - 1; level > 0; --level) {
        const std::size_t finer = sides[level - 1];
        for (std::size_t place = 0; place < finer * finer; ++place) {
            Pixel& pixel = levels[level - 1][place];
            if (pixel.coverage <= 0.0F) {
                pixel = levels[level][place / finer / 2 * sides[level] + place % finer / 2];
                pixel.coverage = 0.0F;
            }
        }
    }
}

void ImpostorRasterizer::add(Pixel& sum, const Pixel& pixel) noexcept {
    sum.height += pixel.height;
    sum.look.color += pixel.look.color;
    sum.look.emission += pixel.look.emission;
    sum.look.normal += pixel.look.normal;
    sum.look.surface += pixel.look.surface;
}

ImpostorRasterizer::Pixel ImpostorRasterizer::average(const Pixel& sum, float count, const graphics3d::ImpostorViews3D::Frame& frame) noexcept {
    if (count == 0.0F) {
        return {.look = {.normal = frame.toward}};
    }

    const math::Vec3 normal = sum.look.normal.getLength() > 1.0e-4F ? sum.look.normal.getNormalized() : frame.toward;
    return {.height = sum.height / count, .look = {.color = sum.look.color / count, .emission = sum.look.emission / count, .normal = normal, .surface = sum.look.surface / count}};
}

} // namespace haylen::tools::model
