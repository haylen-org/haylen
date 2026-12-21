#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/tweens/LoopMode.hpp"

namespace haylen::core {

// The tweens of a simulation that runs its own steps, such as a match, which animate values by the seconds that `advance` counts in each step instead of the frames, so the tweens of every player write the same values in the same step. A tween is plain data, the values it animates with their start and end, its time, its easing, its repeats and its delay, so the snapshots of the simulation hold the tweens of a step through a `core::StatePart`, and a restore brings them back with their callbacks, also the ones that ended since then. The tweens of the frames stay with `TweenManager`.
class TweenScheduler final {
    struct Tween;

  public:
    // One value that a tween animates, with the getter and the setter of what holds it, such as those of `PropertyTrack::accessProperty`. The setter answers `false` once the target no longer takes values, which ends the tween.
    struct Value {
        PropertyTrack::Access access;
        TweenProperty property;
    };

    struct Options {
        // The seconds of the steps before the tween begins.
        float delay = 0.0F;

        // The plays after the first one, or a negative count to repeat until the tween is cancelled.
        int repeatCount = 0;

        tweens::LoopMode loopMode = tweens::LoopMode::Restart;
        math::EasingCurve ease{};

        // Called in the step that reaches the end of the last play.
        std::function<void()> complete{};

        // Cancels the tween once the lifetime of the owner ended.
        Lifetime owner{};
    };

    // The tweens of a scheduler at one moment, which `save` fills and `restore` takes back. It holds the tweens that ended since then too, so a restore brings them back with their callbacks.
    struct State {
        struct Entry {
            std::shared_ptr<Tween> tween;
            std::vector<TweenProperty> properties;
            double elapsed = 0.0;
            bool paused = false;
        };

        std::vector<Entry> tweens;
    };

    // Animates the values over the seconds of each play and returns the connection that cancels the tween, which blocking pauses. The lifetime of the target ends the tween with it. A value of the mode `From` reads its end and writes its start at once, so the target shows the start while the delay runs. Throws `std::invalid_argument` without values, for a value without a getter or a setter, for seconds that are not above 0 or not finite and for a delay that is negative or not finite.
    Connection add(Lifetime target, std::vector<Value> values, float seconds, Options options);

    // Counts the seconds of one step, writes the values of the tweens that run and calls the completion of the ones that end, in the order the tweens were added. A tween begins in the step that its delay runs out in, when the values that have no start take the values of their targets. A tween added from a completion begins in the next step. Throws `std::invalid_argument` for seconds that are negative or not finite.
    void advance(float seconds);

    // Keeps the tweens that run now in the state, which `restore` takes back. A restore writes no value, so the next step writes the values of the tweens again, and a target whose values the simulation reads in between joins the snapshots itself. Both throw `std::logic_error` from the completion of a tween, since an advance runs then.
    void save(State& state) const;
    void restore(const State& state);

    // The hash of the tweens that run now, their times, pauses, starts and ends in the order they were added, which is the same on every platform.
    [[nodiscard]] std::uint64_t computeStateHash() const;

    void clear() noexcept;

    [[nodiscard]] std::size_t size() const noexcept;

  private:
    struct Tween final : Connection::Link {
        Lifetime target;
        std::vector<Value> values;
        float duration = 0.0F;
        double elapsed = 0.0;
        Options options;
        bool paused = false;
        bool ended = false;

        void disconnect() override {
            ended = true;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return !isEnded();
        }
        void setBlocked(bool value) override {
            paused = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return paused;
        }

        // Whether the tween reached its end, was cancelled or lost its target or its owner.
        [[nodiscard]] bool isEnded() const noexcept {
            return ended || target.isEnded() || options.owner.isEnded();
        }
    };

    static void mix(Fnv1a<std::uint64_t>& hash, const Variant& value);
    static void mixFloats(Fnv1a<std::uint64_t>& hash, std::initializer_list<float> components);
    [[nodiscard]] static bool write(Tween& tween, float progress, int loop);
    void step(Tween& tween, float seconds);
    void requireIdle() const;
    void finishAdvance();

    std::vector<std::shared_ptr<Tween>> tweens;
    std::vector<std::shared_ptr<Tween>> pending;
    bool advancing = false;
};

} // namespace haylen::core
