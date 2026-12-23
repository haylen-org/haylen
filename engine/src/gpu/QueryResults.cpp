#include "gpu/QueryResults.hpp"

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

void QueryResults::check(const Device::QuerySetDesc& desc, const Device::Capabilities& capabilities) {
    if (!capabilities.occlusionQueries || desc.count < 1 || desc.count > Device::kMaxQueries) {
        throw ContractError(ContractError::Rule::Query);
    }
}

// Every frame runs a query at most once, so the room for all of them keeps the frames from allocating.
QueryResults::QueryResults(int count, std::size_t frames) : queries(static_cast<std::size_t>(count)), slots(frames) {
    for (std::vector<std::uint32_t>& slot : slots) {
        slot.reserve(queries.size());
    }
}

void QueryResults::take(int index, std::uint64_t frame) {
    requireInside(index);

    Query& query = queries[static_cast<std::size_t>(index)];
    if (query.lastFrame == frame) {
        throw ContractError(ContractError::Rule::Query);
    }

    query.lastFrame = frame;
}

void QueryResults::run(std::size_t slot, int index) {
    slots[slot].push_back(static_cast<std::uint32_t>(index));
}

std::optional<bool> QueryResults::getResult(int index) const {
    requireInside(index);
    return queries[static_cast<std::size_t>(index)].visible;
}

void QueryResults::requireInside(int index) const {
    if (index < 0 || index >= getCount()) {
        throw ContractError(ContractError::Rule::Query);
    }
}

} // namespace haylen::gpu
