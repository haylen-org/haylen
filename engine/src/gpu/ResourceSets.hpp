#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The sets of storage buffers, storage images, textures and samplers that a graphics API binds together, kept by the layout they follow and the resources they hold, so a frame that binds what an earlier frame bound makes nothing. A resource that goes is only marked here, which allocates nothing, since no lookup names it again, and the device lets go of the sets of all of them in one pass over the sets once a frame, so the end of a scene costs the same for one resource as for thousands. `Set` is what the device keeps of a set of its graphics API.
template <typename Set> class ResourceSets final {
  public:
    // The kinds of resources, whose ids count apart.
    enum class Kind : std::uint8_t {
        Buffer,
        Image,
        Sampler,
    };

    // The handle of a layout with the ids of the storage buffers, images, samplers and storage images in the slots that the layout reads, with 0 in the others, and the mip level of each storage image.
    struct Key {
        std::uint64_t layout = 0;
        std::array<std::uint64_t, Device::kMaxStorageBuffers> buffers{};
        std::array<std::uint64_t, Device::kMaxTextures> images{};
        std::array<std::uint64_t, Device::kMaxSamplers> samplers{};
        std::array<std::uint64_t, Device::kMaxStorageImages> storageImages{};
        std::array<int, Device::kMaxStorageImages> storageLevels{};

        friend bool operator==(const Key&, const Key&) = default;
    };

    // Returns the set of the key, which the frame uses, or null when there is none.
    [[nodiscard]] const Set* find(const Key& key, std::uint64_t frame) noexcept {
        const auto found = sets.find(key);
        if (found == sets.end()) {
            return nullptr;
        }

        found->second.used = frame;
        return &found->second.set;
    }

    // Keeps a set, or nothing of it when the memory runs out.
    void add(const Key& key, const Set& set, std::uint64_t frame) {
        try {
            forEachResource(key, [this](Kind kind, std::uint64_t id) { getHolders(kind).try_emplace(id); });
            sets.emplace(key, Entry{.set = set, .used = frame});
        } catch (...) {
            forEachResource(key, [this](Kind kind, std::uint64_t id) { dropUnheld(kind, id); });
            throw;
        }

        forEachResource(key, [this](Kind kind, std::uint64_t id) { ++getHolders(kind).find(id)->second.sets; });
    }

    // Marks a resource that goes, whose sets leave at the next pass. One that no set holds costs nothing.
    void forget(Kind kind, std::uint64_t id) noexcept {
        Holders& resources = getHolders(kind);
        const auto found = resources.find(id);
        if (found == resources.end()) {
            return;
        }

        found->second.gone = true;
        anyGone = true;
    }

    // Hands every set that holds a resource that went to the release of the device, once a frame.
    template <typename Release> void collect(Release&& release) {
        if (!anyGone) {
            return;
        }

        erase([this](const Key& key, std::uint64_t) { return holdsGone(key); }, release);
        anyGone = false;
    }

    // Hands every set whose last frame matches to the release of the device.
    template <typename Matches, typename Release> void releaseUnused(Matches&& matches, Release&& release) {
        erase([&matches](const Key&, std::uint64_t used) { return matches(used); }, release);
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return sets.size();
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return sets.bucket_count();
    }

  private:
    struct Entry {
        Set set{};
        std::uint64_t used = 0;
    };

    // How many sets hold a resource, and whether it went.
    struct Holder {
        std::size_t sets = 0;
        bool gone = false;
    };

    using Holders = std::unordered_map<std::uint64_t, Holder>;

    struct KeyHash {
        [[nodiscard]] std::size_t operator()(const Key& key) const noexcept {
            core::Fnv1a<std::uint64_t> hash;
            hash.mix(key.layout);
            for (const std::uint64_t id : key.buffers) {
                hash.mix(id);
            }

            for (const std::uint64_t id : key.images) {
                hash.mix(id);
            }

            for (std::size_t slot = 0; slot < key.storageImages.size(); ++slot) {
                hash.mix(key.storageImages[slot]);
                hash.mix(static_cast<std::uint64_t>(key.storageLevels[slot]));
            }

            for (const std::uint64_t id : key.samplers) {
                hash.mix(id);
            }

            const std::uint64_t value = hash.getValue();
            return static_cast<std::size_t>(value ^ (value >> 32));
        }
    };

    [[nodiscard]] Holders& getHolders(Kind kind) noexcept {
        return holders[static_cast<std::size_t>(kind)];
    }

    // Visits each resource of a key once for each slot that holds it.
    template <typename Visit> static void forEachResource(const Key& key, Visit&& visit) {
        visitSlots(key.buffers, Kind::Buffer, visit);
        visitSlots(key.images, Kind::Image, visit);
        visitSlots(key.storageImages, Kind::Image, visit);
        visitSlots(key.samplers, Kind::Sampler, visit);
    }

    template <std::size_t Size, typename Visit> static void visitSlots(const std::array<std::uint64_t, Size>& ids, Kind kind, Visit& visit) {
        for (const std::uint64_t id : ids) {
            if (id != 0) {
                visit(kind, id);
            }
        }
    }

    [[nodiscard]] bool holdsGone(const Key& key) {
        bool gone = false;
        forEachResource(key, [this, &gone](Kind kind, std::uint64_t id) { gone = gone || getHolders(kind).find(id)->second.gone; });
        return gone;
    }

    void dropUnheld(Kind kind, std::uint64_t id) noexcept {
        Holders& resources = getHolders(kind);
        const auto found = resources.find(id);
        if (found != resources.end() && found->second.sets == 0) {
            resources.erase(found);
        }
    }

    void letGo(const Key& key) noexcept {
        // clang-format off
        forEachResource(key, [this](Kind kind, std::uint64_t id) {
            --getHolders(kind).find(id)->second.sets;
            dropUnheld(kind, id);
        });
        // clang-format on
    }

    template <typename Matches, typename Release> void erase(Matches&& matches, Release&& release) {
        for (auto entry = sets.begin(); entry != sets.end();) {
            if (!matches(entry->first, entry->second.used)) {
                ++entry;
                continue;
            }

            release(entry->second.set);
            letGo(entry->first);
            entry = sets.erase(entry);
        }
    }

    std::unordered_map<Key, Entry, KeyHash> sets;
    std::array<Holders, 3> holders;
    bool anyGone = false;
};

} // namespace haylen::gpu
