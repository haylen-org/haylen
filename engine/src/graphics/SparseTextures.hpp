#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "graphics/SparseTexture.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

class ResourceGraveyard;
class StreamedTexture;
class Streaming;

// The tiles of the sparse textures of a device, which share one pool of half of the streaming budget. The pool comes with the first surface that asks for tiles and counts as pages of the streaming. The tiles that a frame asked for load, those of small levels first, and a full pool takes back the tiles that no frame asked for the longest, and then the larger levels, so what the frame draws at once never trades tiles back and forth.
class SparseTextures final {
  public:
    explicit SparseTextures(core::JobSystem& system) noexcept : jobs(system) {}

    // Follows the sparse side of a streamed texture until the texture lets go of it.
    void add(const std::shared_ptr<StreamedTexture>& texture);

    // Queues the tiles that arrived for the next frame and, after a frame that drew, plans the ones that it asked for. The frame thread calls it between frames.
    void update(gpu::Device& gpu, const std::shared_ptr<ResourceGraveyard>& graveyard, Streaming& streaming, bool drew);

    // Gives the tiles that wait their memory, takes back the ones that leave, and adds the pixels that arrived to the writes of the frame, which stay until `finish`. Returns their bytes.
    std::size_t gather(gpu::Device& gpu, std::vector<gpu::Device::ImageWrite>& writes);
    void finish() noexcept;

    // Lets go of every tile and of the pool. The textures start again from their small levels once a surface asks for them.
    void release(gpu::Device& gpu, Streaming& streaming);

    // Whether a surface of the last frame that drew asked for tiles.
    [[nodiscard]] bool isDrawn() const noexcept {
        return drawn;
    }

    // Whether tiles are on their way or wait for a frame.
    [[nodiscard]] bool isBusy() const noexcept {
        return !loads.empty() || isQueued();
    }

  private:
    // Tiles of one row of a level that load together, or the tail.
    struct Load {
        enum class State : std::uint8_t {
            Loading,
            Arrived,
            Failed,
        };

        // The texture that waits for the load, empty once it took the pixels, and the one that the workers read through.
        std::shared_ptr<SparseTexture> texture;
        std::shared_ptr<const SparseTexture> source{};
        bool tail = false;
        int level = 0;
        int row = 0;
        std::vector<std::size_t> tiles{};
        std::vector<std::uint8_t> stored{};
        std::vector<SparseTexture::Pixels> pixels{};
        std::string error{};
        State state = State::Loading;
    };

    struct Entry {
        std::weak_ptr<StreamedTexture> owner;
        std::shared_ptr<SparseTexture> texture;
        bool asked = false;
    };

    // A tile that a frame asked for and that is not there, or one that may give its memory up.
    struct Candidate {
        SparseTexture* texture = nullptr;
        std::size_t entry = 0;
        std::size_t tile = 0;
        TextureTiles::Tile place{};
        std::uint64_t seen = 0;
    };

    // The pixels of a tile that arrived, which its texture keeps alive with its image until the frame wrote them.
    struct Sending {
        std::shared_ptr<SparseTexture> texture;
        std::vector<SparseTexture::Pixels> pixels{};
    };

    // The fewest tiles of a pool, the most loads at once and the tiles that one frame hands to the GPU, past which the next one goes on.
    static constexpr int kFewestTiles = 64;
    static constexpr std::size_t kMaxLoads = 8;
    static constexpr std::size_t kFrameTiles = 128;

    [[nodiscard]] bool isQueued() const noexcept {
        return !bindings.empty() || !sending.empty();
    }
    [[nodiscard]] static int findCapacity(const Streaming& streaming) noexcept;

    void dropEnded();
    void fitPool(gpu::Device& gpu, Streaming& streaming);
    bool takeAsks();

    // Makes the pool once the levels of the streaming left it room, and returns whether it is there.
    bool openPool(gpu::Device& gpu, Streaming& streaming);
    void takeArrived();
    void showArrived(Load& load);
    void noteChange(const SparseTexture& texture) const;
    void failLoad(Load& load);
    void loadTails(gpu::Device& gpu, const std::shared_ptr<ResourceGraveyard>& graveyard);
    void loadTiles();
    [[nodiscard]] static bool isSameRow(const Candidate& left, const Candidate& right) noexcept;

    // Takes a tile back for one of the level, and returns false when every tile that is there matters more.
    [[nodiscard]] bool makeRoom(int level);
    void listVictims();
    void start(std::shared_ptr<Load> load);
    void decode(const std::shared_ptr<Load>& load);
    void tellFull();

    core::JobSystem& jobs;
    std::vector<Entry> entries;
    std::vector<std::shared_ptr<Load>> loads;
    gpu::Device::TilePool pool{};
    int capacity = 0;
    int taken = 0;
    std::size_t pages = 0;
    std::uint64_t frame = 0;
    bool drawn = false;
    bool full = false;
    bool told = false;

    // What the next frame hands to the GPU device.
    std::vector<gpu::Device::TileBinding> bindings;
    std::vector<Sending> sending;

    // The lists of a plan, whose room stays from frame to frame.
    std::vector<Candidate> wanted;
    std::vector<Candidate> victims;
    std::size_t nextVictim = 0;
    bool listed = false;

    // The last member, so the loads under way let go before anything they reach.
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics
