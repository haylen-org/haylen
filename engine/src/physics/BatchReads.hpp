#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::physics {

// The batches of rays that a world of a dimension casts in the background, on the workers of the job system and, once something must change the world, on the frame thread. The workers hold the rays and their hits alone, and what the app asked to hear stays with the frame thread, since a completion may hold values of a script that only that thread lets go of.
template <typename Batch> class BatchReads final {
  public:
    using Chunk = std::function<void(Batch& batch, std::size_t begin, std::size_t end)>;

    explicit BatchReads(core::JobSystem& system) : jobs(system) {}

    BatchReads(const BatchReads&) = delete;
    BatchReads& operator=(const BatchReads&) = delete;

    // Runs the chunk over every ray of the batch on the workers, and calls the completion on the frame thread after the last one, unless the owner ended by then.
    void add(const std::shared_ptr<Batch>& batch, std::size_t chunkSize, Chunk chunk, std::function<void()> completion, core::Lifetime owner) {
        dropAnswered();
        batch->casting = true;
        auto answer = std::make_shared<Answer>(Answer{.batch = batch, .completion = std::move(completion), .owner = std::move(owner)});
        if (batch->size() == 0) {
            post(std::move(answer));
            return;
        }

        const auto cast = std::make_shared<Cast>(jobs, batch, chunkSize, std::move(chunk), answer);
        reads.push_back({.cast = cast, .answer = std::move(answer)});
        const std::size_t workers = std::min(jobs.getWorkerCount(), cast->getChunkCount());
        for (std::size_t worker = 0; worker < workers; ++worker) {
            jobs.schedule([cast] { cast->run(); });
        }
    }

    // Runs the chunks that no worker claimed yet and waits for the others, so nothing reads the world once it returns, while the app hears of its hits in a later frame.
    void finish() {
        for (const Read& read : reads) {
            read.cast->finish();
        }

        dropAnswered();
    }

    // Finishes every batch before the world goes, whose completions the frame thread still calls.
    void end() {
        finish();
        for (Read& read : reads) {
            post(std::move(read.answer));
        }

        reads.clear();
    }

    // Visits every batch whose hits the app has not heard of yet.
    template <typename Visitor> void forEachWaiting(const Visitor& visit) const {
        for (const Read& read : reads) {
            if (read.answer->isWaiting()) {
                visit(*read.answer->batch);
            }
        }
    }

  private:
    // What the app hears once its batch is cast, which only the frame thread touches.
    struct Answer {
        std::shared_ptr<Batch> batch;
        std::function<void()> completion;
        core::Lifetime owner;

        [[nodiscard]] bool isWaiting() const noexcept {
            return batch != nullptr;
        }

        void deliver() {
            if (!isWaiting()) {
                return;
            }

            std::exchange(batch, nullptr)->casting = false;
            const std::function<void()> heard = std::exchange(completion, nullptr);
            if (!owner.isEnded()) {
                heard();
            }
        }
    };

    // The chunks of one batch. A thread touches the rays only after it claimed a chunk, and the thread that ends the last chunk sends for the answer.
    class Cast final {
      public:
        Cast(core::JobSystem& system, std::shared_ptr<Batch> batch, std::size_t raysOfChunk, Chunk chunk, std::weak_ptr<Answer> waiting) : jobs(system), rays(std::move(batch)), chunkSize(std::max<std::size_t>(1, raysOfChunk)), chunkCount((rays->size() + chunkSize - 1) / chunkSize), body(std::move(chunk)), answer(std::move(waiting)) {}

        [[nodiscard]] std::size_t getChunkCount() const noexcept {
            return chunkCount;
        }

        // Claims and runs chunks until none is left.
        void run() {
            for (std::size_t chunk = nextChunk.fetch_add(1); chunk < chunkCount; chunk = nextChunk.fetch_add(1)) {
                const std::size_t begin = chunk * chunkSize;
                body(*rays, begin, std::min(rays->size(), begin + chunkSize));

                std::unique_lock lock(mutex);
                ++finishedChunks;
                if (finishedChunks < chunkCount) {
                    continue;
                }

                lock.unlock();
                finished.notify_all();
                sendForAnswer();
            }
        }

        void finish() {
            run();
            std::unique_lock lock(mutex);
            finished.wait(lock, [this] { return finishedChunks == chunkCount; });
        }

      private:
        // The answer locks on the frame thread alone, so a worker never holds the last reference to it.
        void sendForAnswer() {
            // clang-format off
            jobs.postToFrame([waiting = answer] {
                if (const std::shared_ptr<Answer> held = waiting.lock()) {
                    held->deliver();
                }
            });
            // clang-format on
        }

        core::JobSystem& jobs;
        std::shared_ptr<Batch> rays;
        std::size_t chunkSize = 1;
        std::size_t chunkCount = 0;
        Chunk body;
        std::weak_ptr<Answer> answer;
        std::atomic<std::size_t> nextChunk = 0;
        std::size_t finishedChunks = 0;
        std::mutex mutex;
        std::condition_variable finished;
    };

    struct Read {
        std::shared_ptr<Cast> cast;
        std::shared_ptr<Answer> answer;
    };

    void post(std::shared_ptr<Answer> answer) {
        jobs.postToFrame([held = std::move(answer)] { held->deliver(); });
    }

    void dropAnswered() {
        std::erase_if(reads, [](const Read& read) { return !read.answer->isWaiting(); });
    }

    core::JobSystem& jobs;
    std::vector<Read> reads;
};

} // namespace haylen::physics
