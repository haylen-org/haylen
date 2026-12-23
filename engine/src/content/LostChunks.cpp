#include "content/LostChunks.hpp"

#include <utility>

namespace haylen::content {

void LostChunks::setBring(Bring value) {
    const std::scoped_lock lock(mutex);
    bring = std::move(value);
}

// The call happens under the lock, so nothing reaches a content manager that took its function back.
bool LostChunks::ask(const std::shared_ptr<const ShardSet>& shards, std::span<const Catalog::Chunk> chunks) {
    const std::scoped_lock lock(mutex);
    if (!bring) {
        return false;
    }

    Request request{.shards = shards, .chunks = {}};
    for (const Catalog::Chunk& chunk : chunks) {
        const auto found = states.find(chunk.storedId);
        if (found == states.end()) {
            request.chunks.push_back(chunk);
        } else if (found->second == State::Refused) {
            return false;
        }
    }

    if (!request.chunks.empty()) {
        for (const Catalog::Chunk& chunk : request.chunks) {
            states.emplace(chunk.storedId, State::OnTheWay);
        }

        bring(std::move(request));
    }

    return true;
}

void LostChunks::finish(const Request& request) {
    const std::scoped_lock lock(mutex);
    for (const Catalog::Chunk& chunk : request.chunks) {
        states.erase(chunk.storedId);
    }
}

void LostChunks::refuse(const Request& request) {
    const std::scoped_lock lock(mutex);
    for (const Catalog::Chunk& chunk : request.chunks) {
        states.insert_or_assign(chunk.storedId, State::Refused);
    }
}

} // namespace haylen::content
