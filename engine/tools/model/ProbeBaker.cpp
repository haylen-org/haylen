#include "model/ProbeBaker.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/math/Color.hpp"
#include "model/EncoderThreads.hpp"
#include "model/LightSampling.hpp"
#include "model/LightmapFilter.hpp"
#include "model/SampleSequence.hpp"

namespace haylen::tools::model {

ProbeBaker::ProbeBaker(const BakeScene& bakeScene, std::span<const ProbeRooms::Room> bakeRooms, const Options& bakeOptions, std::string_view file) : scene(bakeScene), rooms(bakeRooms), options(bakeOptions), probeTracer(bakeScene, bakeOptions.samples * kProbeSamples, static_cast<int>(bakeOptions.bounces)), pixelTracer(bakeScene, bakeOptions.samples, static_cast<int>(bakeOptions.bounces)) {
    using lighting3d::LightProbes3D;
    for (const ProbeRooms::Room& room : rooms) {
        const std::array<int, 3> counts = getCounts(room);
        const bool fits = std::ranges::max(counts) <= LightProbes3D::kMaxCount && counts[0] * counts[1] * counts[2] <= LightProbes3D::kMaxProbes;
        if (options.lightProbes && !fits) {
            const std::string place = room.name.empty() ? std::string("The scene") : std::format("The room \"{}\"", room.name);
            throw std::invalid_argument(std::format("{} of the glTF file \"{}\" is {:.1f} by {:.1f} by {:.1f} meters and takes {} by {} by {} light probes, but a grid holds at most {} along an axis and {} in all. Raise \"--probe-spacing\" or name smaller rooms with \"--room\".", place, file, room.size.x, room.size.y, room.size.z, counts[0], counts[1], counts[2], LightProbes3D::kMaxCount, LightProbes3D::kMaxProbes));
        }
    }
}

// A room that passes a multiple of the spacing by less than a share of it, such as by the rounding of its walls, takes no probes more for it. A size that passes the most probes by far still counts, so the sentence names what the room asks for.
std::array<int, 3> ProbeBaker::getCounts(const ProbeRooms::Room& room) const noexcept {
    std::array<int, 3> counts{};
    const std::array<float, 3> sizes{room.size.x, room.size.y, room.size.z};
    for (std::size_t axis = 0; axis < counts.size(); ++axis) {
        counts[axis] = static_cast<int>(std::min(std::ceil(sizes[axis] / options.spacing - kSpacingSlack), 1000.0F)) + 1;
        counts[axis] = std::max(counts[axis], lighting3d::LightProbes3D::kMinCount);
    }

    return counts;
}

std::size_t ProbeBaker::getWork() const noexcept {
    std::size_t work = 0;
    for (const ProbeRooms::Room& room : rooms) {
        const std::array<int, 3> counts = getCounts(room);
        const auto side = static_cast<std::size_t>(options.resolution);
        work += options.lightProbes ? static_cast<std::size_t>(counts[0] * counts[1] * counts[2]) * kProbeSamples : 0;
        work += options.reflections ? kViews.size() * side * side : 0;
    }

    return work;
}

ProbeBaker::Result ProbeBaker::bake(const std::function<void(std::size_t work)>& finished) const {
    Result result;
    std::uint32_t seed = 0;
    for (const ProbeRooms::Room& room : rooms) {
        if (options.lightProbes) {
            result.grids.push_back(bakeGrid(room, SampleSequence::mix(seed, 1), finished));
        }

        if (options.reflections) {
            result.reflections.push_back(bakeReflection(room, SampleSequence::mix(seed, 2), finished));
        }

        ++seed;
    }

    return result;
}

// The probes of one height bake together, so the caller hears of the work while a large grid bakes.
ProbeBaker::Grid ProbeBaker::bakeGrid(const ProbeRooms::Room& room, std::uint32_t seed, const std::function<void(std::size_t work)>& finished) const {
    Grid grid{.room = room, .counts = getCounts(room)};
    const auto layer = static_cast<std::size_t>(grid.counts[0] * grid.counts[2]);
    const std::size_t count = layer * static_cast<std::size_t>(grid.counts[1]);
    grid.harmonics.resize(count);
    grid.weights.resize(count);
    for (std::size_t first = 0; first < count; first += layer) {
        std::atomic<std::size_t> next = first;
        // clang-format off
        EncoderThreads::run(std::min(options.threads, static_cast<unsigned>(layer)), [&](unsigned) {
            for (std::size_t probe = next++; probe < first + layer; probe = next++) {
                const LightTracer::Around around = probeTracer.gatherAround(getPlace(grid, probe), room.rotation, SampleSequence::mix(seed, static_cast<std::uint32_t>(probe)));
                if (around.inside < LightTracer::kInside) {
                    grid.harmonics[probe] = around.harmonics;
                    grid.weights[probe] = 1.0F;
                }
            }
        });
        // clang-format on
        finished(layer * kProbeSamples);
    }

    if (std::ranges::find(grid.weights, 0.0F) == grid.weights.end()) {
        grid.weights.clear();
    }

    return grid;
}

math::Vec3 ProbeBaker::getPlace(const Grid& grid, std::size_t probe) const noexcept {
    const ProbeRooms::Room& room = grid.room;
    const math::Vec3 offset = lighting3d::LightProbeGrid3D::getProbeOffset(grid.counts, room.size, probe);
    const float inset = std::min(kInset, options.spacing * kInsetShare);
    const math::Vec3 reach = math::Vec3::max(room.size * 0.5F - math::Vec3{inset, inset, inset}, {});
    const math::Vec3 place = math::Vec3::min(math::Vec3::max(offset, -reach), reach);
    return room.center + room.rotation.rotate(place);
}

ProbeBaker::Reflection ProbeBaker::bakeReflection(const ProbeRooms::Room& room, std::uint32_t seed, const std::function<void(std::size_t work)>& finished) const {
    std::array<LightmapRegion, kViews.size()> regions;
    double sum = 0.0;
    float brightest = 0.0F;
    const auto pixels = static_cast<std::size_t>(options.resolution) * static_cast<std::size_t>(options.resolution);
    for (std::size_t face = 0; face < regions.size(); ++face) {
        regions[face] = bakeFace(room, kViews[face], SampleSequence::mix(seed, static_cast<std::uint32_t>(face)));
        for (const math::Vec3& light : regions[face].light) {
            const float strongest = std::max({light.x, light.y, light.z});
            sum += static_cast<double>(strongest);
            brightest = std::max(brightest, strongest);
        }

        finished(pixels);
    }

    // The alpha of 8 bits scales a color by up to 255, so the scale of the brightest light keeps all of it. Light past 255 times the mean, such as that of a sun in the sky, is cut there, since the steps of the darker pixels grow with the scale.
    const auto mean = static_cast<float>(sum / static_cast<double>(regions.size() * pixels));
    const float scale = brightest > 0.0F ? std::min(brightest / 255.0F, mean) : 1.0F;
    Reflection reflection{.room = room, .resolution = options.resolution, .intensity = scale};
    for (std::size_t face = 0; face < regions.size(); ++face) {
        reflection.faces[face] = encode(regions[face], scale).encodePng();
    }

    return reflection;
}

LightmapRegion ProbeBaker::bakeFace(const ProbeRooms::Room& room, const View& view, std::uint32_t seed) const {
    const int side = options.resolution;
    const std::size_t count = static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
    LightmapRegion region{.width = side, .height = side, .light = std::vector<math::Vec3>(count), .variance = std::vector<float>(count), .normals = std::vector<math::Vec3>(count), .charts = std::vector<std::uint32_t>(count), .counts = std::vector<std::uint8_t>(count)};
    const math::Vec3 eye = room.center + room.rotation.rotate(room.eye);
    const math::Vec3 forward = room.rotation.rotate(view.forward);
    const math::Vec3 up = room.rotation.rotate(view.up);
    const float step = 2.0F / static_cast<float>(side);
    const math::Vec3 across = math::Vec3::cross(forward, up) * step;
    const math::Vec3 down = up * -step;
    const math::Vec3 corner = forward - (across + down) * (static_cast<float>(side) * 0.5F);
    std::atomic<int> next = 0;
    // clang-format off
    EncoderThreads::run(std::min(options.threads, static_cast<unsigned>(side)), [&](unsigned) {
        for (int row = next++; row < side; row = next++) {
            for (int column = 0; column < side; ++column) {
                const std::size_t pixel = static_cast<std::size_t>(row) * static_cast<std::size_t>(side) + static_cast<std::size_t>(column);
                const LightTracer::Window window{.corner = corner + across * static_cast<float>(column) + down * static_cast<float>(row), .across = across, .down = down};
                const LightTracer::Gathered seen = pixelTracer.see(eye, window, SampleSequence::mix(seed, static_cast<std::uint32_t>(pixel)));
                region.light[pixel] = seen.light;
                region.variance[pixel] = seen.variance;
                region.counts[pixel] = seen.inside < LightTracer::kInside ? 1 : 0;
                describePixel(region, pixel, eye, window.corner + (across + down) * 0.5F);
            }
        }
    });
    // clang-format on

    LightmapFilter::smooth(region, options.threads);
    LightmapFilter::fill(region);
    return region;
}

void ProbeBaker::describePixel(LightmapRegion& region, std::size_t pixel, math::Vec3 eye, math::Vec3 direction) const {
    math::Vec3 tint{1.0F, 1.0F, 1.0F};
    const std::optional<BakeScene::Hit> hit = scene.trace({.origin = eye, .direction = direction.getNormalized()}, 0, tint);
    if (!hit) {
        region.normals[pixel] = math::Vec3::up();
        return;
    }

    region.normals[pixel] = hit->normal;
    region.charts[pixel] = static_cast<std::uint32_t>(scene.getSurfaces().getTriangles()[hit->triangle].slot) + 1;
}

// The alpha rounds down, so a color never passes 1.
graphics::Image ProbeBaker::encode(const LightmapRegion& region, float scale) {
    std::vector<std::uint8_t> pixels;
    pixels.reserve(region.light.size() * 4);
    for (const math::Vec3& light : region.light) {
        const math::Vec3 scaled = light / scale;
        const float strongest = std::max({scaled.x, scaled.y, scaled.z, 1.0F});
        const float alpha = std::clamp(std::floor(255.0F / strongest), 1.0F, 255.0F) / 255.0F;
        const math::Color color = math::Color::fromLinear({std::min(scaled.x * alpha, 1.0F), std::min(scaled.y * alpha, 1.0F), std::min(scaled.z * alpha, 1.0F), alpha});
        for (const float channel : {color.r, color.g, color.b, color.a}) {
            pixels.push_back(static_cast<std::uint8_t>(std::lround(channel * 255.0F)));
        }
    }

    return {region.width, region.height, std::move(pixels)};
}

} // namespace haylen::tools::model
