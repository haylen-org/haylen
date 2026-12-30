#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::input {

// Places the fingers of the window where they are at the time of each frame, on a platform that hands each touch over at a time of its own, between the frames, and tells the refresh that each frame belongs to. The moves after that time wait for the next frame, and an event marked `resampled` tells the place between the touches around it, or a little ahead of the last one, so a steady finger takes equal steps on every frame. A finger that lands or lifts does it where the system felt it, after every move before it.
class TouchResampler final {
  public:
    // Returns the events that go on now for an event of the platform, in their order: nothing for a move that waits for the frame, and the moves that waited before an event that they come before. The events last until the next call.
    [[nodiscard]] std::span<const platform::Event> take(const platform::Event& event, bool resampling);

    // Returns the moves that a frame takes, which belongs to a refresh in nanoseconds of `platform::InputClock`, or to 0 on a platform that tells none, whose touches never wait. The events last until the next call.
    [[nodiscard]] std::span<const platform::Event> place(std::uint64_t refreshTime, bool resampling);

    // Forgets every finger, for when the engine releases everything held.
    void clear() noexcept;

  private:
    // A frame shows the fingers so long before its refresh, as the lists of Android do, from two touches no closer than the least gap, and past the last touch only when it came no longer than the most gap after the one before it, by at most half of that gap and never by more than the last bound, in nanoseconds.
    static constexpr std::int64_t kLatency = 5'000'000;
    static constexpr std::int64_t kLeastGap = 2'000'000;
    static constexpr std::int64_t kMostGap = 20'000'000;
    static constexpr std::int64_t kMostAhead = 8'000'000;

    // The touches whose longest gap tells when the next one is due.
    static constexpr std::size_t kSamples = 4;

    // The moves that wait at most, more than a fast screen reads in a slow frame.
    static constexpr std::size_t kMostWaiting = 64;

    struct Finger {
        std::uint64_t id = 0;
        math::Vec2 position{};
    };

    // Where every finger down was in one touch.
    struct Sample {
        std::int64_t time = 0;
        std::array<Finger, platform::Event::kMaxTouchPoints> fingers{};
        std::size_t count = 0;

        [[nodiscard]] const Finger* find(std::uint64_t id) const noexcept;
    };

    [[nodiscard]] static bool isOfWindow(const platform::Event& event) noexcept;
    [[nodiscard]] static Sample read(const platform::Event& event) noexcept;

    // Lets an event go on, whose touches the next place reads from.
    void pass(const platform::Event& event);
    void passWaiting();

    // The part of the way from one touch to a later one at which a frame at `wanted` shows the fingers, or nothing where it shows them at the last touch that went on.
    [[nodiscard]] std::optional<float> findShare(std::int64_t wanted) const noexcept;
    void addResampled(std::int64_t wanted);
    [[nodiscard]] const Sample& getRecent(std::size_t age) const noexcept;

    std::vector<platform::Event> waiting;
    std::vector<platform::Event> passed;

    // The last touches that went on, the newest one before `next`, and the last event of them.
    std::array<Sample, kSamples> samples{};
    std::size_t next = 0;
    std::size_t stored = 0;
    platform::Event last{};

    // Where the app last heard of each finger.
    Sample told;
    bool placing = false;
};

} // namespace haylen::input
