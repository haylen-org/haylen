#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace haylen::navigation2d {

// Which areas of a navigation mesh a query may cross and what each one costs. A path through an area costs its length times the cost of the area, so a cost of 4 on `water` makes an agent walk four times as far around before it swims across. Every area costs 1 and none is excluded by default. Areas are the numbers that `NavMesh2D::getArea` gives their names.
class NavQueryFilter2D final {
  public:
    static constexpr std::size_t kAreaCount = 64;

    NavQueryFilter2D() noexcept;

    // Takes the cost of each of the 64 areas and the excluded areas, one bit for each area, such as the filter that a plugin hands over. Area 0 is excluded whatever they hold. Throws `std::invalid_argument` for a count of costs other than 64 or a cost that is not a finite number of at least 1.
    NavQueryFilter2D(std::span<const float> areaCosts, std::uint64_t excluded);

    // Throws `std::invalid_argument` for area 0, which is never walked, an area past 63 or a cost that is not a finite number of at least 1. A cost below 1 would let the search guess the rest of a path too long, so its paths would no longer be the cheapest.
    void setCost(std::uint8_t area, float cost);
    [[nodiscard]] float getCost(std::uint8_t area) const noexcept {
        return costs[area & 0x3FU];
    }

    // Throws `std::invalid_argument` for area 0 or an area past 63.
    void setExcluded(std::uint8_t area, bool excluded);
    [[nodiscard]] bool isExcluded(std::uint8_t area) const noexcept {
        return (excludedAreas & (std::uint64_t{1} << (area & 0x3FU))) != 0;
    }

    [[nodiscard]] const std::array<float, kAreaCount>& getCosts() const noexcept {
        return costs;
    }

    [[nodiscard]] std::uint64_t getExcludedAreas() const noexcept {
        return excludedAreas;
    }

    friend bool operator==(const NavQueryFilter2D&, const NavQueryFilter2D&) = default;

  private:
    static void requireArea(std::uint8_t area);

    std::array<float, kAreaCount> costs{};
    std::uint64_t excludedAreas = 1;
};

} // namespace haylen::navigation2d
