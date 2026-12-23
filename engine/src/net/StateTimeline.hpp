#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace haylen::net {

// The states of one object by step, the newest ones up to a bound, from which its values at any time come: between two steps, a little past the newest one or in the past. The buffers double as the states arrive and never pass the bound, so an object that rests stays small.
class StateTimeline final {
  public:
    struct Record {
        std::uint64_t step = 0;

        // The step until which the object kept the state before this one, so a rest never turns into a slow slide to the next state.
        std::uint64_t heldUntil = 0;

        // Whether the object came to rest in this state, which then holds until the next one.
        bool resting = false;
    };

    // The states that a time lies between. A value that moves blends `from` and `to` by the share, which passes 1 beyond the newest state and is 0 while the object keeps its state, and any other value is the one of `held`.
    struct View {
        std::size_t held = 0;
        std::size_t from = 0;
        std::size_t to = 0;
        double share = 0.0;

        // Whether the values stay the same until another state arrives.
        bool settled = false;
    };

    StateTimeline(std::size_t wordCount, std::size_t bound) noexcept : words(wordCount), capacity(bound) {}

    // Adds the state of a step after the newest one, and drops the oldest state beyond the bound.
    void add(const Record& record, std::span<const std::uint32_t> values);
    void clear() noexcept;

    [[nodiscard]] bool empty() const noexcept {
        return count == 0;
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return count;
    }

    // The states from the oldest one, which has the index 0.
    [[nodiscard]] const Record& getRecord(std::size_t index) const noexcept {
        return records[getSlot(index)];
    }
    [[nodiscard]] std::span<const std::uint32_t> getWords(std::size_t index) const noexcept {
        return std::span<const std::uint32_t>(values).subspan(getSlot(index) * words, words);
    }

    [[nodiscard]] const Record& getNewest() const noexcept {
        return getRecord(count - 1);
    }
    [[nodiscard]] std::span<const std::uint32_t> getNewestWords() const noexcept {
        return getWords(count - 1);
    }

    [[nodiscard]] std::optional<std::size_t> find(std::uint64_t step) const noexcept;

    // Returns the states of a time in steps, with at most `reach` steps past the newest state. The timeline must hold a state.
    [[nodiscard]] View view(double step, double reach) const noexcept;

  private:
    static constexpr std::size_t kFirstCapacity = 4;

    [[nodiscard]] std::size_t getSlot(std::size_t index) const noexcept {
        return (first + index) % records.size();
    }

    // Returns the count of states up to the step.
    [[nodiscard]] std::size_t countUntil(double step) const noexcept;
    void grow();

    std::size_t words;
    std::size_t capacity;
    std::vector<Record> records;
    std::vector<std::uint32_t> values;
    std::size_t first = 0;
    std::size_t count = 0;
};

} // namespace haylen::net
