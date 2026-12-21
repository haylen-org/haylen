#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace haylen::gpu {

// The objects that a device let go of, which wait for the frames that may still use them before the device releases them. Each entry waits for the frame it names, and the device releases the entries of the frames that the GPU finished, in the order they were retired. Every object that the device makes holds its room in the queue from the moment it is made until it is retired, so a destroy never allocates. Each device names its own entry, such as an object of its graphics API.
template <typename Entry> class RetireQueue final {
  public:
    // The room of the objects that the device makes, which they keep once their owner holds them and give back otherwise, so an object that fails to be made leaves the queue as it was.
    class Hold final {
      public:
        Hold(RetireQueue& owner, std::size_t count) : queue(&owner), rooms(count) {
            owner.grow(count);
        }

        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;

        ~Hold() {
            if (queue != nullptr) {
                queue->forgo(rooms);
            }
        }

        void keep() noexcept {
            queue = nullptr;
        }

      private:
        RetireQueue* queue;
        std::size_t rooms;
    };

    // Holds the room of objects before the device makes them.
    [[nodiscard]] Hold hold(std::size_t count = 1) {
        return Hold(*this, count);
    }

    // Gives back the room of objects that leave without the queue, such as objects that their pool frees itself.
    void forgo(std::size_t count = 1) noexcept {
        held -= std::min(held, count);
    }

    // Queues the entry until the GPU finished the frame, in the room that its object held.
    void retire(Entry entry, std::uint64_t frame) noexcept {
        forgo();
        entries.emplace_back(frame, std::move(entry));
    }

    // Hands the entries of the frames up to the completed one to the release of the device, which ends what they hold.
    template <typename Release> void release(std::uint64_t completed, Release&& releaseEntry) {
        const auto finished = std::ranges::find_if(entries, [completed](const auto& entry) { return entry.first > completed; });
        for (auto entry = entries.begin(); entry != finished; ++entry) {
            releaseEntry(entry->second);
        }

        entries.erase(entries.begin(), finished);
    }

    // Hands every entry to the release of the device, once the GPU finished all of its work.
    template <typename Release> void clear(Release&& releaseEntry) {
        for (auto& entry : entries) {
            releaseEntry(entry.second);
        }

        entries.clear();
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

  private:
    void grow(std::size_t count) {
        const std::size_t needed = entries.size() + held + count;
        if (entries.capacity() < needed) {
            entries.reserve(std::max(needed, entries.capacity() * 2));
        }

        held += count;
    }

    std::vector<std::pair<std::uint64_t, Entry>> entries;
    std::size_t held = 0;
};

} // namespace haylen::gpu
