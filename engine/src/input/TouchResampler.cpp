#include "input/TouchResampler.hpp"

#include <algorithm>

namespace haylen::input {

const TouchResampler::Finger* TouchResampler::Sample::find(std::uint64_t id) const noexcept {
    const auto end = fingers.begin() + static_cast<std::ptrdiff_t>(count);
    const auto found = std::find_if(fingers.begin(), end, [id](const Finger& finger) { return finger.id == id; });
    return found == end ? nullptr : &*found;
}

// The input that the app posts and the touches of other displays go on as they are.
bool TouchResampler::isOfWindow(const platform::Event& event) noexcept {
    using Type = platform::Event::Type;
    const bool touch = event.type == Type::TouchBegan || event.type == Type::TouchMoved || event.type == Type::TouchEnded || event.type == Type::TouchCancelled;
    return touch && !event.posted && event.output == 0 && event.display.empty();
}

// A finger that lifts leaves with its event.
TouchResampler::Sample TouchResampler::read(const platform::Event& event) noexcept {
    const bool lifts = event.type == platform::Event::Type::TouchEnded || event.type == platform::Event::Type::TouchCancelled;
    Sample sample{.time = static_cast<std::int64_t>(event.time)};
    for (const platform::TouchPoint& point : std::span(event.touches.data(), event.touchCount)) {
        if (!lifts || !point.changed) {
            sample.fingers[sample.count++] = {.id = point.id, .position = point.position};
        }
    }

    return sample;
}

std::span<const platform::Event> TouchResampler::take(const platform::Event& event, bool resampling) {
    passed.clear();
    const bool touch = isOfWindow(event);
    if (touch && event.type == platform::Event::Type::TouchMoved && placing && resampling && !event.resampled) {
        if (waiting.size() == kMostWaiting) {
            passWaiting();
        }

        waiting.push_back(event);
        return passed;
    }

    // Another input, such as a key, keeps its own time, while a touch and every fact of the window come after the moves before them.
    if (!touch && event.isInput()) {
        return {&event, 1};
    }

    passWaiting();
    if (touch) {
        pass(event);
    } else {
        passed.push_back(event);
    }

    return passed;
}

std::span<const platform::Event> TouchResampler::place(std::uint64_t refreshTime, bool resampling) {
    passed.clear();
    placing = refreshTime != 0;
    if (!placing || !resampling) {
        passWaiting();
        return passed;
    }

    const std::int64_t wanted = static_cast<std::int64_t>(refreshTime) - kLatency;
    const auto after = std::ranges::find_if(waiting, [wanted](const platform::Event& event) { return static_cast<std::int64_t>(event.time) > wanted; });
    std::for_each(waiting.begin(), after, [this](const platform::Event& event) { pass(event); });
    waiting.erase(waiting.begin(), after);
    if (stored > 0 && getRecent(0).count > 0) {
        addResampled(wanted);
    }

    return passed;
}

void TouchResampler::clear() noexcept {
    waiting.clear();
    stored = 0;
    told.count = 0;
}

void TouchResampler::pass(const platform::Event& event) {
    samples[next] = read(event);
    told = samples[next];
    next = (next + 1) % kSamples;
    stored = std::min(stored + 1, kSamples);
    last = event;
    passed.push_back(event);
}

void TouchResampler::passWaiting() {
    for (const platform::Event& event : waiting) {
        pass(event);
    }

    waiting.clear();
}

std::optional<float> TouchResampler::findShare(std::int64_t wanted) const noexcept {
    const Sample& newest = getRecent(0);
    if (!waiting.empty()) {
        const std::int64_t gap = static_cast<std::int64_t>(waiting.front().time) - newest.time;
        return gap >= kLeastGap && wanted > newest.time ? std::optional(static_cast<float>(wanted - newest.time) / static_cast<float>(gap)) : std::nullopt;
    }

    if (stored < 2 || wanted <= newest.time) {
        return std::nullopt;
    }

    // The screen reads a moving finger again within the longest of its last gaps, so a finger whose next touch is overdue rests where it was.
    std::int64_t due = 0;
    for (std::size_t age = 1; age < stored; ++age) {
        due = std::max(due, getRecent(age - 1).time - getRecent(age).time);
    }

    const std::int64_t gap = newest.time - getRecent(1).time;
    if (gap < kLeastGap || gap > kMostGap || wanted > newest.time + due) {
        return std::nullopt;
    }

    const std::int64_t ahead = std::min({wanted - newest.time, gap / 2, kMostAhead});
    return 1.0F + static_cast<float>(ahead) / static_cast<float>(gap);
}

// A finger that a frame showed ahead of its last touch goes back to it once it rests. The event tells only what moved, so a finger that stays never reads as one that moves.
void TouchResampler::addResampled(std::int64_t wanted) {
    const Sample& newest = getRecent(0);
    const std::optional<float> share = findShare(wanted);
    const Sample later = waiting.empty() ? newest : read(waiting.front());
    const Sample& earlier = waiting.empty() && share ? getRecent(1) : newest;

    platform::Event event = last;
    event.type = platform::Event::Type::TouchMoved;
    event.time = static_cast<std::uint64_t>(wanted);
    event.resampled = true;
    event.touchCount = 0;
    bool moved = false;
    for (const platform::TouchPoint& point : std::span(last.touches.data(), last.touchCount)) {
        const Finger* const now = newest.find(point.id);
        if (now == nullptr) {
            continue;
        }

        const Finger* const from = share ? earlier.find(point.id) : nullptr;
        const Finger* const to = share ? later.find(point.id) : nullptr;
        const math::Vec2 position = from != nullptr && to != nullptr ? from->position + (to->position - from->position) * *share : now->position;
        Finger& known = told.fingers[event.touchCount];
        platform::TouchPoint& placed = event.touches[event.touchCount++];
        placed = point;
        placed.position = position;
        placed.changed = known.position != position;
        moved = moved || placed.changed;
        known = {.id = point.id, .position = position};
    }

    if (moved) {
        passed.push_back(event);
    }
}

const TouchResampler::Sample& TouchResampler::getRecent(std::size_t age) const noexcept {
    return samples[(next + kSamples - 1 - age) % kSamples];
}

} // namespace haylen::input
