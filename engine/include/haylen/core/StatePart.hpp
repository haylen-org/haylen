#pragma once

#include <cstdint>
#include <format>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"

namespace haylen::core {

// The part of the snapshots that keeps the state of one object by step, for an object that copies its state into a `State` with `save(State&) const`, takes it back with `restore(const State&)` and hashes its current state with `computeStateHash() const`, such as a timer scheduler or a world of physics. The part reuses the states of the steps that the snapshots discarded, so it allocates nothing once every state grew to its size. The object outlives the part.
template <typename Subject, typename State = typename Subject::State> class StatePart : public SnapshotPartProvider {
  public:
    explicit StatePart(Subject& value) noexcept : subject(value) {}

    std::uint64_t save(std::uint64_t step) override {
        subject.save(take(step));
        return subject.computeStateHash();
    }

    void restore(std::uint64_t step) override {
        for (const Entry& entry : entries) {
            if (entry.used && entry.step == step) {
                subject.restore(entry.state);
                return;
            }
        }

        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The part of the snapshots keeps no state of the step {}.", step));
    }

    void discard(std::uint64_t before) noexcept override {
        for (Entry& entry : entries) {
            entry.used = entry.used && entry.step >= before;
        }
    }

  private:
    struct Entry {
        std::uint64_t step = 0;
        State state{};
        bool used = false;
    };

    // Returns the state of the step, which a second save of the step overwrites, or the state of a discarded step that the step takes over.
    State& take(std::uint64_t step) {
        Entry* spare = nullptr;
        for (Entry& entry : entries) {
            if (entry.used && entry.step == step) {
                return entry.state;
            }

            if (!entry.used && spare == nullptr) {
                spare = &entry;
            }
        }

        if (spare == nullptr) {
            spare = &entries.emplace_back();
        }

        spare->step = step;
        spare->used = true;
        return spare->state;
    }

    Subject& subject;
    std::vector<Entry> entries;
};

} // namespace haylen::core
