#include "haylen/text/KeyframeEffect.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace haylen::text {

KeyframeEffect::KeyframeEffect(Options value) : options(std::move(value)) {
    if (options.keys.empty()) {
        throw std::invalid_argument("A keyframe text effect needs at least one key.");
    }

    if (!std::isfinite(options.stagger) || options.stagger < 0.0F) {
        throw std::invalid_argument("The stagger of a keyframe text effect must be zero or more seconds.");
    }

    float previous = 0.0F;
    for (const Key& key : options.keys) {
        if (!std::isfinite(key.time) || key.time < previous) {
            throw std::invalid_argument("The keys of a keyframe text effect need times of zero or more seconds, in order.");
        }

        if (!key.offset.isFinite()) {
            throw std::invalid_argument("The offsets of the keys of a keyframe text effect must be finite numbers.");
        }

        previous = key.time;
    }
}

void KeyframeEffect::apply(const Effect::Run& run, const Effect::Parameters& parameters) const {
    const double elapsed = run.time * parameters.getNumber("speed", 1.0F);
    for (Effect::Glyph& glyph : run.glyphs) {
        const float delay = static_cast<float>(glyph.index) * options.stagger;
        const Key key = sample(place(elapsed - delay));
        glyph.offset += key.offset;
        glyph.color = glyph.color * key.color;
    }
}

float KeyframeEffect::place(double time) const noexcept {
    const float first = options.keys.front().time;
    const float last = options.keys.back().time;
    const float length = last - first;
    if (time <= first || length <= 0.0F) {
        return first;
    }

    if (!options.loop) {
        return static_cast<float>(std::min<double>(time, last));
    }

    const double cycles = (time - first) / length;
    return first + static_cast<float>(cycles - std::floor(cycles)) * length;
}

KeyframeEffect::Key KeyframeEffect::sample(float time) const noexcept {
    const auto later = std::upper_bound(options.keys.begin(), options.keys.end(), time, [](float moment, const Key& key) { return moment < key.time; });
    if (later == options.keys.begin()) {
        return options.keys.front();
    }

    if (later == options.keys.end()) {
        return options.keys.back();
    }

    const Key& from = *std::prev(later);
    const float progress = (time - from.time) / (later->time - from.time);
    const float eased = math::Easing::apply(from.easing, progress);
    return {.time = time, .offset = math::Vec2::lerp(from.offset, later->offset, eased), .color = math::Color::lerp(from.color, later->color, eased)};
}

} // namespace haylen::text
