#include "haylen/3d/terrain/TerrainStream3D.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/3d/terrain/TileSources3D.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::terrain3d {

TerrainStream3D::TerrainStream3D(core::JobSystem& jobSystem, std::shared_ptr<TerrainTiles3D> streamed, std::shared_ptr<TileSource3D> filler, const Options& options) : jobs(jobSystem), tiles(std::move(streamed)), source(std::move(filler)), maxJobs(options.maxJobs) {
    check(tiles, options);
    if (!source) {
        throw std::invalid_argument("A stream of terrain tiles needs the source that fills its tiles.");
    }
}

TerrainStream3D::TerrainStream3D(core::JobSystem& jobSystem, std::shared_ptr<TerrainTiles3D> streamed, const TileSources3D& known, std::string name, const Options& options) : jobs(jobSystem), tiles(std::move(streamed)), sources(&known), sourceName(std::move(name)), maxJobs(options.maxJobs) {
    check(tiles, options);
    if (!findSource()) {
        throw std::invalid_argument(std::format("No source of terrain tiles is named \"{}\". Add the plugin that brings it to \"plugins\" in \"haylen.json\".", sourceName));
    }
}

void TerrainStream3D::check(const std::shared_ptr<TerrainTiles3D>& streamed, const Options& options) {
    if (!streamed) {
        throw std::invalid_argument("A stream of terrain tiles needs the tiles that it loads.");
    }

    if (options.maxJobs < 1 || options.maxJobs > kMaxJobs) {
        throw std::invalid_argument(std::format("The \"maxJobs\" of a stream of terrain tiles is from 1 to {}.", kMaxJobs));
    }
}

void TerrainStream3D::update(math::Vec3 viewer) {
    if (lifetime.isEnded()) {
        throw std::logic_error("The stream of terrain tiles was destroyed. Make a new one to load tiles again.");
    }

    const TerrainTiles3D::Changes& changes = tiles->update(viewer);
    place = viewer;
    std::vector<TerrainTiles3D::Key> left;
    for (const TerrainTiles3D::Key key : changes.released) {
        if (std::erase_if(loads, [key](const Load& load) { return load.key == key; }) == 0) {
            left.push_back(key);
        }
    }

    for (const TerrainTiles3D::Key key : changes.wanted) {
        loads.push_back({.key = key});
    }

    startJobs();

    // A listener may update or end the stream, so the list of the tiles belongs to this call.
    const core::Lifetime alive = getLifetime();
    for (const TerrainTiles3D::Key key : left) {
        if (alive.isEnded()) {
            return;
        }

        changed.emit({.event = Event::Released, .key = key});
    }
}

void TerrainStream3D::destroy() noexcept {
    lifetime.end();
    loads.clear();
}

std::shared_ptr<TileSource3D> TerrainStream3D::findSource() const {
    return sources != nullptr ? sources->find(sourceName) : source;
}

void TerrainStream3D::startJobs() {
    const Terrain3D::Options& tile = tiles->getOptions().tile;
    while (running < maxJobs) {
        Load* nearest = nullptr;
        float shortest = std::numeric_limits<float>::infinity();
        for (Load& load : loads) {
            if (load.job != 0) {
                continue;
            }

            const float x = tile.position.x + (static_cast<float>(load.key.column) + 0.5F) * tile.size - place.x;
            const float z = tile.position.z + (static_cast<float>(load.key.row) + 0.5F) * tile.size - place.z;
            const float distance = x * x + z * z;
            if (nearest == nullptr || distance < shortest) {
                nearest = &load;
                shortest = distance;
            }
        }

        if (nearest == nullptr) {
            return;
        }

        std::shared_ptr<TileSource3D> filler = findSource();
        if (!filler) {
            return;
        }

        start(*nearest, std::move(filler));
    }
}

void TerrainStream3D::start(Load& load, std::shared_ptr<TileSource3D> filler) {
    load.job = ++lastJob;
    ++running;
    const Terrain3D::Options options = tiles->makeTileOptions(load.key);

    // clang-format off
    static_cast<void>(jobs.run([filler, options, key = load.key] {
        auto terrain = std::make_shared<Terrain3D>(options);
        filler->fill(key, *terrain);
        return terrain;
    }, [this, filler, job = load.job](core::Result<std::shared_ptr<Terrain3D>> result) {
        finish(job, filler, std::move(result));
    }, {.owner = lifetime.getLifetime()}));
    // clang-format on
}

// A tile that was let go has no load any longer, even one that the viewer came back to, which loads anew.
void TerrainStream3D::finish(std::uint64_t job, const std::shared_ptr<TileSource3D>& filler, core::Result<std::shared_ptr<Terrain3D>> result) {
    --running;
    const auto load = std::ranges::find(loads, job, &Load::job);
    if (load == loads.end()) {
        startJobs();
        return;
    }

    // A source that left refuses its tiles, which wait for the next source of the name.
    if (!result.isOk() && findSource() != filler) {
        load->job = 0;
        startJobs();
        return;
    }

    const TerrainTiles3D::Key key = load->key;
    loads.erase(load);
    const bool wanted = tiles->isWanted(key);
    std::string error;
    if (!result.isOk()) {
        error = std::move(result).getFailure().message;
    } else if (wanted) {
        try {
            tiles->place(key, std::move(result).getValue());
        } catch (const std::invalid_argument& refusal) {
            error = refusal.what();
        }
    }

    startJobs();
    if (!wanted) {
        return;
    }

    if (error.empty()) {
        changed.emit({.event = Event::Placed, .key = key});
        return;
    }

    core::Log::warning("The terrain tile at column {} and row {} did not load, so its ground is missing until the viewer comes back to it. {}", key.column, key.row, error);
    changed.emit({.event = Event::Failed, .key = key, .error = error});
}

} // namespace haylen::terrain3d
