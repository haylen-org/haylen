#include "haylen/3d/particles/Emitter3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::particles3d {

Emitter3D::Emitter3D(Options value, std::uint64_t seed) : random(seed) {
    setOptions(std::move(value));
}

void Emitter3D::setOptions(Options value) {
    validate(value);
    options = std::move(value);
    while (positions.size() > options.maxParticles) {
        positions.pop_back();
        velocities.pop_back();
        ages.pop_back();
        lifetimes.pop_back();
        startSizes.pop_back();
        endSizes.pop_back();
        rotations.pop_back();
        spins.pop_back();
    }

    // Every array holds room for the most particles, so no update or write allocates.
    const std::size_t most = options.maxParticles;
    positions.reserve(most);
    velocities.reserve(most);
    ages.reserve(most);
    lifetimes.reserve(most);
    startSizes.reserve(most);
    endSizes.reserve(most);
    rotations.reserve(most);
    spins.reserve(most);
    matrices.reserve(most * 16);
    tints.reserve(most * 4);
    order.reserve(most);
}

void Emitter3D::validate(const Options& value) const {
    if (value.maxParticles == 0 || value.maxParticles > kMaxParticles) {
        throw std::invalid_argument(std::format("An emitter of 3D holds from 1 to {} particles.", kMaxParticles));
    }

    const auto finite = [](float number) { return std::isfinite(number); };
    const auto finiteRange = [](math::FloatRange range) { return std::isfinite(range.min) && std::isfinite(range.max) && range.min <= range.max; };
    const auto finiteVector = [](math::Vec3 vector) { return std::isfinite(vector.x) && std::isfinite(vector.y) && std::isfinite(vector.z); };
    const auto finiteColor = [](math::Color color) { return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a); };
    const bool numbers = finite(value.duration) && finite(value.rate) && finite(value.radius) && finite(value.angle) && finite(value.drag) && finite(value.inheritVelocity);
    const bool vectors = finiteVector(value.size) && finiteVector(value.gravity) && finiteColor(value.startColor) && finiteColor(value.endColor);
    const bool ranges = finiteRange(value.lifetime) && finiteRange(value.speed) && finiteRange(value.startSize) && finiteRange(value.endSize) && finiteRange(value.rotation) && finiteRange(value.spin);
    if (!numbers || !vectors || !ranges) {
        throw std::invalid_argument("The options of an emitter of 3D need finite numbers and ranges whose minimum is at most their maximum.");
    }

    const bool sizes = value.size.x >= 0.0F && value.size.y >= 0.0F && value.size.z >= 0.0F && value.startSize.min >= 0.0F && value.endSize.min >= 0.0F;
    if (value.duration < 0.0F || value.rate < 0.0F || value.radius < 0.0F || value.drag < 0.0F || value.speed.min < 0.0F || value.lifetime.min <= 0.0F || !sizes) {
        throw std::invalid_argument("An emitter of 3D needs lifetimes above 0, and a duration, a rate, a radius, a size, a drag, speeds and particle sizes of 0 or more.");
    }

    const bool cycles = value.cycle != Cycle::Endless;
    if (cycles && value.duration < kMinimumCycle) {
        throw std::invalid_argument("An emitter of 3D that plays once or loops needs a duration of at least 0.001 seconds.");
    }

    if (value.angle < 0.0F || value.angle > math::Math::kPi / 2.0F) {
        throw std::invalid_argument("The angle of the cone of an emitter of 3D lies from 0 to a right angle in radians.");
    }

    for (const Burst& burst : value.bursts) {
        if (!std::isfinite(burst.time) || !std::isfinite(burst.interval) || burst.time < 0.0F || burst.cycles < 1 || (burst.cycles > 1 && burst.interval <= 0.0F)) {
            throw std::invalid_argument("A burst of an emitter of 3D needs a time of 0 or more, at least 1 cycle and an interval above 0 for more than one cycle.");
        }

        const float last = burst.time + burst.interval * static_cast<float>(burst.cycles - 1);
        if (cycles && last > value.duration) {
            throw std::invalid_argument("The bursts of an emitter of 3D that plays once or loops fire inside its cycle.");
        }
    }
}

float Emitter3D::pick(math::FloatRange range) {
    return range.min == range.max ? range.min : random.range(range.min, range.max);
}

// Where a new particle starts relative to the emitter and the direction it leaves along, before the rotation of the emitter.
std::pair<math::Vec3, math::Vec3> Emitter3D::pickSpawn() {
    const math::Vec3 up = math::Vec3::up();
    switch (options.shape) {
    case Shape::Point:
        return {math::Vec3{}, up};
    case Shape::Sphere: {
        const math::Vec3 offset = random.inSphere(options.radius);
        const float length = offset.getLength();
        return {offset, length > 0.0F ? offset / length : random.onSphere()};
    }
    case Shape::Hemisphere: {
        math::Vec3 offset = random.inSphere(options.radius);
        offset.y = std::abs(offset.y);
        const float length = offset.getLength();
        return {offset, length > 0.0F ? offset / length : up};
    }
    case Shape::Box: {
        const math::Vec3 half = options.size * 0.5F;
        return {random.inBox(math::Box3D{-half, half}), up};
    }
    case Shape::Cone: {
        const math::Vec3 direction = options.angle > 0.0F ? random.inCone(up, options.angle) : up;
        const float distance = options.radius * std::sqrt(random.nextFloat());
        const float turn = random.range(0.0F, math::Math::kTau);
        return {math::Vec3{std::cos(turn) * distance, 0.0F, std::sin(turn) * distance}, direction};
    }
    case Shape::Ring: {
        const float turn = random.range(0.0F, math::Math::kTau);
        return {math::Vec3{std::cos(turn) * options.radius, 0.0F, std::sin(turn) * options.radius}, up};
    }
    }

    return {math::Vec3{}, up};
}

void Emitter3D::spawn(std::size_t count, math::Vec3 inherited) {
    const std::size_t room = options.maxParticles - std::min(options.maxParticles, positions.size());
    const std::size_t made = std::min(count, room);
    for (std::size_t index = 0; index < made; ++index) {
        const auto [offset, direction] = pickSpawn();
        const math::Vec3 turnedOffset = rotation.rotate(offset);
        const math::Vec3 velocity = rotation.rotate(direction) * pick(options.speed) + inherited * options.inheritVelocity;
        positions.push_back(options.space == Space::World ? position + turnedOffset : turnedOffset);
        velocities.push_back(velocity);
        ages.push_back(0.0F);
        lifetimes.push_back(pick(options.lifetime));
        startSizes.push_back(pick(options.startSize));
        endSizes.push_back(pick(options.endSize));
        rotations.push_back(pick(options.rotation));
        spins.push_back(pick(options.spin));
    }
}

void Emitter3D::burst(std::size_t count) {
    spawn(count, math::Vec3{});
}

// The particles of the bursts whose firings lie in the part of the cycle from `from` to `to`, the start included.
std::size_t Emitter3D::takeBursts(float from, float to) const {
    std::size_t count = 0;
    for (const Burst& burst : options.bursts) {
        for (int cycle = 0; cycle < burst.cycles; ++cycle) {
            const float firing = burst.time + static_cast<float>(cycle) * burst.interval;
            if (firing >= from && firing < to) {
                count += burst.count;
            }
        }
    }

    return count;
}

void Emitter3D::update(float deltaSeconds) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The time of an update of an emitter of 3D must be a finite number of seconds of 0 or more.");
    }

    const math::Vec3 inherited = lastPosition && deltaSeconds > 0.0F ? (position - *lastPosition) / deltaSeconds : math::Vec3{};
    lastPosition = position;

    // The particles that lived move first, so the new ones start where the emitter is now.
    const float slowing = std::exp(-options.drag * deltaSeconds);
    for (std::size_t index = 0; index < positions.size(); ++index) {
        velocities[index] = (velocities[index] + options.gravity * deltaSeconds) * slowing;
        positions[index] += velocities[index] * deltaSeconds;
        rotations[index] += spins[index] * deltaSeconds;
        ages[index] += deltaSeconds;
    }

    removeExpired();

    if (!emitting || (options.cycle == Cycle::Once && time >= options.duration)) {
        return;
    }

    const std::size_t count = advanceCycle(deltaSeconds);
    rateCarry += options.rate * deltaSeconds;
    const auto steady = static_cast<std::size_t>(rateCarry);
    rateCarry -= static_cast<float>(steady);
    spawn(count + steady, inherited);
}

// Moves the time of the cycle and returns the particles of the bursts it passed. The cycle of a loop wraps within one update as often as the update spans it, so a long update fires every burst it passed.
std::size_t Emitter3D::advanceCycle(float deltaSeconds) {
    if (options.cycle == Cycle::Endless) {
        const std::size_t count = takeBursts(time, time + deltaSeconds);
        time += deltaSeconds;
        return count;
    }

    float from = time;
    float remaining = deltaSeconds;
    std::size_t count = 0;
    while (remaining > 0.0F) {
        const float to = std::min(from + remaining, options.duration);
        count += takeBursts(from, to);
        remaining -= to - from;
        from = to;
        if (from < options.duration || options.cycle == Cycle::Once) {
            break;
        }

        from = 0.0F;
    }

    time = from;
    return count;
}

// A particle whose life ended takes the place of the last one, so removing allocates nothing and the order of the others changes only where one ended.
void Emitter3D::removeExpired() {
    std::size_t index = 0;
    while (index < positions.size()) {
        if (ages[index] < lifetimes[index]) {
            ++index;
            continue;
        }

        const std::size_t last = positions.size() - 1;
        positions[index] = positions[last];
        velocities[index] = velocities[last];
        ages[index] = ages[last];
        lifetimes[index] = lifetimes[last];
        startSizes[index] = startSizes[last];
        endSizes[index] = endSizes[last];
        rotations[index] = rotations[last];
        spins[index] = spins[last];
        positions.pop_back();
        velocities.pop_back();
        ages.pop_back();
        lifetimes.pop_back();
        startSizes.pop_back();
        endSizes.pop_back();
        rotations.pop_back();
        spins.pop_back();
    }
}

void Emitter3D::clear() noexcept {
    positions.clear();
    velocities.clear();
    ages.clear();
    lifetimes.clear();
    startSizes.clear();
    endSizes.clear();
    rotations.clear();
    spins.clear();
}

void Emitter3D::restart() noexcept {
    clear();
    time = 0.0F;
    rateCarry = 0.0F;
    lastPosition.reset();
}

bool Emitter3D::isAlive() const noexcept {
    if (!positions.empty()) {
        return true;
    }

    return emitting && (options.cycle != Cycle::Once || time < options.duration);
}

void Emitter3D::writeTo(graphics3d::RenderWorld3D& world, graphics3d::MeshInstance3D instance, std::optional<math::Vec3> eye) {
    const std::size_t count = positions.size();
    order.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        order[index] = {0.0F, static_cast<std::uint32_t>(index)};
    }

    // The eye lies in the space of the particles, so a local emitter measures from where the eye stands relative to it.
    const math::Mat4 place = options.space == Space::Local ? math::Mat4::compose(position, rotation, math::Vec3{1.0F, 1.0F, 1.0F}) : math::Mat4::identity();
    if (eye) {
        const math::Vec3 seen = options.space == Space::Local ? rotation.getInverse().rotate(*eye - position) : *eye;
        for (auto& [distance, index] : order) {
            distance = (positions[index] - seen).getLengthSquared();
        }

        std::ranges::sort(order, [](const auto& lhs, const auto& rhs) { return lhs.first > rhs.first; });
    }

    // Each copy keeps the size and the turn of its particle around the line of sight in its first axis, which the particle surface shader reads, and its size on the other axes, so its bounds hold its quad.
    matrices.resize(count * 16);
    tints.resize(count * 4);
    for (std::size_t slot = 0; slot < count; ++slot) {
        const std::uint32_t index = order[slot].second;
        const float life = std::clamp(ages[index] / lifetimes[index], 0.0F, 1.0F);
        const float size = startSizes[index] + (endSizes[index] - startSizes[index]) * life;
        const float cosine = std::cos(rotations[index]) * size;
        const float sine = std::sin(rotations[index]) * size;
        const math::Vec3 point = positions[index];
        float* matrix = matrices.data() + slot * 16;
        std::ranges::fill(std::span(matrix, 16), 0.0F);
        matrix[0] = cosine;
        matrix[1] = sine;
        matrix[4] = -sine;
        matrix[5] = cosine;
        matrix[10] = size;
        matrix[12] = point.x;
        matrix[13] = point.y;
        matrix[14] = point.z;
        matrix[15] = 1.0F;

        const math::Color& start = options.startColor;
        const math::Color& end = options.endColor;
        float* tint = tints.data() + slot * 4;
        tint[0] = start.r + (end.r - start.r) * life;
        tint[1] = start.g + (end.g - start.g) * life;
        tint[2] = start.b + (end.b - start.b) * life;
        tint[3] = start.a + (end.a - start.a) * life;
    }

    world.setTransform(instance, place);
    world.setBatch(instance, std::span<const float>(matrices), std::span<const float>(tints));
}

graphics3d::MeshData3D Emitter3D::makeQuad() {
    graphics3d::MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    data.normals = {{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}};
    data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    return data;
}

} // namespace haylen::particles3d
