#pragma once

#include <condition_variable>
#include <cstddef>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu {

// The pipelines that a device compiles on the queue that their descriptions name, for a graphics API whose calls compile a pipeline on the thread that makes them. A device outlives the engines whose queues compile for it, so it keeps what its compilations share: each one lands with its state or the sentence of its failure when the frame thread asks, one whose queue stopped before it started lands with neither, and closing waits for the ones that run and starts none after, so no compilation reaches a device that ended. The subject names what a compilation is for, such as the handle of its pipeline, and the state is what it makes, such as an object of the graphics API.
template <typename Subject, typename State> class PipelineCompiles final {
  public:
    struct Compiled {
        Subject subject;
        std::optional<State> state{};
        std::string error{};
    };

    PipelineCompiles() = default;
    ~PipelineCompiles() {
        close();
    }

    PipelineCompiles(const PipelineCompiles&) = delete;
    PipelineCompiles& operator=(const PipelineCompiles&) = delete;

    // Runs the work, which returns the state or throws, on the queue. The work owns what it reads besides the objects of the device, which outlive it.
    template <typename Work> void start(core::SerialQueue& queue, Subject subject, Work work) {
        queue.post([ticket = Ticket(shared, std::move(subject)), work = std::move(work)]() mutable { ticket.run(work); });
    }

    // Hands every compilation that ended since the last call to the device, on the frame thread.
    template <typename Receive> void land(Receive&& receive) {
        {
            const std::scoped_lock lock(shared->mutex);
            landing.swap(shared->ended);
        }

        for (Compiled& compiled : landing) {
            receive(compiled);
        }

        landing.clear();
    }

    // Starts no further compilation and returns once the ones that run ended, which a last `land` then hands over.
    void close() noexcept {
        std::unique_lock lock(shared->mutex);
        shared->closed = true;
        shared->idle.wait(lock, [this] { return shared->running == 0; });
    }

  private:
    struct Shared {
        std::mutex mutex;
        std::condition_variable idle;
        std::vector<Compiled> ended;
        std::size_t running = 0;
        bool closed = false;
    };

    // One compilation, which its queue holds until it ran or let go of it.
    class Ticket final {
      public:
        Ticket(std::shared_ptr<Shared> owner, Subject compiled) : shared(std::move(owner)), subject(std::move(compiled)) {}
        Ticket(Ticket&&) noexcept = default;
        Ticket& operator=(Ticket&&) = delete;

        ~Ticket() {
            if (shared) {
                const std::scoped_lock lock(shared->mutex);
                shared->ended.push_back({.subject = std::move(subject)});
            }
        }

        template <typename Work> void run(Work& work) {
            {
                const std::scoped_lock lock(shared->mutex);
                if (shared->closed) {
                    return;
                }

                ++shared->running;
            }

            Compiled compiled{.subject = std::move(subject)};
            try {
                compiled.state = work();
            } catch (...) {
                compiled.error = core::Failure::from(std::current_exception()).message;
            }

            // The device may end as soon as the last compilation that runs does, so the shared state stays until the lock is gone.
            const std::shared_ptr<Shared> ending = std::exchange(shared, nullptr);
            const std::scoped_lock lock(ending->mutex);
            ending->ended.push_back(std::move(compiled));
            --ending->running;
            ending->idle.notify_all();
        }

      private:
        std::shared_ptr<Shared> shared;
        Subject subject;
    };

    std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    std::vector<Compiled> landing;
};

} // namespace haylen::gpu
