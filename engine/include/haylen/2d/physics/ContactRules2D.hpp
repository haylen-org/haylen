#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"

namespace haylen::physics2d {

// The rules that a 2D world applies to every contact on the threads of its steps, described by data, so a script sets them as well as C++: pairs of categories and pairs of groups whose bodies never touch, which pass through each other where their filters would let them collide, and the friction and restitution of the contacts of a category or of a pair of categories, such as ice that only the player slides on. They read the filters of the bodies, never those of the children of a compound.
struct ContactRules2D {
    // Bodies whose categories share a bit with `first` never touch bodies whose categories share a bit with `second`, in either order.
    struct IgnoredCategories {
        std::uint32_t first = 0;
        std::uint32_t second = 0;
    };

    // Bodies of the group `first` never touch bodies of the group `second`, in either order.
    struct IgnoredGroups {
        int first = 0;
        int second = 0;
    };

    // A contact between a body whose categories share a bit with `first` and a body whose categories share a bit with `second`, in either order, takes the friction and the restitution that the rule gives instead of those that the bodies combine. A rule that leaves out `second` matches every body, and a later rule that matches the same contact wins for the values it gives.
    struct Material {
        std::uint32_t first = 0;
        std::uint32_t second = ~std::uint32_t{0};
        std::optional<float> friction{};
        std::optional<float> restitution{};
    };

    std::vector<IgnoredCategories> ignoredCategories{};
    std::vector<IgnoredGroups> ignoredGroups{};
    std::vector<Material> materials{};

    [[nodiscard]] bool empty() const noexcept {
        return ignoredCategories.empty() && ignoredGroups.empty() && materials.empty();
    }

    // Throws `std::invalid_argument` with a sentence that names the rule for a rule without categories or groups, a material that gives no value, and a friction or restitution that is negative or not finite.
    void validate() const;

    [[nodiscard]] bool ignores(const CollisionFilter2D& first, const CollisionFilter2D& second) const noexcept;
    void adjust(const CollisionFilter2D& first, const CollisionFilter2D& second, ContactListener2D::Settings& settings) const noexcept;

  private:
    // Tells whether the categories of two bodies hold the two sides of a rule, in either order.
    [[nodiscard]] static bool matches(std::uint32_t first, std::uint32_t second, std::uint32_t one, std::uint32_t other) noexcept;
};

} // namespace haylen::physics2d
