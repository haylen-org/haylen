#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/StreamedResource.hpp"

namespace haylen::graphics {

// Loads the levels of the streamed textures and meshes that the frames ask for and lets go of them once the budget runs out.
class Streaming final {
  public:
    explicit Streaming(core::JobSystem& system) noexcept : jobs(system) {}

    // Follows a resource that shows its smallest start.
    void add(std::shared_ptr<StreamedResource> resource);

    // Takes the levels that arrived and, after a frame that drew, plans the ones that the resources hold from what the frame asked for.
    void update(Device& device, bool drew);

    // Drops the levels of the resources that the last frame did not draw to the smallest start at once, or those of every resource, and keeps them to half of the memory they held for a while.
    void release(Device& device, bool every);

    // Brings every resource back to its smallest start once a GPU device replaced a lost one, and lets go of the loads that were on their way.
    void restore(Device& device);

    void setBudget(std::size_t bytes) noexcept;
    [[nodiscard]] std::size_t getLimit() const noexcept;

    void holdPages(std::size_t bytes) noexcept {
        pages += bytes;
    }
    void releasePages(std::size_t bytes) noexcept {
        pages -= bytes;
    }
    [[nodiscard]] Device::StreamingStats getStats() const noexcept;

    // Whether levels are being read or arrived in the last update, so the next frame draws something new. Levels whose bytes have to come from elsewhere first ask for no frame.
    [[nodiscard]] bool isBusy() const noexcept {
        return busy;
    }

    // Whether a resource waits for the smallest start that its file brings back after the GPU device was lost.
    [[nodiscard]] bool isRestoring() const noexcept;

  private:
    // A streamed resource, whose places count its starts from the whole one down to the smallest.
    struct Entry {
        std::shared_ptr<StreamedResource> resource;
        std::size_t held = 0;
        std::size_t wanted = 0;
        std::size_t target = 0;
        std::uint64_t seen = 0;

        // Keeps the resource alive while an update or a release works on it, since the last handle of it may go on any thread.
        std::shared_ptr<const void> alive{};

        // The start on its way, if any, with its load, the offset whose bytes it waits for, and whether its levels arrived. A job whose load is not this one brings levels that nobody wants anymore.
        std::optional<std::size_t> coming{};
        std::shared_ptr<StreamedResource::Load> load{};
        std::optional<std::uint64_t> waitingAt{};
        bool arrived = false;

        // How many loads failed since the last one that arrived, and whether the entry pauses until the time to load again, keeping what it holds meanwhile. An entry whose smallest start a new GPU device still lacks holds nothing that draws.
        int failures = 0;
        bool paused = false;
        std::chrono::steady_clock::time_point pauseEnd{};
        bool missing = false;
    };

    // The bytes of the levels that others replaced, and the update that did, since the frames that the GPU still runs read them.
    struct Leaving {
        std::size_t bytes = 0;
        std::uint64_t update = 0;
    };

    // The most loads that read or decode at once and the bytes that one frame hands to the GPU at most, past the first resource.
    static constexpr std::size_t kMaxLoads = 4;
    static constexpr std::size_t kUploadBytes = std::size_t{32} * 1024 * 1024;

    // How many updates replaced levels count for after they left, the frame that records and the two that a GPU device keeps in flight.
    static constexpr std::uint64_t kLeavingUpdates = 3;

    static constexpr double kMegabyte = 1024.0 * 1024.0;

    // The pause after a load that failed, which doubles with each failure that follows, up to the longest one.
    static constexpr std::chrono::milliseconds kFirstPause{250};
    static constexpr std::chrono::milliseconds kLongestPause{64'000};

    // How long the resources keep to half of the memory after a warning of the system.
    static constexpr std::chrono::seconds kCaution{30};

    [[nodiscard]] static std::size_t getBytes(const Entry& entry, std::size_t place) noexcept;
    [[nodiscard]] static std::size_t getSmallest(const Entry& entry) noexcept;

    // Whether the start that the entry holds loads again, since the GPU device that held it was lost.
    [[nodiscard]] static bool isRestoring(const Entry& entry) noexcept {
        return entry.coming == entry.held;
    }

    // The room that an entry needs besides its target while its next smaller start gives way to it, since both live then.
    [[nodiscard]] static std::size_t getRoom(const Entry& entry) noexcept;

    // What the pages leave to the levels.
    [[nodiscard]] std::size_t getLevelLimit() const noexcept;
    [[nodiscard]] std::size_t countHeld() const noexcept;
    [[nodiscard]] std::size_t countLoads() const noexcept;

    // Holds every resource, and ends the streaming of those whose last handle went.
    void holdAll();
    void letGo() noexcept;

    void readAsks();
    void plan();
    void shrinkLargest(std::size_t total, std::size_t limit);
    void dropLevels(Device& device, std::size_t limit);
    void startLoads(Device& device);
    void takeArrived(Device& device);
    void resumeReads();

    // Lets the entries whose pause ended load again, and returns whether one did, which asks for a frame that plans its load.
    [[nodiscard]] bool endPauses() noexcept;
    void read(const std::shared_ptr<Entry>& entry);
    void decode(const std::shared_ptr<Entry>& entry);
    static void fail(Entry& entry, const std::string& error);
    static void dropLoad(Entry& entry) noexcept;
    void showSmallest(Device& device, Entry& entry);
    void leave(const Entry& entry);

    core::JobSystem& jobs;
    std::vector<std::shared_ptr<Entry>> entries;

    // The entries in the order that the plan takes levels from them, whose room stays from frame to frame.
    std::vector<Entry*> order;
    std::vector<Leaving> leaving;
    std::size_t budget = Device::kStreamingBudget;
    std::size_t caution = 0;
    std::size_t pages = 0;
    std::chrono::steady_clock::time_point cautionEnd{};
    std::uint64_t frame = 0;
    std::uint64_t updates = 0;
    bool busy = false;
    bool told = false;

    // The last member, so the loads under way let go before anything they reach.
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics
