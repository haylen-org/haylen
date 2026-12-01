#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::ai {

// What an agent knows of the world around it: a record for each target that its senses perceived, with the sense, where the target was, when, how strong the stimulus was and the team of the target, which it forgets once it goes unsensed for `forgetAfter` seconds. Senses report stimuli as they find them, such as the sight and the hearing of a physics world, and the app reports its own, such as a touch or a hit. Sight keeps a target sensed while it stays in view, and a target that leaves the view is lost and stays remembered where it was last seen. Each update turns what happened since the update before into events in a fixed order, so the app reacts once to each change instead of reading every record every frame. The records and events live in storage that the perception keeps, so an update that repeats allocates nothing.
class Perception final {
  public:
    enum class Sense : std::uint8_t {
        Sight,
        Hearing,
        Touch,
    };

    // A perception holds at most `maxRecords` targets and forgets the one sensed longest ago to make room for a new one.
    struct Options {
        float forgetAfter = 5.0F;
        std::size_t maxRecords = 32;

        static constexpr std::size_t kMaxRecords = 4096;

        // Throws `std::invalid_argument` with a sentence that names the option for a value out of its range.
        void validate() const;
    };

    // The target of what a sense perceives without knowing who made it, such as a noise without a body.
    static constexpr std::uint64_t kUnknownTarget = ~std::uint64_t{0};

    // What a sense found: the target, by a number that its sense gives it, such as the id of a body, the team of the target, such as the category of a body, where it was and how strong the stimulus was, from 0 to 1.
    struct Stimulus {
        std::uint64_t target = 0;
        Sense sense = Sense::Sight;
        std::uint64_t team = 0;
        math::Vec3 position;
        float strength = 1.0F;
    };

    // What the perception knows of a target: the last stimulus, the time of the perception when it came and whether sight sees the target right now.
    struct Record {
        std::uint64_t target = 0;
        Sense sense = Sense::Sight;
        std::uint64_t team = 0;
        math::Vec3 position;
        float strength = 0.0F;
        float time = 0.0F;
        bool sensed = false;
    };

    // A target perceived, which is new, came back into view or made a sound or a touch, a target that left the view, and a target forgotten, with its record as it was.
    enum class Change : std::uint8_t {
        Perceived,
        Lost,
        Forgotten,
    };

    struct Event {
        Change change = Change::Perceived;
        Record record;
    };

    Perception();
    explicit Perception(const Options& initial);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws as `Options::validate` does, and forgets the oldest records past a new limit at the next update.
    void setOptions(const Options& value);

    // Takes a stimulus at the time of the perception. Throws `std::invalid_argument` for a position or a strength that is not finite and a strength out of 0 to 1.
    void report(const Stimulus& stimulus);

    // Advances the clock of the perception by the time, loses the targets that sight did not see since the update before, forgets the records sensed longer ago than `forgetAfter` and makes the events of the changes since the update before. Throws `std::invalid_argument` for a time that is negative or not finite.
    void update(float deltaSeconds);

    // The events of the last update, in the order they happened, which stay until the next update.
    [[nodiscard]] std::span<const Event> getEvents() const noexcept {
        return events;
    }

    // The records of the targets the perception knows, in the order they were first perceived.
    [[nodiscard]] std::span<const Record> getRecords() const noexcept {
        return records;
    }
    [[nodiscard]] const Record* find(std::uint64_t target) const noexcept;

    // The record of the strongest stimulus, of one sense or of any, where a stimulus sensed now beats one remembered and a newer one beats an older one of the same strength, or nothing.
    [[nodiscard]] const Record* findStrongest(std::optional<Sense> sense = std::nullopt) const noexcept;

    // Forgets a target at once, which the next update reports, and returns whether the perception knew it.
    bool forget(std::uint64_t target);
    void clear();

    // The seconds that the updates added up.
    [[nodiscard]] float getTime() const noexcept {
        return time;
    }

    static constexpr std::array<std::pair<std::string_view, Sense>, 3> kSenseNames{{{"sight", Sense::Sight}, {"hearing", Sense::Hearing}, {"touch", Sense::Touch}}};
    static constexpr std::array<std::pair<std::string_view, Change>, 3> kChangeNames{{{"perceived", Change::Perceived}, {"lost", Change::Lost}, {"forgotten", Change::Forgotten}}};

  private:
    [[nodiscard]] Record* findRecord(std::uint64_t target) noexcept;
    void remove(std::size_t index);

    Options options;
    std::vector<Record> records;
    std::vector<Event> pending;
    std::vector<Event> events;
    float time = 0.0F;

    // The update that sight last saw the target of each record in, beside the records, and the count of the updates.
    std::vector<std::uint64_t> seenUpdates;
    std::uint64_t updateCount = 0;
};

} // namespace haylen::ai

namespace haylen::core {

template <> struct EnumNames<ai::Perception::Sense> {
    using Sense = ai::Perception::Sense;

    static std::optional<Sense> fromName(std::string_view name) {
        const auto found = std::ranges::find(ai::Perception::kSenseNames, name, &std::pair<std::string_view, Sense>::first);
        return found != ai::Perception::kSenseNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Sense value) {
        return std::ranges::find(ai::Perception::kSenseNames, value, &std::pair<std::string_view, Sense>::second)->first;
    }
};

template <> struct EnumNames<ai::Perception::Change> {
    using Change = ai::Perception::Change;

    static std::optional<Change> fromName(std::string_view name) {
        const auto found = std::ranges::find(ai::Perception::kChangeNames, name, &std::pair<std::string_view, Change>::first);
        return found != ai::Perception::kChangeNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Change value) {
        return std::ranges::find(ai::Perception::kChangeNames, value, &std::pair<std::string_view, Change>::second)->first;
    }
};

} // namespace haylen::core
