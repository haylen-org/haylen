#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// Type-safe multicast callback. Slots run by descending priority and then in connection order. Slots may connect and disconnect while the signal emits: a slot disconnected by an earlier one is skipped, and a slot connected during an emit is first called by the next one. Emitting allocates nothing.
template <typename... Args> class Signal final {
  public:
    using Slot = std::function<void(Args...)>;

    struct Options {
        int priority = 0;

        // Disconnects the slot right before its first call.
        bool once = false;

        // Disconnects the slot once the lifetime of its owner ended, before it would be called again.
        Lifetime owner{};

        // Delivers every call through this queue at the end of the frame instead of during the emit, with copies of the arguments. The slot is skipped when it disconnects before the queue runs.
        FrameQueue* queue = nullptr;
    };

    Signal() : state(std::make_shared<State>()) {}
    ~Signal() {
        clear();
    }

    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;

    Connection connect(Slot slot) {
        return connect(std::move(slot), Options{});
    }

    Connection connect(Slot slot, Options options) {
        if (!slot) {
            throw std::invalid_argument("A signal slot needs a function.");
        }

        if (options.queue != nullptr) {
            slot = deferTo(*options.queue, std::move(slot), options.once);
        }

        auto entry = std::make_shared<Entry>();
        entry->slot = std::move(slot);
        entry->priority = options.priority;
        entry->once = options.once;
        entry->owner = std::move(options.owner);
        entry->signal = state;

        // Slots connected during an emit wait outside the list the emit walks.
        std::vector<std::shared_ptr<Entry>>& destination = state->emitting > 0 ? state->added : state->entries;
        insertByPriority(destination, entry);
        return Connection(std::weak_ptr<Connection::Link>(entry));
    }

    void emit(Args... args) {
        deliver(nullptr, args...);
    }

    // Calls every slot even when one of them throws an exception of the standard library, and rethrows the first one once the last slot ran, so a slot that fails never keeps the others from hearing a fact.
    void emitToAll(Args... args) {
        std::exception_ptr failure;
        deliver(&failure, args...);
        if (failure) {
            std::rethrow_exception(failure);
        }
    }

    // Blocks every slot until unblocked. A blocked signal still counts its emits.
    void setBlocked(bool value) noexcept {
        state->blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept {
        return state->blocked;
    }

    void clear() noexcept {
        for (auto* list : {&state->entries, &state->added}) {
            for (const std::shared_ptr<Entry>& entry : *list) {
                entry->connected = false;
            }
        }

        state->added.clear();

        if (state->emitting == 0) {
            state->entries.clear();
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        const auto live = [](const std::shared_ptr<Entry>& entry) { return entry->connected; };
        const auto listed = std::count_if(state->entries.begin(), state->entries.end(), live);
        const auto added = std::count_if(state->added.begin(), state->added.end(), live);
        return static_cast<std::size_t>(listed + added);
    }
    [[nodiscard]] bool empty() const noexcept {
        return size() == 0;
    }

    // Counts every emit since the signal was created, blocked ones included.
    [[nodiscard]] std::uint64_t getEmissionCount() const noexcept {
        return state->emissions;
    }

    // Counts connected slots whose owner already ended, which the next emit removes.
    [[nodiscard]] std::size_t getStaleCount() const noexcept {
        const auto stale = [](const std::shared_ptr<Entry>& entry) { return entry->connected && entry->owner.isEnded(); };
        return static_cast<std::size_t>(std::count_if(state->entries.begin(), state->entries.end(), stale));
    }

  private:
    struct State;

    // Walks the slots, and keeps the first failure in `failure` instead of stopping, when it is given.
    void deliver(std::exception_ptr* failure, Args... args) {
        State& current = *state;
        ++current.emissions;

        if (current.blocked) {
            return;
        }

        // The list is walked by index up to its size when the emit started, and it only shrinks once the outermost emit ends.
        const EmitGuard guard(state);
        const std::size_t count = current.entries.size();
        for (std::size_t index = 0; index < count; ++index) {
            Entry* entry = current.entries[index].get();
            if (!entry->connected || entry->blocked) {
                continue;
            }

            if (entry->owner.isEnded()) {
                entry->disconnect();
                continue;
            }

            if (entry->once) {
                entry->disconnect();
            }

            if (failure == nullptr) {
                entry->slot(args...);
                continue;
            }

            try {
                entry->slot(args...);
            } catch (const std::exception&) {
                if (!*failure) {
                    *failure = std::current_exception();
                }
            }
        }
    }

    struct Entry final : Connection::Link {
        Slot slot;
        Lifetime owner;
        std::weak_ptr<State> signal;
        int priority = 0;
        bool once = false;
        bool blocked = false;
        bool connected = true;

        void disconnect() override {
            if (!connected) {
                return;
            }

            connected = false;

            if (const std::shared_ptr<State> owning = signal.lock()) {
                owning->compact();
            }
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !signal.expired();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    struct State {
        std::vector<std::shared_ptr<Entry>> entries;
        std::vector<std::shared_ptr<Entry>> added;
        std::uint64_t emissions = 0;
        int emitting = 0;
        bool blocked = false;

        // Removes disconnected slots and merges the slots connected during emits, unless an emit is still walking the list.
        void compact() {
            if (emitting > 0) {
                return;
            }

            // The slots that leave go only once the list is whole again, since one that owns a connection of the same signal disconnects it as it goes.
            const auto kept = std::stable_partition(entries.begin(), entries.end(), [](const std::shared_ptr<Entry>& entry) { return entry->connected; });
            std::vector<std::shared_ptr<Entry>> removed(std::make_move_iterator(kept), std::make_move_iterator(entries.end()));
            entries.erase(kept, entries.end());

            for (std::shared_ptr<Entry>& entry : std::exchange(added, {})) {
                if (entry->connected) {
                    insertByPriority(entries, std::move(entry));
                }
            }
        }
    };

    class EmitGuard final {
      public:
        explicit EmitGuard(std::shared_ptr<State> value) : guarded(std::move(value)) {
            ++guarded->emitting;
        }
        ~EmitGuard() {
            --guarded->emitting;
            guarded->compact();
        }

        EmitGuard(const EmitGuard&) = delete;
        EmitGuard& operator=(const EmitGuard&) = delete;

      private:
        std::shared_ptr<State> guarded;
    };

    // The arguments are inspected only where a slot is deferred, since a class may hold a signal of itself while it is not complete yet.
    static consteval bool hasCopyableArguments() {
        return (std::is_copy_constructible_v<std::decay_t<Args>> && ...) && !((std::is_lvalue_reference_v<Args> && !std::is_const_v<std::remove_reference_t<Args>>) || ...);
    }

    static void insertByPriority(std::vector<std::shared_ptr<Entry>>& list, std::shared_ptr<Entry> entry) {
        const auto position = std::find_if(list.begin(), list.end(), [&entry](const std::shared_ptr<Entry>& existing) { return existing->priority < entry->priority; });
        list.insert(position, std::move(entry));
    }

    // A once slot disconnects as it is called, so its queued call keeps it alive, while the queued calls of other slots are skipped once they disconnected.
    static Slot deferTo([[maybe_unused]] FrameQueue& queue, [[maybe_unused]] Slot slot, [[maybe_unused]] bool once) {
        if constexpr (hasCopyableArguments()) {
            // clang-format off
            return [&queue, shared = std::make_shared<Slot>(std::move(slot)), once](Args... args) {
                queue.post([weak = std::weak_ptr<Slot>(shared), held = once ? shared : nullptr, values = std::make_tuple(std::decay_t<Args>(args)...)] {
                    if (const std::shared_ptr<Slot> target = weak.lock()) {
                        std::apply(*target, values);
                    }
                });
            };
            // clang-format on
        } else {
            throw std::logic_error("This signal passes arguments by mutable reference, so it cannot deliver them later.");
        }
    }

    std::shared_ptr<State> state;
};

} // namespace haylen::core
