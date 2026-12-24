#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <tuple>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// Finds the regions of images that share a pixel by walking them from the top row down, so many small regions, such as the glyphs that an atlas takes in one frame, cost about as much as sorting them. The storage stays from use to use, so a sweep that repeats allocates nothing.
class RegionSweep final {
  public:
    // The mip level and layer of the image that a region lies in. Only regions of one place share pixels.
    struct Place {
        std::uint64_t image;
        int mipLevel;
        int layer;

        friend constexpr auto operator<=>(const Place&, const Place&) = default;
    };

    struct Entry {
        Place place{};
        Device::Region region{};

        // The count of the regions that joined before this one.
        std::size_t index = 0;
    };

    void clear() noexcept {
        entries.clear();
    }

    void add(Device::Region region, Place place = {}) {
        entries.push_back({.place = place, .region = region, .index = entries.size()});
    }

    // Returns the index of a region that shares a pixel with another one, or nothing when every pixel belongs to one region at most. The regions are then in the order of their rows in `getEntries`.
    [[nodiscard]] std::optional<std::size_t> findOverlap() {
        sort();
        columns.clear();
        const Entry* above = nullptr;
        for (const Entry& entry : entries) {
            if (above != nullptr && above->place != entry.place) {
                columns.clear();
            }

            if (!takeColumns(entry.region)) {
                return entry.index;
            }

            above = &entry;
        }

        return std::nullopt;
    }

    [[nodiscard]] const std::vector<Entry>& getEntries() const noexcept {
        return entries;
    }

  private:
    [[nodiscard]] static constexpr int getRight(Device::Region region) noexcept {
        return region.x + region.width;
    }

    [[nodiscard]] static constexpr int getBottom(Device::Region region) noexcept {
        return region.y + region.height;
    }

    void sort() {
        // clang-format off
        const auto isAbove = [](const Entry& left, const Entry& right) {
            return std::tie(left.place, left.region.y, left.region.x) < std::tie(right.place, right.region.y, right.region.x);
        };
        // clang-format on
        if (!std::ranges::is_sorted(entries, isAbove)) {
            std::ranges::sort(entries, isAbove);
        }
    }

    // Puts a region among the ones that the sweep keeps by their columns, in place of those that end above it, and tells whether none of them reaches its rows. The kept regions share no column, so the ones that share columns with the new one lie next to each other.
    [[nodiscard]] bool takeColumns(Device::Region region) {
        const auto first = std::ranges::upper_bound(columns, region.x, {}, &RegionSweep::getRight);
        auto last = first;
        for (; last != columns.end() && last->x < getRight(region); ++last) {
            if (getBottom(*last) > region.y) {
                return false;
            }
        }

        if (first == last) {
            columns.insert(first, region);
            return true;
        }

        *first = region;
        columns.erase(std::next(first), last);
        return true;
    }

    std::vector<Entry> entries;
    std::vector<Device::Region> columns;
};

} // namespace haylen::gpu
