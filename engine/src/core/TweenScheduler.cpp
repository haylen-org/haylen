#include "haylen/core/TweenScheduler.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace haylen::core {

Connection TweenScheduler::add(Lifetime target, std::vector<Value> values, float seconds, Options options) {
    if (values.empty()) {
        throw std::invalid_argument("A tween of a step scheduler needs a value to animate.");
    }

    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A tween needs a positive duration.");
    }

    if (!std::isfinite(options.delay) || options.delay < 0.0F) {
        throw std::invalid_argument("A tween delay cannot be negative.");
    }

    if (std::ranges::any_of(values, [](const Value& value) { return !value.access.read || !value.access.write; })) {
        throw std::invalid_argument("A value of a tween needs a getter and a setter.");
    }

    auto tween = std::make_shared<Tween>();
    tween->target = std::move(target);
    tween->values = std::move(values);
    tween->duration = seconds;
    tween->options = std::move(options);

    // A value that starts from the given value takes its end from the target now and shows its start while the delay runs.
    for (Value& value : tween->values) {
        if (value.property.getMode() == TweenProperty::Mode::From) {
            value.property.begin(value.access.read());
            (void)value.access.write(value.property.evaluate(0.0F, 0));
        }
    }

    // A tween added from a completion begins in the next step, so the running advance keeps its list.
    std::vector<std::shared_ptr<Tween>>& destination = advancing ? pending : tweens;
    destination.push_back(tween);
    return Connection(std::weak_ptr<Connection::Link>(tween));
}

void TweenScheduler::advance(float seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0F) {
        throw std::invalid_argument("A tween scheduler advances by a finite number of seconds of 0 or more.");
    }

    advancing = true;
    try {
        for (const std::shared_ptr<Tween>& tween : tweens) {
            if (!tween->isEnded() && !tween->paused) {
                step(*tween, seconds);
            }
        }
    } catch (...) {
        finishAdvance();
        throw;
    }

    finishAdvance();
}

// A tween counts its delay, takes the starts of its values from its targets once it begins and writes the values of the place it reached in its play, the end of the last play once it reached it.
void TweenScheduler::step(Tween& tween, float seconds) {
    tween.elapsed += static_cast<double>(seconds);
    const double local = tween.elapsed - static_cast<double>(tween.options.delay);
    if (local < 0.0) {
        return;
    }

    // A start that does not travel to its end ends the tween with the error, which the next steps do not repeat.
    for (Value& value : tween.values) {
        if (value.property.isBegun()) {
            continue;
        }

        try {
            value.property.begin(value.access.read());
        } catch (...) {
            tween.ended = true;
            throw;
        }
    }

    const auto duration = static_cast<double>(tween.duration);
    const int repeats = tween.options.repeatCount;
    const bool finished = repeats >= 0 && local >= duration * static_cast<double>(repeats + 1);
    const int loop = finished ? repeats : static_cast<int>(std::floor(local / duration));
    const auto inside = static_cast<float>(std::min(local - static_cast<double>(loop) * duration, duration));
    const bool backward = tween.options.loopMode == tweens::LoopMode::Yoyo && loop % 2 == 1;
    const float time = backward ? tween.duration - inside : inside;
    if (!write(tween, time / tween.duration, tween.options.loopMode == tweens::LoopMode::Incremental ? loop : 0)) {
        tween.ended = true;
        return;
    }

    if (finished) {
        tween.ended = true;
        if (tween.options.complete) {
            tween.options.complete();
        }
    }
}

// Returns whether every value reached its target.
bool TweenScheduler::write(Tween& tween, float progress, int loop) {
    const float eased = tween.options.ease.apply(progress);
    if (!std::isfinite(eased)) {
        throw std::runtime_error("The easing of a tween returned a value that is not a finite number.");
    }

    for (Value& value : tween.values) {
        if (!value.access.write(value.property.evaluate(eased, loop))) {
            return false;
        }
    }

    return true;
}

void TweenScheduler::finishAdvance() {
    advancing = false;
    std::erase_if(tweens, [](const std::shared_ptr<Tween>& tween) { return tween->isEnded(); });
    std::move(pending.begin(), pending.end(), std::back_inserter(tweens));
    pending.clear();
}

void TweenScheduler::requireIdle() const {
    if (advancing) {
        throw std::logic_error("A tween scheduler saves and restores its tweens between its steps, never from the completion of a tween.");
    }
}

void TweenScheduler::save(State& state) const {
    requireIdle();
    const auto running = static_cast<std::size_t>(std::ranges::count_if(tweens, [](const std::shared_ptr<Tween>& tween) { return !tween->isEnded(); }));
    state.tweens.resize(running);
    std::size_t place = 0;
    for (const std::shared_ptr<Tween>& tween : tweens) {
        if (tween->isEnded()) {
            continue;
        }

        State::Entry& entry = state.tweens[place++];
        entry.tween = tween;
        entry.properties.clear();
        for (const Value& value : tween->values) {
            entry.properties.push_back(value.property);
        }

        entry.elapsed = tween->elapsed;
        entry.paused = tween->paused;
    }
}

// The tweens that were added after the state end, and the ones of the state run again as they were, also the ones that reached their end or were cancelled since then.
void TweenScheduler::restore(const State& state) {
    requireIdle();
    for (const std::shared_ptr<Tween>& tween : tweens) {
        tween->ended = true;
    }

    tweens.clear();
    for (const State::Entry& entry : state.tweens) {
        Tween& tween = *entry.tween;
        for (std::size_t index = 0; index < tween.values.size(); ++index) {
            tween.values[index].property.restore(entry.properties[index]);
        }

        tween.elapsed = entry.elapsed;
        tween.paused = entry.paused;
        tween.ended = false;
        tweens.push_back(entry.tween);
    }
}

std::uint64_t TweenScheduler::computeStateHash() const {
    Fnv1a<std::uint64_t> hash;
    for (const std::shared_ptr<Tween>& tween : tweens) {
        if (tween->isEnded()) {
            continue;
        }

        hash.mix(std::bit_cast<std::uint64_t>(tween->elapsed));
        hash.mix(tween->paused ? 1U : 0U);
        for (const Value& value : tween->values) {
            mix(hash, value.property.getStart());
            mix(hash, value.property.getEnd());
        }
    }

    return hash.getValue();
}

void TweenScheduler::mix(Fnv1a<std::uint64_t>& hash, const Variant& value) {
    hash.mix(static_cast<std::uint64_t>(value.getKind()));
    switch (value.getKind()) {
    case Variant::Kind::Integer:
        hash.mix(static_cast<std::uint64_t>(value.getInteger()));
        break;
    case Variant::Kind::Number:
        hash.mix(std::bit_cast<std::uint64_t>(value.getNumber()));
        break;
    case Variant::Kind::String:
        hash.mix(value.getString());
        break;
    case Variant::Kind::Vec2:
        mixFloats(hash, {value.getVec2().x, value.getVec2().y});
        break;
    case Variant::Kind::Vec3:
        mixFloats(hash, {value.getVec3().x, value.getVec3().y, value.getVec3().z});
        break;
    case Variant::Kind::Vec4:
        mixFloats(hash, {value.getVec4().x, value.getVec4().y, value.getVec4().z, value.getVec4().w});
        break;
    case Variant::Kind::Quat:
        mixFloats(hash, {value.getQuat().x, value.getQuat().y, value.getQuat().z, value.getQuat().w});
        break;
    case Variant::Kind::Color:
        mixFloats(hash, {value.getColor().r, value.getColor().g, value.getColor().b, value.getColor().a});
        break;
    case Variant::Kind::Null:
    case Variant::Kind::Bool:
    case Variant::Kind::Object:
    case Variant::Kind::List:
    case Variant::Kind::Map:
        break;
    }
}

void TweenScheduler::mixFloats(Fnv1a<std::uint64_t>& hash, std::initializer_list<float> components) {
    for (const float component : components) {
        hash.mix(std::bit_cast<std::uint32_t>(component));
    }
}

void TweenScheduler::clear() noexcept {
    for (const auto* list : {&tweens, &pending}) {
        for (const std::shared_ptr<Tween>& tween : *list) {
            tween->ended = true;
        }
    }

    pending.clear();
    if (!advancing) {
        tweens.clear();
    }
}

std::size_t TweenScheduler::size() const noexcept {
    std::size_t count = 0;
    for (const auto* list : {&tweens, &pending}) {
        count += static_cast<std::size_t>(std::ranges::count_if(*list, [](const std::shared_ptr<Tween>& tween) { return !tween->isEnded(); }));
    }

    return count;
}

} // namespace haylen::core
