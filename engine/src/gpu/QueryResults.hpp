#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The occlusion queries of a set, as every device keeps them: the frame that ran each query last, the queries that each frame in flight ran, and what the GPU found for each query in the last frame that it finished.
class QueryResults final {
  public:
    // Throws `ContractError` of the rule `Query` for a device without `Capabilities::occlusionQueries` and for a count below 1 or above `Device::kMaxQueries`.
    static void check(const Device::QuerySetDesc& desc, const Device::Capabilities& capabilities);

    // The frames are how many of them a device has in flight at once.
    QueryResults(int count, std::size_t frames);

    [[nodiscard]] int getCount() const noexcept {
        return static_cast<int>(queries.size());
    }

    // Takes the query for the frame with the number, counted from 1. Throws `ContractError` of the rule `Query` for a query outside the set and for one that the frame ran already.
    void take(int index, std::uint64_t frame);

    // Notes that the frame in the slot runs the query, whose answer the device then hands over with `collect`.
    void run(std::size_t slot, int index);

    [[nodiscard]] std::span<const std::uint32_t> getRun(std::size_t slot) const noexcept {
        return slots[slot];
    }

    // Keeps the answers of the queries that the frame of the slot ran, which the GPU finished, and frees the slot. The function `read` takes the index of a query and returns whether any sample of its draws passed, or nothing for a query without an answer, which keeps the one it had.
    template <typename Read> void collect(std::size_t slot, const Read& read) {
        for (const std::uint32_t index : slots[slot]) {
            const std::optional<bool> visible = read(index);
            queries[index].visible = visible ? visible : queries[index].visible;
        }

        slots[slot].clear();
    }

    // Gives up the queries that the frame of the slot ran, which keep the answers of the frames before it.
    void drop(std::size_t slot) noexcept {
        slots[slot].clear();
    }

    // Throws `ContractError` of the rule `Query` for a query outside the set.
    [[nodiscard]] std::optional<bool> getResult(int index) const;

  private:
    struct Query {
        std::uint64_t lastFrame = 0;
        std::optional<bool> visible;
    };

    void requireInside(int index) const;

    std::vector<Query> queries;
    std::vector<std::vector<std::uint32_t>> slots;
};

} // namespace haylen::gpu
