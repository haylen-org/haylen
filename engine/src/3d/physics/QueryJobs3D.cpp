#include "3d/physics/QueryJobs3D.hpp"

#include <algorithm>
#include <utility>

namespace haylen::physics3d {

QueryJobs3D::QueryJobs3D(std::size_t itemCount, std::size_t chunkItems, Chunk chunk, End end) : count(itemCount), chunkSize(std::max<std::size_t>(1, chunkItems)), body(std::move(chunk)), ending(std::move(end)) {
    chunkCount = (count + chunkSize - 1) / chunkSize;
}

void QueryJobs3D::run() {
    for (std::size_t chunk = nextChunk.fetch_add(1); chunk < chunkCount; chunk = nextChunk.fetch_add(1)) {
        const std::size_t begin = chunk * chunkSize;
        body(begin, std::min(count, begin + chunkSize));

        std::unique_lock lock(mutex);
        ++finishedChunks;
        if (finishedChunks < chunkCount) {
            continue;
        }

        lock.unlock();
        finished.notify_all();
        ending();
    }
}

bool QueryJobs3D::isDone() {
    const std::scoped_lock lock(mutex);
    return finishedChunks == chunkCount;
}

void QueryJobs3D::finish() {
    run();
    std::unique_lock lock(mutex);
    finished.wait(lock, [this] { return finishedChunks == chunkCount; });
}

} // namespace haylen::physics3d
