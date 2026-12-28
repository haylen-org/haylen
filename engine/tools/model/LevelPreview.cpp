#include "model/LevelPreview.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <utility>

#include "model/EncoderThreads.hpp"

namespace haylen::tools::model {

LevelPreview::LevelPreview(const graphics3d::MeshData3D& data, const std::vector<std::vector<std::uint32_t>>& triangles, const std::vector<SkinPoses::Pose>& poses) : mesh(data), whole(triangles) {
    const math::Sphere3D sphere = graphics3d::MeshData3D::computeBounds(mesh.positions).second;
    radius = std::max(sphere.radius, std::numeric_limits<float>::min());
    shapes.push_back({mesh.positions, mesh.normals, sphere.center});
    for (const SkinPoses::Pose& pose : poses) {
        shapes.push_back({pose.positions, pose.normals, graphics3d::MeshData3D::computeBounds(pose.positions).second.center});
    }
}

bool LevelPreview::hides(const std::vector<std::vector<std::uint32_t>>& level, float pixels) {
    const int side = std::max(static_cast<int>(std::ceil(pixels)), 1);
    if (side > kMostPixels) {
        return false;
    }

    const std::array<View, 6> views = makeViews();
    std::vector<Image>& drawn = images[side];
    drawn.resize(shapes.size() * views.size());
    std::atomic<bool> shows = false;
    // clang-format off
    EncoderThreads::runEach(EncoderThreads::getCount(), static_cast<int>(drawn.size()), [&](int index) {
        if (shows) {
            return;
        }

        const auto place = static_cast<std::size_t>(index);
        const Shape& shape = shapes[place / views.size()];
        const View& view = views[place % views.size()];
        if (drawn[place].cover.empty()) {
            drawn[place] = draw(whole, shape, view, side);
        }

        if (!looksAlike(drawn[place], draw(level, shape, view, side))) {
            shows = true;
        }
    });
    // clang-format on
    return !shows;
}

bool LevelPreview::looksAlike(const Image& before, const Image& after) {
    float covered = 0.0F;
    float changed = 0.0F;
    for (std::size_t pixel = 0; pixel < before.cover.size(); ++pixel) {
        const float cover = std::max(before.cover[pixel], after.cover[pixel]);
        const math::Vec3 color = before.colors[pixel] - after.colors[pixel];
        const math::Vec3 light = before.lights[pixel] - after.lights[pixel];
        const float change = std::max({std::abs(color.x), std::abs(color.y), std::abs(color.z), std::abs(light.x), std::abs(light.y), std::abs(light.z), std::abs(before.cover[pixel] - after.cover[pixel])});
        covered += cover;
        changed += change > kVisibleChange ? cover : 0.0F;
    }

    return changed <= covered * kChangedShare;
}

// Four sides at the height of a person, one from high above and one from below.
std::array<LevelPreview::View, 6> LevelPreview::makeViews() {
    constexpr std::array<std::pair<float, float>, 6> kAngles{{{0.0F, 0.2F}, {1.7F, 0.35F}, {3.1F, 0.15F}, {4.6F, 0.3F}, {0.8F, 1.1F}, {2.4F, -0.5F}}};
    std::array<View, 6> views{};
    for (std::size_t index = 0; index < views.size(); ++index) {
        const auto [around, above] = kAngles[index];
        const math::Vec3 forward{-std::sin(around) * std::cos(above), -std::sin(above), -std::cos(around) * std::cos(above)};
        const math::Vec3 right{std::cos(around), 0.0F, -std::sin(around)};
        views[index] = {right, math::Vec3::cross(right, forward), forward};
    }

    return views;
}

LevelPreview::Image LevelPreview::draw(const std::vector<std::vector<std::uint32_t>>& parts, const Shape& shape, const View& view, int side) const {
    const int samples = side * kSamples;
    const std::size_t count = static_cast<std::size_t>(samples) * static_cast<std::size_t>(samples);
    std::vector<float> depths(count, std::numeric_limits<float>::infinity());
    std::vector<Shade> shades(count);
    for (std::size_t part = 0; part < parts.size(); ++part) {
        const std::vector<std::uint32_t>& corners = parts[part];
        for (std::size_t corner = 0; corner + 2 < corners.size(); corner += 3) {
            drawTriangle(shape, {corners[corner], corners[corner + 1], corners[corner + 2]}, getTint(part), view, samples, depths, shades);
        }
    }

    // The eye sees steps of light by their share of it, which the root of a light comes close to.
    constexpr float kShare = 1.0F / static_cast<float>(kSamples * kSamples);
    const std::size_t pixels = static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
    Image image{.colors = std::vector<math::Vec3>(pixels), .lights = std::vector<math::Vec3>(pixels), .cover = std::vector<float>(pixels, 0.0F)};
    std::size_t sample = 0;
    for (int row = 0; row < samples; ++row) {
        const std::size_t first = static_cast<std::size_t>(row / kSamples) * static_cast<std::size_t>(side);
        for (int column = 0; column < samples; ++column, ++sample) {
            if (depths[sample] != std::numeric_limits<float>::infinity()) {
                const std::size_t pixel = first + static_cast<std::size_t>(column / kSamples);
                image.colors[pixel] += shades[sample].color * kShare;
                image.lights[pixel] += shades[sample].lights * kShare;
                image.cover[pixel] += kShare;
            }
        }
    }

    const auto see = [](math::Vec3& pixel) { pixel = {std::sqrt(pixel.x), std::sqrt(pixel.y), std::sqrt(pixel.z)}; };
    std::ranges::for_each(image.colors, see);
    std::ranges::for_each(image.lights, see);
    return image;
}

void LevelPreview::drawTriangle(const Shape& shape, const std::array<std::uint32_t, 3>& corners, math::Vec3 tint, const View& view, int samples, std::vector<float>& depths, std::vector<Shade>& shades) const {
    const auto scale = static_cast<float>(samples);
    std::array<math::Vec3, 3> places{};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const math::Vec3 offset = (shape.positions[corners[corner]] - shape.center) / radius;
        places[corner] = {(math::Vec3::dot(offset, view[0]) * 0.5F + 0.5F) * scale, (math::Vec3::dot(offset, view[1]) * 0.5F + 0.5F) * scale, math::Vec3::dot(offset, view[2])};
    }

    const float area = (places[1].x - places[0].x) * (places[2].y - places[0].y) - (places[2].x - places[0].x) * (places[1].y - places[0].y);
    if (std::abs(area) <= std::numeric_limits<float>::min()) {
        return;
    }

    // The lights stand over the eye, beside it and under it, and both sides of a triangle show the light that falls on the side toward the eye.
    const std::array<math::Vec3, 3> lights{(view[1] * 0.7F - view[2] * 0.6F + view[0] * 0.4F).getNormalized(), (view[1] * 0.2F - view[2] * 0.5F - view[0] * 0.8F).getNormalized(), (view[1] * -0.7F - view[2] * 0.5F + view[0] * 0.3F).getNormalized()};
    const math::Vec3 face = math::Vec3::cross(shape.positions[corners[1]] - shape.positions[corners[0]], shape.positions[corners[2]] - shape.positions[corners[0]]);
    std::array<Shade, 3> ends{};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const std::uint32_t vertex = corners[corner];
        const math::Vec3 normal = shape.normals.empty() ? face : shape.normals[vertex];
        const float length = normal.getLength() * (math::Vec3::dot(normal, view[2]) > 0.0F ? -1.0F : 1.0F);
        const auto shine = [&normal, length](math::Vec3 light) { return 0.3F + 0.7F * (length != 0.0F ? std::max(math::Vec3::dot(normal, light) / length, 0.0F) : 0.0F); };
        const math::Vec3 color = mesh.colors.empty() ? tint : tint * math::Vec3{mesh.colors[vertex].r, mesh.colors[vertex].g, mesh.colors[vertex].b};
        ends[corner] = {.color = color, .lights = math::Vec3{shine(lights[0]), shine(lights[1]), shine(lights[2])} * std::max({color.x, color.y, color.z})};
    }

    const auto [left, rightmost] = std::minmax({places[0].x, places[1].x, places[2].x});
    const auto [low, high] = std::minmax({places[0].y, places[1].y, places[2].y});
    for (int row = std::max(static_cast<int>(low), 0); row < std::min(static_cast<int>(high) + 1, samples); ++row) {
        for (int column = std::max(static_cast<int>(left), 0); column < std::min(static_cast<int>(rightmost) + 1, samples); ++column) {
            const float x = static_cast<float>(column) + 0.5F;
            const float y = static_cast<float>(row) + 0.5F;
            const float second = ((x - places[0].x) * (places[2].y - places[0].y) - (places[2].x - places[0].x) * (y - places[0].y)) / area;
            const float third = ((places[1].x - places[0].x) * (y - places[0].y) - (x - places[0].x) * (places[1].y - places[0].y)) / area;
            const float first = 1.0F - second - third;
            if (first < 0.0F || second < 0.0F || third < 0.0F) {
                continue;
            }

            const std::size_t sample = static_cast<std::size_t>(row) * static_cast<std::size_t>(samples) + static_cast<std::size_t>(column);
            const float depth = places[0].z * first + places[1].z * second + places[2].z * third;
            if (depth < depths[sample]) {
                depths[sample] = depth;
                shades[sample] = {.color = ends[0].color * first + ends[1].color * second + ends[2].color * third, .lights = ends[0].lights * first + ends[1].lights * second + ends[2].lights * third};
            }
        }
    }
}

math::Vec3 LevelPreview::getTint(std::size_t part) noexcept {
    constexpr std::array<math::Vec3, 5> kTints{{{1.0F, 1.0F, 1.0F}, {1.0F, 0.55F, 0.45F}, {0.45F, 0.65F, 1.0F}, {0.6F, 1.0F, 0.5F}, {1.0F, 0.9F, 0.4F}}};
    return kTints[part % kTints.size()];
}

} // namespace haylen::tools::model
