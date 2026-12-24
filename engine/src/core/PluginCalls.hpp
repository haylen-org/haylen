#pragma once

#include <atomic>
#include <concepts>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// The calls that workers run inside an object that a plugin added to a registry, such as a decoder of images, which the plugin may free as soon as its entry left. The registry closes the calls when the entry leaves, by its removal or the end of its owner: no new call reaches the object from then on, and `close` returns once the calls that already ran ended, so nothing touches the object after the plugin has the control back. A call counts itself with one atomic number, so it neither locks nor allocates. The frame thread, which alone closes them, counts none of its own calls, since a plugin that ends its entry inside one of them would wait for itself.
class PluginCalls final {
    class Call;

  public:
    // A wait of a worker for something that only the frame thread brings, such as the bytes of a file of the network, which the close of a call that the worker is inside of wakes, since the frame thread waits for that call meanwhile. It is made before the mutex locks and goes after it unlocks.
    class Wait final {
      public:
        Wait(std::mutex& lock, std::condition_variable& condition);
        ~Wait();

        Wait(const Wait&) = delete;
        Wait& operator=(const Wait&) = delete;

        // Whether the object of a plugin that a call around the wait runs in left, so nothing waits for it any longer.
        [[nodiscard]] bool isOver() const noexcept;

      private:
        friend class PluginCalls;

        void wake() const;

        std::mutex& mutex;
        std::condition_variable& changed;
        const Call* innermost;
    };

    // The noun names the object at the start of the sentence of a refused call, such as "The decoder of images of a plugin".
    explicit PluginCalls(std::string objectNoun) noexcept : noun(std::move(objectNoun)) {}

    PluginCalls(const PluginCalls&) = delete;
    PluginCalls& operator=(const PluginCalls&) = delete;

    // Refuses every call from now on, wakes the waits inside the calls that run and returns once those calls ended.
    void close() noexcept;

    [[nodiscard]] bool isClosed() const noexcept {
        return (state.load(std::memory_order_acquire) & kClosed) != 0;
    }

    // Runs a call inside the object. Throws `ContractError` with `HAYLEN_RESULT_STALE` and the sentence that the object left for a call after `close`, and in place of the failure of a call that `close` cut short.
    template <std::invocable Work> auto run(Work&& work) {
        const Call call(*this);
        try {
            return work();
        } catch (const ContractError&) {
            if (isClosed()) {
                throw makeRefusal();
            }

            throw;
        }
    }

    // Asks the object a question, such as whether it reads a file, which an object that left before or during the call answers with `false`.
    template <std::predicate Question> [[nodiscard]] bool ask(Question&& question) {
        try {
            return run(std::forward<Question>(question));
        } catch (const ContractError&) {
            if (isClosed()) {
                return false;
            }

            throw;
        }
    }

  private:
    // One call that runs, which its scope counts, inside the call of another object that the thread runs already, if any.
    class Call final {
      public:
        explicit Call(PluginCalls& entered);
        ~Call();

        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;

      private:
        friend class Wait;

        PluginCalls* counted = nullptr;
        const Call* outer = nullptr;
    };

    // The highest bit tells that the calls are closed, and the others count the calls that workers run.
    static constexpr std::uint32_t kClosed = 1U << 31U;

    // The innermost call that the thread is inside of.
    static thread_local const Call* current;

    void leave() noexcept;
    [[nodiscard]] ContractError makeRefusal() const;

    std::string noun;
    std::atomic<std::uint32_t> state = 0;
    std::mutex waitsMutex;
    std::vector<const Wait*> waits;
};

} // namespace haylen::core
