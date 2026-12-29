#include "haylen/core/TweenMotion.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/core/VariantMath.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::core {

std::shared_ptr<TweenMotion> TweenMotion::jump(float power, int jumps) {
    if (jumps < 1) {
        throw std::invalid_argument("A jump needs at least one hop.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Jump));
    motion->amount = power;
    motion->count = jumps;
    return motion;
}

std::shared_ptr<TweenMotion> TweenMotion::path(std::vector<math::Vec3> waypoints, const Path& options) {
    if (waypoints.empty()) {
        throw std::invalid_argument("A path needs at least one point.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Path));
    motion->points = std::move(waypoints);
    motion->curvedPath = options.curved;
    motion->closedPath = options.closed;
    return motion;
}

std::shared_ptr<TweenMotion> TweenMotion::bezier(std::vector<math::Vec3> controls) {
    if (controls.empty() || controls.size() > 2) {
        throw std::invalid_argument("A Bézier curve needs one or two control points.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Bezier));
    motion->points = std::move(controls);
    return motion;
}

std::shared_ptr<TweenMotion> TweenMotion::shake(const Shake& options) {
    if (options.vibrato < 1) {
        throw std::invalid_argument("A shake needs a vibrato of at least 1.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Shake));
    motion->count = options.vibrato;
    motion->amount = std::clamp(options.randomness, 0.0F, math::Math::kPi);
    motion->seed = options.seed;
    return motion;
}

std::shared_ptr<TweenMotion> TweenMotion::punch(const Punch& options) {
    if (options.vibrato < 1) {
        throw std::invalid_argument("A punch needs a vibrato of at least 1.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Punch));
    motion->count = options.vibrato;
    motion->amount = std::clamp(options.elasticity, 0.0F, 1.0F);
    return motion;
}

std::shared_ptr<TweenMotion> TweenMotion::blink(int times) {
    if (times < 1) {
        throw std::invalid_argument("A blink needs at least one blink.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Blink));
    motion->count = times;
    return motion;
}

std::shared_ptr<TweenMotion> TweenMotion::orientation(std::shared_ptr<TweenMotion> followed) {
    if (!followed || followed->kind != Kind::Path) {
        throw std::invalid_argument("An orientation follows a path motion.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Orientation));
    motion->source = std::move(followed);
    return motion;
}

float TweenMotion::hash(std::uint32_t key, std::uint32_t index) noexcept {
    std::uint32_t value = key * 0x9E3779B9U + index * 0x85EBCA6BU + 0x632BE5ABU;
    value ^= value >> 16U;
    value *= 0x7FEB352DU;
    value ^= value >> 15U;
    value *= 0x846CA68BU;
    value ^= value >> 16U;
    return static_cast<float>(value >> 8U) / static_cast<float>(1U << 24U);
}

math::Vec3 TweenMotion::vector(const Variant& value) {
    if (value.getKind() == Variant::Kind::Vec3) {
        return value.getVec3();
    }

    if (value.getKind() != Variant::Kind::Vec2) {
        throw std::invalid_argument("This motion only moves \"Vec2\" and \"Vec3\" values.");
    }

    const math::Vec2 flat = value.getVec2();
    return {flat.x, flat.y, 0.0F};
}

Variant TweenMotion::likeStart(const Variant& from, math::Vec3 place) {
    return from.getKind() == Variant::Kind::Vec3 ? Variant::fromVec3(place) : Variant::fromVec2({place.x, place.y});
}

std::shared_ptr<TweenMotion> TweenMotion::custom(std::shared_ptr<Shape> shape) {
    if (!shape) {
        throw std::invalid_argument("A motion of its own needs a shape.");
    }

    auto motion = std::shared_ptr<TweenMotion>(new TweenMotion(Kind::Custom));
    motion->shape = std::move(shape);
    return motion;
}

void TweenMotion::prepare(const Variant& from, const Variant& to) {
    if (kind == Kind::Jump || kind == Kind::Bezier) {
        static_cast<void>(vector(from));
        static_cast<void>(vector(to));
        return;
    }

    if (kind != Kind::Path) {
        return;
    }

    nodes.clear();
    nodes.push_back(vector(from));
    nodes.insert(nodes.end(), points.begin(), points.end());
    if (closedPath) {
        nodes.push_back(nodes.front());
    }

    // The table maps the travelled distance to the curve parameter, so the path moves at constant speed however its points are spaced.
    const auto samples = static_cast<int>(nodes.size() - 1) * kPathSamples;
    lengths.assign(static_cast<std::size_t>(samples) + 1, 0.0F);
    math::Vec3 previous = pathPoint(0.0F);
    for (int sample = 1; sample <= samples; ++sample) {
        const math::Vec3 current = pathPoint(static_cast<float>(sample) / static_cast<float>(samples));
        lengths[static_cast<std::size_t>(sample)] = lengths[static_cast<std::size_t>(sample) - 1] + math::Vec3::distance(previous, current);
        previous = current;
    }
}

math::Vec3 TweenMotion::pathPoint(float t) const noexcept {
    const auto segments = static_cast<int>(nodes.size()) - 1;
    if (segments <= 0) {
        return nodes.front();
    }

    const float position = std::clamp(t, 0.0F, 1.0F) * static_cast<float>(segments);
    const int segment = std::min(static_cast<int>(position), segments - 1);
    const float f = position - static_cast<float>(segment);
    const math::Vec3 p1 = nodes[static_cast<std::size_t>(segment)];
    const math::Vec3 p2 = nodes[static_cast<std::size_t>(segment) + 1];
    if (!curvedPath) {
        return math::Vec3::lerp(p1, p2, f);
    }

    // A closed path wraps its neighbors around, and an open one repeats its end points.
    const int last = segments;
    const int before = segment > 0 ? segment - 1 : (closedPath ? last - 1 : 0);
    const int after = segment + 2 <= last ? segment + 2 : (closedPath ? 1 : last);
    const math::Vec3 p0 = nodes[static_cast<std::size_t>(before)];
    const math::Vec3 p3 = nodes[static_cast<std::size_t>(after)];
    const float f2 = f * f;
    const float f3 = f2 * f;
    return (p1 * 2.0F + (p2 - p0) * f + (p0 * 2.0F - p1 * 5.0F + p2 * 4.0F - p3) * f2 + (p1 * 3.0F - p0 - p2 * 3.0F + p3) * f3) * 0.5F;
}

math::Vec3 TweenMotion::pathAt(float progress) const noexcept {
    const float target = std::clamp(progress, 0.0F, 1.0F) * lengths.back();
    const auto after = std::lower_bound(lengths.begin(), lengths.end(), target);
    if (after == lengths.begin()) {
        return nodes.front();
    }

    if (after == lengths.end()) {
        return nodes.back();
    }

    const auto index = static_cast<float>(after - lengths.begin());
    const float span = *after - *(after - 1);
    const float fraction = span > 0.0F ? (target - *(after - 1)) / span : 0.0F;
    return pathPoint((index - 1.0F + fraction) / static_cast<float>(lengths.size() - 1));
}

math::Vec3 TweenMotion::pathDirection(float progress) const noexcept {
    constexpr float kStep = 1e-3F;
    const math::Vec3 behind = pathAt(std::max(progress - kStep, 0.0F));
    const math::Vec3 ahead = pathAt(std::min(progress + kStep, 1.0F));
    return ahead - behind;
}

// Each shake swings roughly opposite to the previous one, bent by the randomness, and the first and last points rest at the start value. A `Vec3` swings along a line of space, whose rise the seed picks too.
Variant TweenMotion::shakeOffsetAt(const Variant& strength, int index) const {
    const bool resting = index <= 0 || index >= count;
    const float decay = resting ? 0.0F : 1.0F - static_cast<float>(index) / static_cast<float>(count);
    const float random = hash(seed, static_cast<std::uint32_t>(index));
    if (strength.getKind() == Variant::Kind::Number) {
        const float sign = index % 2 == 0 ? 1.0F : -1.0F;
        return Variant::fromNumber(static_cast<double>(sign * decay * (1.0F - 0.5F * random * amount / math::Math::kPi)) * strength.getNumber());
    }

    const float angle = hash(seed, 0U) * math::Math::kTau + static_cast<float>(index) * math::Math::kPi + (random * 2.0F - 1.0F) * amount;
    if (strength.getKind() == Variant::Kind::Vec3) {
        const math::Vec3 reach = strength.getVec3();
        const float side = index % 2 == 0 ? 1.0F : -1.0F;
        const float bend = (hash(~seed, static_cast<std::uint32_t>(index)) * 2.0F - 1.0F) * amount * 0.5F;
        const float rise = side * (hash(~seed, 0U) - 0.5F) * math::Math::kPi + bend;
        const float level = math::Math::cos(rise);
        return Variant::fromVec3(math::Vec3{math::Math::cos(angle) * level * reach.x, math::Math::sin(rise) * reach.y, math::Math::sin(angle) * level * reach.z} * decay);
    }

    const math::Vec2 reach = strength.getVec2();
    return Variant::fromVec2(math::Vec2{math::Math::cos(angle) * reach.x, math::Math::sin(angle) * reach.y} * decay);
}

Variant TweenMotion::shakeOffset(const Variant& strength, float progress) const {
    const float position = std::clamp(progress, 0.0F, 1.0F) * static_cast<float>(count);
    const int step = std::min(static_cast<int>(position), count - 1);
    const float fraction = position - static_cast<float>(step);
    const Variant start = shakeOffsetAt(strength, step);
    const Variant end = shakeOffsetAt(strength, step + 1);
    return VariantMath::mix(start, end, fraction, VariantMath::Interpolation::Linear);
}

Variant TweenMotion::evaluate(const Variant& from, const Variant& to, float progress) const {
    switch (kind) {
    case Kind::Jump: {
        const float hop = progress * static_cast<float>(count) - std::floor(progress * static_cast<float>(count));
        const float height = amount * 4.0F * hop * (1.0F - hop);
        const math::Vec3 base = math::Vec3::lerp(vector(from), vector(to), progress);
        return likeStart(from, {base.x, from.getKind() == Variant::Kind::Vec3 ? base.y + height : base.y - height, base.z});
    }
    case Kind::Path:
        return likeStart(from, pathAt(progress));
    case Kind::Bezier: {
        const math::Vec3 start = vector(from);
        const math::Vec3 end = vector(to);
        const float inverse = 1.0F - progress;
        if (points.size() == 1) {
            return likeStart(from, start * (inverse * inverse) + points[0] * (2.0F * inverse * progress) + end * (progress * progress));
        }

        return likeStart(from, start * (inverse * inverse * inverse) + points[0] * (3.0F * inverse * inverse * progress) + points[1] * (3.0F * inverse * progress * progress) + end * (progress * progress * progress));
    }
    case Kind::Shake:
        return VariantMath::add(from, shakeOffset(to, progress));
    case Kind::Punch: {
        float wave = math::Math::sin(progress * static_cast<float>(count) * math::Math::kPi) * (1.0F - progress);
        if (wave < 0.0F) {
            wave *= amount;
        }

        return VariantMath::add(from, to, wave);
    }
    case Kind::Blink: {
        const double phase = std::floor(static_cast<double>(std::clamp(progress, 0.0F, 1.0F)) * static_cast<double>(count) * 2.0);
        return std::fmod(phase, 2.0) == 0.0 ? from : to;
    }
    case Kind::Orientation: {
        const math::Vec3 direction = source->pathDirection(progress);
        if (from.getKind() != Variant::Kind::Quat) {
            return Variant::fromNumber(static_cast<double>(math::Vec2{direction.x, direction.y}.getAngle()));
        }

        if (direction.isZero()) {
            return from;
        }

        // Up and down leave no heading to look along, so the rotation tips over from the one that the path started with.
        const math::Quat start = from.getQuat();
        const bool upright = std::hypot(direction.x, direction.z) <= 1e-4F * direction.getLength();
        return Variant::fromQuat(upright ? math::Quat::between(start.rotate(math::Vec3::forward()), direction) * start : math::Quat::lookRotation(direction));
    }
    case Kind::Custom:
        return shape->evaluate(from, to, progress);
    }

    return from;
}

float TweenMotion::getDistance(const Variant& from, const Variant& to) const {
    switch (kind) {
    case Kind::Path:
        return lengths.empty() ? 0.0F : lengths.back();
    case Kind::Bezier: {
        float length = 0.0F;
        math::Vec3 previous = vector(from);
        for (int sample = 1; sample <= kPathSamples; ++sample) {
            const math::Vec3 current = vector(evaluate(from, to, static_cast<float>(sample) / static_cast<float>(kPathSamples)));
            length += math::Vec3::distance(previous, current);
            previous = current;
        }

        return length;
    }
    case Kind::Shake:
    case Kind::Punch:
        return to.getKind() == Variant::Kind::Number ? static_cast<float>(std::fabs(to.getNumber())) : vector(to).getLength();
    case Kind::Blink:
        return static_cast<float>(count);
    case Kind::Orientation:
        return 0.0F;
    case Kind::Custom:
        return shape->getDistance(from, to);
    case Kind::Jump:
        break;
    }

    return VariantMath::distance(from, to, VariantMath::Interpolation::Linear);
}

} // namespace haylen::core
