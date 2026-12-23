#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

#include "content/ShardSet.hpp"
#include "content/crypto/Digest.hpp"
#include "content/format/Catalog.hpp"

namespace haylen::content {

// The chunks that open readers of the content found gone from the device after their file loaded, such as the ranges that a page let go of from its memory and the records that the system removed, which the content manager brings back while the readers wait. Readers ask on any thread.
class LostChunks final {
  public:
    struct Request {
        std::shared_ptr<const ShardSet> shards;
        std::vector<Catalog::Chunk> chunks;
    };

    // What brings a request back, which a reader calls on its own thread, so it only hands the work on. Without it nothing brings a chunk back.
    using Bring = std::function<void(Request)>;
    void setBring(Bring value);

    // Asks for the chunks that are not on their way yet, and returns false when nothing brings one of them back.
    [[nodiscard]] bool ask(const std::shared_ptr<const ShardSet>& shards, std::span<const Catalog::Chunk> chunks);

    // Ends a request whose chunks are on the device again, which may leave it once more, and one whose chunks never come back.
    void finish(const Request& request);
    void refuse(const Request& request);

  private:
    enum class State : std::uint8_t {
        OnTheWay,
        Refused,
    };

    std::mutex mutex;
    Bring bring;

    std::map<Digest, State> states;
};

} // namespace haylen::content
