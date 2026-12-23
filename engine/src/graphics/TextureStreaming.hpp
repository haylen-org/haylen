#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "graphics/TextureStream.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureImage.hpp"

namespace haylen::graphics {

class TextureResource;

// Loads the mip levels of the streamed textures that the frames ask for and lets go of them once the budget runs out. The image of a texture holds only the levels that are loaded, so a change of them makes a new image, which takes the place of the old one between frames under the same handle of the texture, while the old one goes to the graveyard.
class TextureStreaming final {
  public:
    explicit TextureStreaming(core::JobSystem& system) noexcept : jobs(system) {}

    // Follows a texture made of the small levels of a stream, which then reads as the whole texture of the file.
    void add(const std::shared_ptr<TextureResource>& texture, std::shared_ptr<const TextureStream> stream);

    // Ends the streaming of a texture whose image another one replaces.
    void remove(TextureResource& texture) noexcept;

    // Gives a texture that took the image of another one what the other streams.
    void move(TextureResource& from, const std::shared_ptr<TextureResource>& to);

    // Takes the levels that arrived and, after a frame that drew, plans the ones that the textures hold from what the frame asked for.
    void update(Device& device, bool drew);

    // Drops the levels of the textures that the last frame did not draw to the small ones at once, or those of every texture, and keeps the textures to half of the memory they held for a while.
    void release(Device& device, bool every);

    void setBudget(std::size_t bytes) noexcept;
    [[nodiscard]] Device::TextureStreamingStats getStats() const noexcept;

    // Whether levels are on their way or arrived in the last update, so the next frame draws something new.
    [[nodiscard]] bool isBusy() const noexcept {
        return busy;
    }

  private:
    // A streamed texture, whose places count the starts of its stream from the whole texture down to the small levels.
    struct Entry {
        std::weak_ptr<TextureResource> texture;
        std::shared_ptr<const TextureStream> stream;
        std::size_t held = 0;
        std::size_t wanted = 0;
        std::size_t target = 0;
        std::uint64_t seen = 0;

        // The load under way, if any, the offset whose bytes it waits for on a platform whose reads cannot wait, and the levels that it brought. A load whose number is not this one brings levels that nobody wants anymore.
        std::optional<std::size_t> coming{};
        std::optional<std::uint64_t> waitingAt{};
        std::optional<TextureImage> arrived{};
        std::uint32_t load = 0;
        bool failed = false;
    };

    // The bytes of an image that another one replaced, and the update that did, since the frames that the GPU still runs read it.
    struct Leaving {
        std::size_t bytes = 0;
        std::uint64_t update = 0;
    };

    // The bytes that a read brought, or the offset whose bytes had not arrived.
    struct Read {
        std::vector<std::uint8_t> bytes{};
        std::optional<std::uint64_t> waitingAt{};
    };

    // The most loads under way at once and the bytes that one frame hands to the GPU at most, past the first texture.
    static constexpr std::size_t kMaxLoads = 4;
    static constexpr std::size_t kUploadBytes = std::size_t{32} * 1024 * 1024;

    // How many updates an image counts for after it left, the frame that records and the two that a GPU device keeps in flight.
    static constexpr std::uint64_t kLeavingUpdates = 3;

    // How far the size on the screen goes past the edge of a level before the smaller one is enough, as a share of a level, so a texture at the edge never goes back and forth.
    static constexpr float kMargin = 0.15F;

    static constexpr double kMegabyte = 1024.0 * 1024.0;

    // How long the textures keep to half of the memory after a warning of the system.
    static constexpr std::chrono::seconds kCaution{30};

    [[nodiscard]] static std::size_t getBytes(const Entry& entry, std::size_t place) noexcept;
    [[nodiscard]] static std::size_t getSmall(const Entry& entry) noexcept;

    // Whether textures of the bytes in all leave room for the next level of the largest one, about a quarter of its bytes, since the old image and the new one both live while one replaces the other.
    [[nodiscard]] static bool fits(std::size_t total, std::size_t largest, std::size_t limit) noexcept {
        return total + largest / 3 <= limit;
    }
    [[nodiscard]] static std::size_t findWanted(const Entry& entry, float pixels) noexcept;
    [[nodiscard]] std::size_t getLimit() const noexcept;
    [[nodiscard]] std::size_t countHeld() const noexcept;
    [[nodiscard]] std::size_t countLoads() const noexcept;

    void readAsks();
    void plan();
    void shrinkLargest(std::size_t total, std::size_t limit);
    void dropLevels(Device& device, std::size_t limit);
    void startLoads(Device& device);
    void takeArrived(Device& device);
    void read(const std::shared_ptr<Entry>& entry);
    void decode(const std::shared_ptr<Entry>& entry, std::uint32_t load, std::vector<std::uint8_t> bytes);
    static void fail(Entry& entry, const std::string& error);
    static void dropLoad(Entry& entry) noexcept;

    // Gives the texture an image of the levels, which start at the place.
    void show(Device& device, Entry& entry, const TextureImage& levels, std::size_t place);

    core::JobSystem& jobs;
    std::vector<std::shared_ptr<Entry>> entries;

    // The entries in the order that the plan takes levels from them, whose room stays from frame to frame.
    std::vector<Entry*> order;
    std::vector<Leaving> leaving;
    std::size_t budget = Device::kTextureBudget;
    std::size_t caution = 0;
    std::chrono::steady_clock::time_point cautionEnd{};
    std::uint64_t frame = 0;
    std::uint64_t updates = 0;
    bool busy = false;
    bool told = false;

    // The last member, so the loads under way let go before anything they reach.
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics
