#include "3d/particles/FluidSolver3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::particles3d {

void FluidSolver3D::add(std::span<const Particle> added) {
    particles.insert(particles.end(), added.begin(), added.end());

    // The surface sorts the particles before the next step, so those of a fluid on a grid take their shear at once.
    if (!shears.empty()) {
        shears.resize(particles.size());
    }
}

void FluidSolver3D::clear() noexcept {
    particles.clear();
    shears.clear();
}

std::size_t FluidSolver3D::getCell(const FluidSettings3D& settings, math::Vec3 place) noexcept {
    const spatial3d::Cell& cells = settings.cells;
    const int x = std::clamp(static_cast<int>(place.x), 0, cells.x - 1);
    const int y = std::clamp(static_cast<int>(place.y), 0, cells.y - 1);
    const int z = std::clamp(static_cast<int>(place.z), 0, cells.z - 1);
    return (static_cast<std::size_t>(z) * static_cast<std::size_t>(cells.y) + static_cast<std::size_t>(y)) * static_cast<std::size_t>(cells.x) + static_cast<std::size_t>(x);
}

// The place of a particle after it went on at its speed for the seconds, inside the box.
math::Vec3 FluidSolver3D::getLedPlace(const FluidSettings3D& settings, const Particle& particle, float lead) noexcept {
    const math::Vec3 place = particle.place + particle.speed * lead;
    return {std::clamp(place.x, 0.0F, settings.size.x), std::clamp(place.y, 0.0F, settings.size.y), std::clamp(place.z, 0.0F, settings.size.z)};
}

// Orders the particles by the cells of their led places, so the particles of a cell lie side by side from its start to the one of the next cell.
void FluidSolver3D::sortIntoCells(const FluidSettings3D& settings, float lead) {
    const std::size_t count = static_cast<std::size_t>(settings.cells.x) * static_cast<std::size_t>(settings.cells.y) * static_cast<std::size_t>(settings.cells.z);
    starts.assign(count + 1, 0);
    cellOf.resize(particles.size());
    for (std::size_t index = 0; index < particles.size(); ++index) {
        cellOf[index] = static_cast<std::uint32_t>(getCell(settings, getLedPlace(settings, particles[index], lead)));
        ++starts[cellOf[index]];
    }

    std::uint32_t total = 0;
    for (std::uint32_t& start : starts) {
        total += start;
        start = total;
    }

    spare.resize(particles.size());
    spareShears.resize(shears.size());
    for (std::size_t index = particles.size(); index-- > 0;) {
        const std::uint32_t slot = --starts[cellOf[index]];
        spare[slot] = particles[index];
        if (!shears.empty()) {
            spareShears[slot] = shears[index];
        }
    }

    particles.swap(spare);
    shears.swap(spareShears);
}

void FluidSolver3D::touch(const FluidSettings3D& settings, math::Vec3 normal, float depth, math::Vec3 surfaceSpeed, Particle& particle) {
    particle.place += normal * depth;
    const math::Vec3 relative = particle.speed - surfaceSpeed;
    const float into = math::Vec3::dot(relative, normal);
    if (into < 0.0F) {
        const math::Vec3 along = relative - normal * into;
        particle.speed = surfaceSpeed + along * (1.0F - settings.friction) - normal * (into * settings.restitution);
    }
}

void FluidSolver3D::collide(const FluidSettings3D& settings, Particle& particle) {
    for (const Fluid3D::Obstacle& obstacle : settings.obstacles) {
        const math::Vec3 offset = particle.place - obstacle.position;
        const float distance = offset.getLength();
        const float depth = obstacle.radius + FluidSettings3D::kRadius - distance;
        if (depth > 0.0F) {
            touch(settings, distance > 0.0F ? offset / distance : math::Vec3::up(), depth, obstacle.velocity, particle);
        }
    }

    if (settings.solid.field) {
        const math::Vec3 point = settings.origin + particle.place * settings.spacing - settings.solid.position;
        const std::optional<float> distance = settings.solid.field->getDistance(point);
        const float depth = distance ? FluidSettings3D::kRadius - *distance / settings.spacing : 0.0F;
        if (depth > 0.0F) {
            touch(settings, settings.solid.field->getNormal(point), depth, {}, particle);
        }
    }

    const math::Vec3 inside{FluidSettings3D::kRadius, FluidSettings3D::kRadius, FluidSettings3D::kRadius};
    const math::Vec3 low = inside - particle.place;
    const math::Vec3 high = particle.place - (settings.size - inside);
    touchWalls(settings, math::Vec3::right(), low.x, high.x, particle);
    touchWalls(settings, math::Vec3::up(), low.y, high.y, particle);
    touchWalls(settings, -math::Vec3::forward(), low.z, high.z, particle);
}

// Keeps a particle inside the two walls across an axis, with how deep it stands in the wall at its start and in the one at its end.
void FluidSolver3D::touchWalls(const FluidSettings3D& settings, math::Vec3 axis, float low, float high, Particle& particle) {
    if (low > 0.0F) {
        touch(settings, axis, low, {}, particle);
    } else if (high > 0.0F) {
        touch(settings, -axis, high, {}, particle);
    }
}

void FluidSolver3D::move(const FluidSettings3D& settings, float seconds, Particle& particle) {
    const float speed = particle.speed.getLength();
    if (speed > settings.maxSpeed) {
        particle.speed *= settings.maxSpeed / speed;
    }

    particle.place += particle.speed * seconds;
    collide(settings, particle);
}

// Calls the function with each particle of the 27 cells around a place, whose cells along `x` lie side by side.
template <typename Visit> void FluidSolver3D::visitNeighbors(const FluidSettings3D& settings, math::Vec3 place, Visit&& visit) const {
    const spatial3d::Cell& cells = settings.cells;
    const int x = std::clamp(static_cast<int>(place.x), 0, cells.x - 1);
    const int y = std::clamp(static_cast<int>(place.y), 0, cells.y - 1);
    const int z = std::clamp(static_cast<int>(place.z), 0, cells.z - 1);
    for (int layer = std::max(z - 1, 0); layer <= std::min(z + 1, cells.z - 1); ++layer) {
        for (int row = std::max(y - 1, 0); row <= std::min(y + 1, cells.y - 1); ++row) {
            const std::size_t first = (static_cast<std::size_t>(layer) * static_cast<std::size_t>(cells.y) + static_cast<std::size_t>(row)) * static_cast<std::size_t>(cells.x);
            const std::uint32_t begin = starts[first + static_cast<std::size_t>(std::max(x - 1, 0))];
            const std::uint32_t end = std::min(starts[first + static_cast<std::size_t>(std::min(x + 1, cells.x - 1)) + 1], begin + kMaxRow);
            for (std::uint32_t neighbor = begin; neighbor < end; ++neighbor) {
                visit(neighbor);
            }
        }
    }
}

void FluidSolver3D::stepParticles(const FluidSettings3D& settings, core::JobSystem& jobs) {
    // clang-format off
    jobs.parallelFor(0, particles.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (Particle& particle : std::span(particles).subspan(begin, end - begin)) {
            particle.speed += settings.gravity * settings.seconds;
            move(settings, settings.seconds, particle);
        }
    });
    // clang-format on
    sortIntoCells(settings, 0.0F);
    for (int pass = 0; pass < settings.iterations; ++pass) {
        solveDensity(settings, jobs);
    }

    smoothSpeeds(settings, jobs);
}

// One pass over the density constraints of particle fluids: the particles of a place that holds more than at rest push each other away by the slopes of their kernels, and a place that holds fewer pulls nothing together.
void FluidSolver3D::solveDensity(const FluidSettings3D& settings, core::JobSystem& jobs) {
    pressures.resize(particles.size());
    // clang-format off
    jobs.parallelFor(0, particles.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const math::Vec3 place = particles[index].place;
            float density = 0.0F;
            float squares = 0.0F;
            math::Vec3 sum{};
            visitNeighbors(settings, place, [&](std::size_t neighbor) {
                const math::Vec3 offset = place - particles[neighbor].place;
                const float squared = offset.getLengthSquared();
                if (squared >= 1.0F) {
                    return;
                }

                const float share = 1.0F - squared;
                density += kDensityScale * share * share * share;
                if (neighbor != index) {
                    const math::Vec3 slope = getSlope(offset, squared, index < neighbor);
                    sum += slope;
                    squares += slope.getLengthSquared();
                }
            });
            const float pressed = density / kRestDensity + getWallShare(settings, place) - 1.0F;
            pressures[index] = pressed > 0.0F ? pressed / (squares + sum.getLengthSquared() + kSoftness) : 0.0F;
        }
    });
    jobs.parallelFor(0, particles.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Particle particle = particles[index];
            math::Vec3 push{};
            visitNeighbors(settings, particle.place, [&](std::size_t neighbor) {
                const math::Vec3 offset = particle.place - particles[neighbor].place;
                const float squared = offset.getLengthSquared();
                if (neighbor != index && squared < 1.0F) {
                    push += getSlope(offset, squared, index < neighbor) * (pressures[index] + pressures[neighbor]);
                }
            });
            const float length = push.getLength();
            if (length > kMaxPush) {
                push *= kMaxPush / length;
            }

            particle.place += push;
            particle.speed += push / settings.seconds;
            collide(settings, particle);
            spare[index] = particle;
        }
    });
    // clang-format on
    particles.swap(spare);
}

// The density that fluid behind the walls would give a place, in shares of the one at rest. Without it the particles along a wall pack closer than the others.
float FluidSolver3D::getWallShare(const FluidSettings3D& settings, math::Vec3 place) noexcept {
    const math::Vec3 past = settings.size - place;
    float share = 0.0F;
    for (const float distance : {place.x, place.y, place.z, past.x, past.y, past.z}) {
        const float near = std::max(1.0F - distance, 0.0F);
        share += 0.5F * near * near * near;
    }

    return share;
}

// The slope of the kernel of a neighbor over the rest density, which points away from it and grows as it comes closer. Two particles in one place part along `y`.
math::Vec3 FluidSolver3D::getSlope(math::Vec3 offset, float squared, bool first) noexcept {
    const float distance = std::sqrt(squared);
    const float share = 1.0F - distance;
    const math::Vec3 direction = distance > kSamePlace ? offset / distance : math::Vec3{0.0F, first ? 1.0F : -1.0F, 0.0F};
    return direction * (kSlopeScale * share * share / kRestDensity);
}

void FluidSolver3D::smoothSpeeds(const FluidSettings3D& settings, core::JobSystem& jobs) {
    // clang-format off
    jobs.parallelFor(0, particles.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Particle particle = particles[index];

            // The particle itself counts in full, also where its row holds more particles than a pass reads.
            math::Vec3 sum = particle.speed;
            float weights = 1.0F;
            visitNeighbors(settings, particle.place, [&](std::size_t neighbor) {
                const float squared = (particle.place - particles[neighbor].place).getLengthSquared();
                if (neighbor != index && squared < 1.0F) {
                    const float share = 1.0F - squared;
                    const float weight = share * share * share;
                    sum += particles[neighbor].speed * weight;
                    weights += weight;
                }
            });
            particle.speed = math::Vec3::lerp(particle.speed, sum / weights, settings.viscosity);
            spare[index] = particle;
        }
    });
    // clang-format on
    particles.swap(spare);
}

// The share of a node a step of -1, 0 or 1 cells from the cell of a particle, whose place in the cell counts from its middle, along one axis.
float FluidSolver3D::getShare(float place, int step) noexcept {
    if (step == 0) {
        return 0.75F - place * place;
    }

    const float near = 0.5F + place * static_cast<float>(step);
    return 0.5F * near * near;
}

template <typename Visit> void FluidSolver3D::visitNodes(const FluidSettings3D& settings, math::Vec3 place, Visit&& visit) {
    const spatial3d::Cell cell{std::clamp(static_cast<int>(place.x), 0, settings.cells.x - 1), std::clamp(static_cast<int>(place.y), 0, settings.cells.y - 1), std::clamp(static_cast<int>(place.z), 0, settings.cells.z - 1)};
    const math::Vec3 inside = place - math::Vec3{static_cast<float>(cell.x) + 0.5F, static_cast<float>(cell.y) + 0.5F, static_cast<float>(cell.z) + 0.5F};
    const auto width = static_cast<std::size_t>(settings.cells.x + 2);
    const auto height = static_cast<std::size_t>(settings.cells.y + 2);
    for (int z = -1; z <= 1; ++z) {
        for (int y = -1; y <= 1; ++y) {
            const std::size_t row = (static_cast<std::size_t>(cell.z + 1 + z) * height + static_cast<std::size_t>(cell.y + 1 + y)) * width;
            for (int x = -1; x <= 1; ++x) {
                const float share = getShare(inside.x, x) * getShare(inside.y, y) * getShare(inside.z, z);
                const math::Vec3 offset = math::Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)} - inside;
                visit(row + static_cast<std::size_t>(cell.x + 1 + x), share, offset);
            }
        }
    }
}

// Calls the function with the particles of every layer of cells along `z`. Layers that run at once lie three apart, so they never write into the same nodes or samples, and the sums add up in one order on every machine.
void FluidSolver3D::visitLayers(const FluidSettings3D& settings, core::JobSystem& jobs, core::FunctionRef<void(std::size_t, std::size_t)> visit) const {
    const std::size_t area = static_cast<std::size_t>(settings.cells.x) * static_cast<std::size_t>(settings.cells.y);
    const auto layers = static_cast<std::size_t>(settings.cells.z);
    for (std::size_t first = 0; first < std::min(layers, kLayerStep); ++first) {
        const std::size_t count = (layers - first + kLayerStep - 1) / kLayerStep;
        // clang-format off
        jobs.parallelFor(0, count, 1, [this, first, area, visit](std::size_t begin, std::size_t end) {
            for (std::size_t turn = begin; turn < end; ++turn) {
                const std::size_t layer = first + turn * kLayerStep;
                visit(starts[layer * area], starts[(layer + 1) * area]);
            }
        });
        // clang-format on
    }
}

FluidSettings3D FluidSolver3D::dividePart(const FluidSettings3D& settings) noexcept {
    FluidSettings3D part = settings;
    part.seconds = settings.seconds / static_cast<float>(settings.iterations);
    part.maxSpeed = std::min(settings.maxSpeed, kMaxCells / part.seconds);
    return part;
}

void FluidSolver3D::stepGrid(const FluidSettings3D& settings, core::JobSystem& jobs) {
    const FluidSettings3D part = dividePart(settings);
    shears.resize(particles.size());
    for (int turn = 0; turn < settings.iterations; ++turn) {
        gatherIntoGrid(part, jobs);
        moveGrid(part, jobs);
        moveByGrid(part, jobs);
    }
}

// Adds the mass and the momentum of the particles to the nodes around them, and then the push of the pressure that the density at each particle gives.
void FluidSolver3D::gatherIntoGrid(const FluidSettings3D& settings, core::JobSystem& jobs) {
    sortIntoCells(settings, 0.0F);
    nodes.assign(static_cast<std::size_t>(settings.cells.x + 2) * static_cast<std::size_t>(settings.cells.y + 2) * static_cast<std::size_t>(settings.cells.z + 2), Node{});
    // clang-format off
    visitLayers(settings, jobs, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const Particle& particle = particles[index];
            const Shear carried = getCarried(shears[index], settings.viscosity);
            visitNodes(settings, particle.place, [&](std::size_t node, float share, math::Vec3 offset) {
                nodes[node].mass += share;
                nodes[node].speed += (particle.speed + turn(carried, offset)) * share;
            });
        }
    });
    pushes.resize(particles.size());
    jobs.parallelFor(0, particles.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            float density = 0.0F;
            visitNodes(settings, particles[index].place, [&](std::size_t node, float share, math::Vec3) { density += nodes[node].mass * share; });
            pushes[index] = getPush(settings, density, particles[index].place);
        }
    });
    visitLayers(settings, jobs, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            if (pushes[index] > 0.0F) {
                visitNodes(settings, particles[index].place, [&](std::size_t node, float share, math::Vec3 offset) { nodes[node].speed += offset * (pushes[index] * share); });
            }
        }
    });
    // clang-format on
}

// The speed that a particle hands to its nodes for each cell of distance, by the pressure of a nearly incompressible liquid, which grows with the seventh power of how much denser than at rest the place is.
float FluidSolver3D::getPush(const FluidSettings3D& settings, float density, math::Vec3 place) noexcept {
    const float filled = getFilled(place.x, settings.size.x) * getFilled(place.y, settings.size.y) * getFilled(place.z, settings.size.z);
    const float ratio = std::min(density / (filled * FluidSettings3D::kRestCount), kMaxRatio);
    if (ratio <= 1.0F) {
        return 0.0F;
    }

    const float squared = ratio * ratio;
    const float stiffness = kSoundCells * kSoundCells / 7.0F;
    return 4.0F * stiffness * (squared * squared * squared * ratio - 1.0F) / (ratio * settings.seconds);
}

// The share of the nodes around a place that a full box of fluid fills along one axis, since no particle stands behind a wall.
float FluidSolver3D::getFilled(float place, float size) noexcept {
    const float near = std::min(place, size - place);
    if (near >= 2.0F) {
        return 1.0F;
    }

    const float inside = std::max(near, 0.0F);
    if (inside >= 1.0F) {
        const float reach = 2.0F - inside;
        return 1.0F - 0.5F * reach * reach / 6.0F;
    }

    const float middle = inside - 0.5F;
    return 1.0F - getShare(middle, 0) / 6.0F - getShare(middle, -1) * 5.0F / 6.0F;
}

void FluidSolver3D::moveGrid(const FluidSettings3D& settings, core::JobSystem& jobs) {
    const std::size_t width = static_cast<std::size_t>(settings.cells.x) + 2;
    const std::size_t height = static_cast<std::size_t>(settings.cells.y) + 2;
    // clang-format off
    jobs.parallelFor(0, nodes.size(), kGrain, [this, &settings, width, height](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Node& node = nodes[index];
            if (node.mass > 0.0F) {
                const math::Vec3 place{static_cast<float>(index % width) - 0.5F, static_cast<float>(index / width % height) - 0.5F, static_cast<float>(index / (width * height)) - 0.5F};
                node.speed = getNodeSpeed(settings, place, node.speed / node.mass);
            }
        }
    });
    // clang-format on
}

// The speed of a node after the gravity, which leads into no wall, solid or obstacle that the node stands in.
math::Vec3 FluidSolver3D::getNodeSpeed(const FluidSettings3D& settings, math::Vec3 place, math::Vec3 speed) {
    speed += settings.gravity * settings.seconds;
    for (const Fluid3D::Obstacle& obstacle : settings.obstacles) {
        const math::Vec3 offset = place - obstacle.position;
        const float distance = offset.getLength();
        if (distance > 0.0F && distance < obstacle.radius) {
            speed = keepOut(speed, offset / distance, obstacle.velocity);
        }
    }

    if (settings.solid.field) {
        const math::Vec3 point = settings.origin + place * settings.spacing - settings.solid.position;
        const std::optional<float> distance = settings.solid.field->getDistance(point);
        if (distance && *distance < 0.0F) {
            speed = keepOut(speed, settings.solid.field->getNormal(point), {});
        }
    }

    const math::Vec3 far = settings.size - place;
    speed.x = keepInside(place.x, far.x, speed.x);
    speed.y = keepInside(place.y, far.y, speed.y);
    speed.z = keepInside(place.z, far.z, speed.z);
    const float length = speed.getLength();
    return length > settings.maxSpeed ? speed * (settings.maxSpeed / length) : speed;
}

math::Vec3 FluidSolver3D::keepOut(math::Vec3 speed, math::Vec3 normal, math::Vec3 surfaceSpeed) noexcept {
    return speed - normal * std::min(math::Vec3::dot(speed - surfaceSpeed, normal), 0.0F);
}

// Slows the speed towards a wall over the last cell before it, since the nodes stand half a cell from the wall and a particle takes the speeds of nodes on both sides of it.
float FluidSolver3D::keepInside(float near, float far, float speed) noexcept {
    return speed * std::clamp(speed < 0.0F ? near : far, 0.0F, 1.0F);
}

void FluidSolver3D::moveByGrid(const FluidSettings3D& settings, core::JobSystem& jobs) {
    // clang-format off
    jobs.parallelFor(0, particles.size(), kGrain, [this, &settings](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Particle& particle = particles[index];
            math::Vec3 speed{};
            Shear shear{};
            visitNodes(settings, particle.place, [&](std::size_t node, float share, math::Vec3 offset) {
                const math::Vec3 part = nodes[node].speed * share;
                speed += part;
                shear[0] += offset * part.x;
                shear[1] += offset * part.y;
                shear[2] += offset * part.z;
            });
            for (math::Vec3& row : shear) {
                row *= 4.0F;
            }

            particle.speed = speed;
            shears[index] = shear;
            move(settings, settings.seconds, particle);
        }
    });
    // clang-format on
}

// What a particle hands on of the differences between the speeds around it: all of their turning, and their stretching without the share that the viscosity takes away.
FluidSolver3D::Shear FluidSolver3D::getCarried(const Shear& shear, float viscosity) noexcept {
    const float half = 0.5F * viscosity;
    const math::Vec3 columnX{shear[0].x, shear[1].x, shear[2].x};
    const math::Vec3 columnY{shear[0].y, shear[1].y, shear[2].y};
    const math::Vec3 columnZ{shear[0].z, shear[1].z, shear[2].z};
    return {shear[0] - (shear[0] + columnX) * half, shear[1] - (shear[1] + columnY) * half, shear[2] - (shear[2] + columnZ) * half};
}

math::Vec3 FluidSolver3D::turn(const Shear& shear, math::Vec3 offset) noexcept {
    return {math::Vec3::dot(shear[0], offset), math::Vec3::dot(shear[1], offset), math::Vec3::dot(shear[2], offset)};
}

void FluidSolver3D::sampleSurface(const FluidSettings3D& settings, float lead, core::JobSystem& jobs, std::vector<float>& samples) {
    sortIntoCells(settings, lead);
    addSplats(settings, lead, jobs);

    const spatial3d::Cell counts = countSamples(settings.cells);
    const auto width = static_cast<std::size_t>(counts.x);
    const auto height = static_cast<std::size_t>(counts.y);
    levels.resize(splats.size());
    samples.resize(splats.size());
    // clang-format off
    jobs.parallelFor(0, splats.size(), kGrain, [this](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            levels[index] = getLevel(splats[index].offset, splats[index].weight);
        }
    });
    jobs.parallelFor(0, splats.size(), kGrain, [this, &settings, &samples, width, height, counts](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const spatial3d::Cell cell{static_cast<int>(index % width), static_cast<int>(index / width % height), static_cast<int>(index / (width * height))};
            const float softness = std::min(splats[index].weight / kSoftWeight, 1.0F);
            const float level = softness > 0.0F ? std::lerp(levels[index], getSoftLevel(counts, cell), softness) : levels[index];
            const math::Vec3 place{static_cast<float>(cell.x - 1), static_cast<float>(cell.y - 1), static_cast<float>(cell.z - 1)};
            const math::Vec3 past = place - settings.size * 2.0F;
            samples[index] = std::max({level, -place.x, -place.y, -place.z, past.x, past.y, past.z});
        }
    });
    // clang-format on
}

// Particles on two sides of a sample share a middle close to it, so a sample with less weight than a particle at the surface gives stays outside.
float FluidSolver3D::getLevel(math::Vec3 offset, float weight) noexcept {
    if (weight <= 0.0F) {
        return kOutside;
    }

    const float level = std::max(offset.getLength() / weight - kSurfaceRadius, kLoneSlope * (1.0F - weight / kLoneWeight));
    return std::lerp(kOutside, level, std::min(weight / kFaintWeight, 1.0F));
}

// Adds each particle to the 27 samples nearest to it, by a weight that falls to zero one sample and a half away.
void FluidSolver3D::addSplats(const FluidSettings3D& settings, float lead, core::JobSystem& jobs) {
    const spatial3d::Cell counts = countSamples(settings.cells);
    const auto width = static_cast<std::size_t>(counts.x);
    const auto height = static_cast<std::size_t>(counts.y);
    splats.assign(width * height * static_cast<std::size_t>(counts.z), Splat{});
    // clang-format off
    visitLayers(settings, jobs, [this, &settings, lead, width, height](std::size_t begin, std::size_t end) {
        for (const Particle& particle : std::span(particles).subspan(begin, end - begin)) {
            const math::Vec3 place = getLedPlace(settings, particle, lead) * 2.0F + math::Vec3{1.0F, 1.0F, 1.0F};
            const spatial3d::Cell nearest{static_cast<int>(place.x + 0.5F), static_cast<int>(place.y + 0.5F), static_cast<int>(place.z + 0.5F)};
            for (int step = 0; step < 27; ++step) {
                const spatial3d::Cell sample{nearest.x + step % 3 - 1, nearest.y + step / 3 % 3 - 1, nearest.z + step / 9 - 1};
                const math::Vec3 offset = place - math::Vec3{static_cast<float>(sample.x), static_cast<float>(sample.y), static_cast<float>(sample.z)};
                const float share = std::max(1.0F - offset.getLengthSquared() / kReachSquared, 0.0F);
                const float weight = share * share * share;
                Splat& splat = splats[(static_cast<std::size_t>(sample.z) * height + static_cast<std::size_t>(sample.y)) * width + static_cast<std::size_t>(sample.x)];
                splat.offset += offset * weight;
                splat.weight += weight;
            }
        }
    });
    // clang-format on
}

// The level of a sample blended with the ones around it, which hides the single particles in the surface.
float FluidSolver3D::getSoftLevel(const spatial3d::Cell& counts, const spatial3d::Cell& cell) const noexcept {
    float sum = 0.0F;
    for (int step = 0; step < 27; ++step) {
        const int x = std::clamp(cell.x + step % 3 - 1, 0, counts.x - 1);
        const int y = std::clamp(cell.y + step / 3 % 3 - 1, 0, counts.y - 1);
        const int z = std::clamp(cell.z + step / 9 - 1, 0, counts.z - 1);
        const int away = std::abs(step % 3 - 1) + std::abs(step / 3 % 3 - 1) + std::abs(step / 9 - 1);
        const std::size_t index = (static_cast<std::size_t>(z) * static_cast<std::size_t>(counts.y) + static_cast<std::size_t>(y)) * static_cast<std::size_t>(counts.x) + static_cast<std::size_t>(x);
        sum += levels[index] * static_cast<float>(8 >> away);
    }

    return sum / 64.0F;
}

} // namespace haylen::particles3d
