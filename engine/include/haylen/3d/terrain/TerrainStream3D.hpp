#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainTiles3D.hpp"
#include "haylen/3d/terrain/TileSource3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

class TileSources3D;

// Loads the tiles of a large world around a viewer from a `TileSource3D`, which fills them on the workers of the task pool while the app goes on. The tile nearest to the viewer loads next, a tile that the viewer left behind while it loaded is dropped, and a tile that fails stays out until the viewer left it behind and comes back, while the others go on. The stream alone updates the tiles that it takes, whose component draws them as they come and go. Every call runs on the frame thread, and an update that changes no tile allocates nothing.
class TerrainStream3D final {
  public:
    // The most tiles that load at once, from 1 to `kMaxJobs`, which leaves the other workers to the rest of the app.
    struct Options {
        int maxJobs = 4;
    };

    // What happened to a tile: its ground stands, its source failed, or the viewer left behind a tile that stood or failed.
    enum class Event : std::uint8_t {
        Placed,
        Failed,
        Released,
    };

    // A tile with what happened to it and, for one that failed, the sentence that says why.
    struct Change {
        Event event = Event::Placed;
        TerrainTiles3D::Key key{};
        std::string_view error{};
    };

    static constexpr int kMaxJobs = 64;

    // Loads the tiles from an object. Throws `std::invalid_argument` without tiles or a source and for a count of jobs out of its range.
    TerrainStream3D(core::JobSystem& jobSystem, std::shared_ptr<TerrainTiles3D> streamed, std::shared_ptr<TileSource3D> filler, const Options& options);

    // Loads the tiles from the source that answers for a name in the sources, which outlive the stream. A source that leaves takes no tile with it: the tiles that stand stay, and the others wait until a source of the name is there again. Throws as the other constructor does and for a name that no source has yet.
    TerrainStream3D(core::JobSystem& jobSystem, std::shared_ptr<TerrainTiles3D> streamed, const TileSources3D& known, std::string name, const Options& options);

    TerrainStream3D(const TerrainStream3D&) = delete;
    TerrainStream3D& operator=(const TerrainStream3D&) = delete;

    // Lets go of the tiles far behind the viewer and starts to load those that it came near. Throws as `TerrainTiles3D::update` does and `std::logic_error` for a stream that was destroyed.
    void update(math::Vec3 viewer);

    // Ends the stream. The tiles that stand stay with the `TerrainTiles3D`, and those that load are dropped.
    void destroy() noexcept;

    // Ends with the stream.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    [[nodiscard]] const std::shared_ptr<TerrainTiles3D>& getTiles() const noexcept {
        return tiles;
    }

    // The tiles near the viewer that did not arrive yet, without those that failed, such as for a loading screen that waits for 0.
    [[nodiscard]] std::size_t getPendingCount() const noexcept {
        return loads.size();
    }

    // Tells what happened to each tile, between frames or during `update`.
    core::Signal<const Change&> changed;

  private:
    // A tile that did not arrive yet, with the number of the job that loads it, or 0 before one does.
    struct Load {
        TerrainTiles3D::Key key{};
        std::uint64_t job = 0;
    };

    static void check(const std::shared_ptr<TerrainTiles3D>& streamed, const Options& options);

    // The source that fills the next tile, or null while none answers for the name.
    [[nodiscard]] std::shared_ptr<TileSource3D> findSource() const;

    // Starts to load the tiles nearest to the viewer until as many jobs run as may.
    void startJobs();
    void start(Load& load, std::shared_ptr<TileSource3D> filler);
    void finish(std::uint64_t job, const std::shared_ptr<TileSource3D>& filler, core::Result<std::shared_ptr<Terrain3D>> result);

    core::JobSystem& jobs;
    std::shared_ptr<TerrainTiles3D> tiles;
    std::shared_ptr<TileSource3D> source;
    const TileSources3D* sources = nullptr;
    std::string sourceName;
    int maxJobs;
    int running = 0;
    std::uint64_t lastJob = 0;
    math::Vec3 place{};
    std::vector<Load> loads;
    core::LifetimeSource lifetime;
};

} // namespace haylen::terrain3d

namespace haylen::core {

template <> struct EnumNames<haylen::terrain3d::TerrainStream3D::Event> : EnumTable<haylen::terrain3d::TerrainStream3D::Event> {
    static constexpr std::array<Entry, 3> kNames{{{"placed", Value::Placed}, {"failed", Value::Failed}, {"released", Value::Released}}};
};

} // namespace haylen::core
