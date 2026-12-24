#include "3d/particles/ClothSolver3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <optional>
#include <span>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::particles3d {

math::Vec3 ClothSolver3D::getPosed(const ClothSettings3D& settings, std::size_t index) const noexcept {
    return settings.position + settings.rotation.rotate(shape.getPoints()[index].place);
}

void ClothSolver3D::restart(const ClothSettings3D& settings) {
    points.assign(shape.getPoints().size(), Point{});
    moved.resize(points.size());
    for (std::size_t index = 0; index < points.size(); ++index) {
        points[index].place = getPosed(settings, index);
        points[index].before = points[index].place;
        points[index].held = shape.getPoints()[index].pinned;
    }
}

ClothSolver3D::Cell ClothSolver3D::getCell(math::Vec3 place, float size) noexcept {
    const auto number = [size](float value) { return static_cast<std::int32_t>(std::clamp(std::floor(value / size), -kFarthestCell, kFarthestCell)); };
    return {number(place.x), number(place.y), number(place.z)};
}

// Cells far apart share a bucket now and then, so whoever reads several of them reads each bucket once.
std::uint32_t ClothSolver3D::getBucket(const Cell& cell) const noexcept {
    const std::uint32_t mixed = static_cast<std::uint32_t>(cell[0]) * 73856093U + static_cast<std::uint32_t>(cell[1]) * 19349663U + static_cast<std::uint32_t>(cell[2]) * 83492791U;
    return (mixed ^ (mixed >> 15U)) & static_cast<std::uint32_t>(starts.size() - 2);
}

// The points stand in their buckets in the order of their numbers, so every machine finds the same ones first.
void ClothSolver3D::findNear(const ClothSettings3D& settings, core::JobSystem& jobs) {
    if (settings.selfDistance <= 0.0F) {
        return;
    }

    buckets.resize(points.size());
    order.resize(points.size());
    neighbors.resize(points.size() * kMaxNear);
    neighborCounts.resize(points.size());
    starts.assign(std::bit_ceil(points.size()) + 1, 0);
    // clang-format off
    jobs.parallelFor(0, points.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            buckets[index] = getBucket(getCell(points[index].place, settings.selfDistance * kNearReach * kCellReach));
        }
    });
    // clang-format on
    for (const std::uint32_t bucket : buckets) {
        ++starts[bucket];
    }

    std::partial_sum(starts.begin(), starts.end(), starts.begin());
    for (std::size_t index = points.size(); index-- > 0;) {
        order[--starts[buckets[index]]] = {.place = points[index].place, .point = static_cast<std::uint32_t>(index)};
    }

    // clang-format off
    jobs.parallelFor(0, points.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            listNear(settings, index);
        }
    });
    // clang-format on
    meets = std::ranges::any_of(neighborCounts, [](std::uint32_t count) { return count > 0; });
}

void ClothSolver3D::listNear(const ClothSettings3D& settings, std::size_t index) {
    const float reach = settings.selfDistance * kNearReach;
    const float size = reach * kCellReach;
    const float apart = settings.selfDistance * kRestReach;
    const math::Vec3 place = points[index].place;
    const math::Vec3 rest = shape.getPoints()[index].place;
    const Cell first = getCell(place - math::Vec3{reach, reach, reach}, size);
    std::array<std::uint32_t, 8> seen{};
    std::uint32_t count = 0;
    for (std::int32_t cell = 0; cell < 8; ++cell) {
        const std::uint32_t bucket = getBucket({first[0] + (cell & 1), first[1] + ((cell >> 1) & 1), first[2] + (cell >> 2)});
        const std::span<const std::uint32_t> before = std::span(seen).first(static_cast<std::size_t>(cell));
        const bool again = std::ranges::find(before, bucket) != before.end();
        seen[static_cast<std::size_t>(cell)] = bucket;
        if (again) {
            continue;
        }

        for (std::uint32_t slot = starts[bucket]; slot < starts[bucket + 1] && count < kMaxNear; ++slot) {
            const Sorted& other = order[slot];
            const bool close = (other.place - place).getLengthSquared() < reach * reach;
            const bool distant = (shape.getPoints()[other.point].place - rest).getLengthSquared() >= apart * apart;
            neighbors[index * kMaxNear + count] = other.point;
            count += static_cast<std::uint32_t>(close && distant);
        }
    }

    neighborCounts[index] = count;
}

void ClothSolver3D::move(core::JobSystem& jobs) {
    // clang-format off
    jobs.parallelFor(0, points.size(), kGrain, [this](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            points[index].place = moved[index];
        }
    });
    // clang-format on
}

void ClothSolver3D::step(const ClothSettings3D& settings, core::JobSystem& jobs) {
    // clang-format off
    jobs.parallelFor(0, points.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            predict(settings, index);
        }
    });
    for (int pass = 0; pass < settings.passes; ++pass) {
        jobs.parallelFor(0, points.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
            for (std::size_t index = begin; index < end; ++index) {
                moved[index] = solve(settings, index);
            }
        });
        move(jobs);
    }

    if (settings.selfDistance > 0.0F && meets) {
        jobs.parallelFor(0, points.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
            for (std::size_t index = begin; index < end; ++index) {
                moved[index] = separate(settings, index);
            }
        });
        move(jobs);
    }

    jobs.parallelFor(0, points.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (Point& point : std::span(points).subspan(begin, end - begin)) {
            settle(settings, point);
        }
    });
    // clang-format on
}

// The wind at a place, whose gusts are three waves that travel with it: one that sways to each side of it, one across it and one that makes it stronger and weaker.
math::Vec3 ClothSolver3D::getWind(const ClothSettings3D& settings, math::Vec3 place) noexcept {
    const float phase = math::Vec3::dot(place, settings.gustAlong) - settings.gustPhase;
    return settings.wind * (1.0F + settings.gusts * math::Math::sin(phase * kAlongWave)) + settings.gustSide * math::Math::sin(phase * kSideWave) + settings.gustUp * math::Math::sin(phase * kUpWave);
}

void ClothSolver3D::predict(const ClothSettings3D& settings, std::size_t index) {
    Point& point = points[index];
    point.before = point.place;
    point.held = shape.getPoints()[index].pinned && settings.held;
    if (point.held) {
        point.place = getPosed(settings, index);
        return;
    }

    // The air pushes a cloth along its normal, and never past the speed of the air.
    const float into = math::Vec3::dot(getWind(settings, point.place) - point.speed, point.normal);
    point.speed += point.normal * (into * std::min(settings.drag * std::abs(into) * settings.seconds, 1.0F));
    point.speed += settings.gravity * settings.seconds;
    point.speed *= 1.0F - settings.damping;
    const float speed = point.speed.getLength();
    if (speed > settings.maxSpeed) {
        point.speed *= settings.maxSpeed / speed;
    }

    point.place += point.speed * settings.seconds;
}

// Where the links of a point move it. The sides and the folds each move it by their mean, and the tethers then keep it within the length of the cloth.
math::Vec3 ClothSolver3D::solve(const ClothSettings3D& settings, std::size_t index) const noexcept {
    const Point& point = points[index];
    if (point.held) {
        return point.place;
    }

    math::Vec3 sides{};
    math::Vec3 folds{};
    float sideCount = 0.0F;
    float foldCount = 0.0F;
    const std::span<const ClothShape3D::Link> links = shape.getLinks().get(index);
    for (const ClothShape3D::Link& link : links) {
        if (link.hold == ClothShape3D::Hold::Tether) {
            continue;
        }

        const Point& other = points[link.point];
        const math::Vec3 offset = other.place - point.place;
        const float length = offset.getLength();
        const float share = length > kSamePlace ? (1.0F - link.length / length) * (other.held ? 1.0F : 0.5F) : 0.0F;
        if (link.hold == ClothShape3D::Hold::Side) {
            sides += offset * share;
            sideCount += 1.0F;
        } else {
            folds += offset * share;
            foldCount += 1.0F;
        }
    }

    math::Vec3 place = point.place + sides * (settings.stiffness * kRelaxation / std::max(sideCount, 1.0F)) + folds * (settings.foldStiffness / std::max(foldCount, 1.0F));
    for (const ClothShape3D::Link& link : links) {
        const Point& other = points[link.point];
        if (link.hold == ClothShape3D::Hold::Tether && other.held) {
            const math::Vec3 offset = place - other.place;
            const float length = offset.getLength();
            if (length > link.length) {
                place = other.place + offset * (link.length / length);
            }
        }
    }

    return place;
}

// Moves a point by the mean of what the points that came too close ask for, each of them half of the way, or the whole of it from one that a pin holds.
math::Vec3 ClothSolver3D::separate(const ClothSettings3D& settings, std::size_t index) const noexcept {
    const Point& point = points[index];
    if (point.held) {
        return point.place;
    }

    math::Vec3 sum{};
    float count = 0.0F;
    for (const std::uint32_t number : std::span(neighbors).subspan(index * kMaxNear, neighborCounts[index])) {
        const Point& other = points[number];
        const math::Vec3 offset = point.place - other.place;
        const float length = std::max(offset.getLength(), kSamePlace);
        sum += offset * (std::max(settings.selfDistance / length - 1.0F, 0.0F) * (other.held ? 1.0F : 0.5F));
        count += length < settings.selfDistance ? 1.0F : 0.0F;
    }

    return point.place + sum / std::max(count, 1.0F);
}

// Keeps a point out of what it touches and takes its speed from the way it went.
void ClothSolver3D::settle(const ClothSettings3D& settings, Point& point) {
    if (!point.held) {
        for (const Cloth3D::Obstacle& obstacle : settings.obstacles) {
            const math::Vec3 along = obstacle.tip.value_or(obstacle.position) - obstacle.position;
            const float squared = along.getLengthSquared();
            const float share = squared > 0.0F ? std::clamp(math::Vec3::dot(point.place - obstacle.position, along) / squared, 0.0F, 1.0F) : 0.0F;
            const math::Vec3 offset = point.place - (obstacle.position + along * share);
            const float distance = offset.getLength();
            const float depth = obstacle.radius + settings.thickness - distance;
            if (depth > 0.0F) {
                touch(settings, distance > 0.0F ? offset / distance : math::Vec3::up(), depth, obstacle.velocity, point);
            }
        }

        if (settings.solid.field) {
            const math::Vec3 inside = point.place - settings.solid.position;
            const std::optional<float> distance = settings.solid.field->getDistance(inside);
            if (distance && *distance < settings.thickness) {
                touch(settings, settings.solid.field->getNormal(inside), settings.thickness - *distance, {}, point);
            }
        }

        const math::Vec3 low = settings.box.min - point.place;
        const math::Vec3 high = point.place - settings.box.max;
        touchWalls(settings, math::Vec3::right(), low.x, high.x, point);
        touchWalls(settings, math::Vec3::up(), low.y, high.y, point);
        touchWalls(settings, -math::Vec3::forward(), low.z, high.z, point);
    }

    point.speed = (point.place - point.before) / settings.seconds;
}

void ClothSolver3D::touchWalls(const ClothSettings3D& settings, math::Vec3 axis, float low, float high, Point& point) noexcept {
    if (low > 0.0F) {
        touch(settings, axis, low, {}, point);
    } else if (high > 0.0F) {
        touch(settings, -axis, high, {}, point);
    }
}

// Lifts a point out of a surface and holds it back along it by the friction for the depth that pressed it in, which stops a slow point whole.
void ClothSolver3D::touch(const ClothSettings3D& settings, math::Vec3 normal, float depth, math::Vec3 surfaceSpeed, Point& point) noexcept {
    point.place += normal * depth;
    const math::Vec3 way = point.place - point.before - surfaceSpeed * settings.seconds;
    const math::Vec3 slide = way - normal * math::Vec3::dot(way, normal);
    const float length = slide.getLength();
    if (length > 0.0F) {
        point.place -= slide * std::min(settings.friction * depth / length, 1.0F);
    }
}

void ClothSolver3D::updateNormals(core::JobSystem& jobs) {
    // clang-format off
    jobs.parallelFor(0, points.size(), kGrain, [this](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const math::Vec3 place = points[index].place;
            math::Vec3 sum{};
            for (const ClothShape3D::Corner& corner : shape.getCorners().get(index)) {
                sum += math::Vec3::cross(points[corner[0]].place - place, points[corner[1]].place - place);
            }

            const float length = sum.getLength();
            points[index].normal = length > 0.0F ? sum / length : math::Vec3{};
        }
    });
    // clang-format on
}

void ClothSolver3D::show(const ClothSettings3D& settings, float lead, core::JobSystem& jobs, graphics3d::MeshData3D& data) const {
    const std::span<const ClothShape3D::Vertex> vertices = shape.getVertices();
    const auto placeAt = [this, &settings, lead](std::uint32_t point) { return points[point].held ? getPosed(settings, point) : points[point].place + points[point].speed * lead; };
    // clang-format off
    jobs.parallelFor(0, vertices.size(), kGrain, [this, vertices, placeAt, &data](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const ClothShape3D::Vertex& vertex = vertices[index];
            const math::Vec3 place = placeAt(vertex.point);
            const math::Vec3 normal = points[vertex.point].normal;
            data.positions[index] = place;
            data.normals[index] = normal;
            if (data.tangents.empty()) {
                continue;
            }

            math::Vec3 tangent = (placeAt(vertex.toward[0]) - place) * vertex.shares[0] + (placeAt(vertex.toward[1]) - place) * vertex.shares[1];
            tangent -= normal * math::Vec3::dot(tangent, normal);
            const float length = tangent.getLength();
            if (length > 0.0F) {
                data.tangents[index] = {tangent.x / length, tangent.y / length, tangent.z / length, data.tangents[index].w};
            }
        }
    });
    // clang-format on
}

} // namespace haylen::particles3d
