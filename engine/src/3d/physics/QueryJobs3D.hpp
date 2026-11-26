#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>

namespace haylen::physics3d {

// The chunks of a batch of queries that a world runs in the background, on the workers of the job system and, once something must change the world, on the thread that changes it. A thread touches the queries only after it claimed a chunk, and the thread that ends the last chunk calls the end of the batch once.
class QueryJobs3D final {
  public:
    using Chunk = std::function<void(std::size_t begin, std::size_t end)>;
    using End = std::function<void()>;

    QueryJobs3D(std::size_t itemCount, std::size_t chunkItems, Chunk chunk, End end);

    QueryJobs3D(const QueryJobs3D&) = delete;
    QueryJobs3D& operator=(const QueryJobs3D&) = delete;

    // Claims and runs chunks until none is left.
    void run();

    // Runs the chunks that no thread claimed yet and waits for those that other threads run, so nothing of the batch reads the world once it returns.
    void finish();

    // Tells whether every chunk ended.
    [[nodiscard]] bool isDone();

  private:
    std::size_t count = 0;
    std::size_t chunkSize = 1;
    std::size_t chunkCount = 0;
    Chunk body;
    End ending;
    std::atomic<std::size_t> nextChunk = 0;
    std::size_t finishedChunks = 0;
    std::mutex mutex;
    std::condition_variable finished;
};

} // namespace haylen::physics3d
