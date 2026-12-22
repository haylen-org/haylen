#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <stop_token>
#include <thread>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ExecutorProvider.hpp"
#include "haylen/core/JobsClient.hpp"

namespace haylen::test {

// The executor of a process with one thread of its own, as a plugin of the process provides `haylen.core.Executor`: the thread runs the turns of both pools in the order they came and releases each one after it, and once the executor goes it releases the turns that are left without running them. It outlives the job systems that post to it.
class ThreadExecutor final : public core::ExecutorProvider {
  public:
    // The threads that the executor reports for each pool, more than it runs, as an executor of more threads would.
    static constexpr std::uint32_t kWorkers = 3;

    ThreadExecutor();

    [[nodiscard]] std::uint32_t getWorkerCount(core::JobsClient::Pool pool) noexcept override;
    void post(core::JobsClient::Pool pool, HaylenCallback turn) override;

    [[nodiscard]] std::thread::id getThread() const noexcept {
        return worker.get_id();
    }

    [[nodiscard]] std::size_t getPosted() const;
    [[nodiscard]] std::size_t getReleased() const;

  private:
    struct Turn {
        core::JobsClient::Pool pool{};
        HaylenCallback callback{};
    };

    void serve(const std::stop_token& stopping);
    void run(const Turn& turn);

    mutable std::mutex mutex;
    std::condition_variable_any changed;
    std::deque<Turn> waiting;
    std::size_t posted = 0;
    std::size_t released = 0;

    // Declared last, so the thread starts once the queue exists and stops before the queue goes.
    std::jthread worker;
};

} // namespace haylen::test
