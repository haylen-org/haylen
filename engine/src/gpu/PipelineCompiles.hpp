#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu {

// The pipelines that a device compiles on the queue that their descriptions name, for a graphics API whose calls compile a pipeline on the thread that makes them. A device outlives the engines whose queues compile for it, so it keeps what its compilations share: each one lands with its state or the sentence of its failure when the frame thread asks, one whose queue stopped before it started lands with neither, and closing waits for the ones that run and lets go of the ones that wait, so neither a compilation nor anything that it holds, such as a root signature of Direct3D 12, reaches a device that ended. The subject names what a compilation is for, such as the handle of its pipeline, and the state is what it makes, such as an object of the graphics API.
template <typename Subject, typename State> class PipelineCompiles final {
  public:
    struct Compiled {
        Subject subject;
        std::optional<State> state{};
        std::string error{};
    };

    PipelineCompiles() = default;
    // The states that no `land` handed over go with the device too, since the tickets that a queue still holds keep the shared state.
    ~PipelineCompiles() {
        close();
        std::vector<Compiled> left;
        const std::scoped_lock lock(shared->mutex);
        left.swap(shared->ended);
    }

    PipelineCompiles(const PipelineCompiles&) = delete;
    PipelineCompiles& operator=(const PipelineCompiles&) = delete;

    // Runs the work, which returns the state or throws, on the queue. The work owns what it reads besides the objects of the device, which outlive it.
    template <typename Work> void start(core::SerialQueue& queue, Subject subject, Work work) {
        std::uint64_t number = 0;
        {
            const std::scoped_lock lock(shared->mutex);
            number = ++shared->numbers;
            if (!shared->closed) {
                shared->waiting.emplace(number, std::make_unique<HeldCompilation<Work>>(std::move(work)));
            }
        }

        queue.post([ticket = Ticket(shared, number, std::move(subject))]() mutable { ticket.run(); });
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

    // Lets go of the compilations that wait, starts no further one and returns once the ones that run ended, which a last `land` then hands over.
    void close() noexcept {
        Waiting dropped;
        std::unique_lock lock(shared->mutex);
        shared->closed = true;
        dropped.swap(shared->waiting);
        shared->idle.wait(lock, [this] { return shared->running == 0; });
    }

  private:
    // What a compilation runs with all that it holds, whatever its type.
    class Compilation {
      public:
        Compilation() = default;
        Compilation(const Compilation&) = delete;
        Compilation& operator=(const Compilation&) = delete;
        virtual ~Compilation() = default;

        [[nodiscard]] virtual State make() = 0;
    };

    template <typename Work> class HeldCompilation final : public Compilation {
      public:
        explicit HeldCompilation(Work held) : work(std::move(held)) {}

        [[nodiscard]] State make() override {
            return work();
        }

      private:
        Work work;
    };

    // The compilations that no queue started, by the numbers of their tickets.
    using Waiting = std::unordered_map<std::uint64_t, std::unique_ptr<Compilation>>;

    struct Shared {
        std::mutex mutex;
        std::condition_variable idle;
        std::vector<Compiled> ended;
        Waiting waiting;
        std::uint64_t numbers = 0;
        std::size_t running = 0;
        bool closed = false;
    };

    // The place of one compilation in its queue, which holds the ticket until it ran or let go of it, and never the compilation, since a queue lets go of a job after the job ended.
    class Ticket final {
      public:
        Ticket(std::shared_ptr<Shared> owner, std::uint64_t place, Subject compiled) : shared(std::move(owner)), number(place), subject(std::move(compiled)) {}
        Ticket(Ticket&&) noexcept = default;
        Ticket& operator=(Ticket&&) = delete;

        ~Ticket() {
            if (shared) {
                typename Waiting::node_type dropped;
                const std::scoped_lock lock(shared->mutex);
                dropped = shared->waiting.extract(number);
                shared->ended.push_back({.subject = std::move(subject)});
            }
        }

        void run() {
            typename Waiting::node_type started;
            {
                const std::scoped_lock lock(shared->mutex);
                started = shared->waiting.extract(number);
                if (started.empty()) {
                    return;
                }

                ++shared->running;
            }

            Compiled compiled{.subject = std::move(subject)};
            try {
                compiled.state = started.mapped()->make();
            } catch (...) {
                compiled.error = core::Failure::from(std::current_exception()).message;
            }

            // What the compilation holds goes before it counts as ended, since the device may go right after.
            started = {};

            // The device may end as soon as the last compilation that runs does, so the shared state stays until the lock is gone.
            const std::shared_ptr<Shared> ending = std::exchange(shared, nullptr);
            const std::scoped_lock lock(ending->mutex);
            ending->ended.push_back(std::move(compiled));
            --ending->running;
            ending->idle.notify_all();
        }

      private:
        std::shared_ptr<Shared> shared;
        std::uint64_t number = 0;
        Subject subject;
    };

    std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    std::vector<Compiled> landing;
};

} // namespace haylen::gpu
