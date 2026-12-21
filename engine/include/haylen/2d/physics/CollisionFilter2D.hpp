#pragma once

#include <cstdint>

namespace haylen::physics2d {

// Who a body or a child of a compound collides with. Two parts collide when the category of each one shares a bit with the mask of the other, so up to 32 categories exist. The group decides before both: parts that share a positive group always collide, and parts that share a negative group never do, such as the limbs of one ragdoll.
struct CollisionFilter2D {
    std::uint32_t category = 1;
    std::uint32_t mask = ~std::uint32_t{0};
    int group = 0;

    [[nodiscard]] bool canCollide(const CollisionFilter2D& other) const noexcept {
        if (group != 0 && group == other.group) {
            return group > 0;
        }

        return (category & other.mask) != 0 && (other.category & mask) != 0;
    }

    // Tells whether a query with this filter finds a part with the other one, by the category of the part and the mask of the query alone.
    [[nodiscard]] bool canFind(const CollisionFilter2D& other) const noexcept {
        return (other.category & mask) != 0;
    }

    [[nodiscard]] friend bool operator==(const CollisionFilter2D&, const CollisionFilter2D&) noexcept = default;
};

} // namespace haylen::physics2d
