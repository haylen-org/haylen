#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/LodGroup3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// The groups of levels of detail of a render world, which holds one and reads and changes it through its own calls. A group shows the instances of one of its levels at a time, chosen by the share of the view that the whole group covers, such as the houses of a block up close and one joined mesh of the block from far away. An instance or a group is a member of at most one group.
class LodGroups3D final {
  public:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;

    // The most groups that draw one inside another.
    static constexpr std::uint32_t kMaxDepth = 8;

    struct Options {
        // The share of the narrower side of the view below which each level after the first shows, the largest first, as `MeshData3D::Lod::screenSize` gives it for the levels of a mesh. A group without any has one level, which puts all its members at one level of the group around it.
        std::vector<float> screenSizes;

        // The factor of the share of the view that the group covers, as the one of an instance.
        float lodBias = 1.0F;

        // The finest level that the group shows, however much of the view it covers, such as 1 while the parts of a place still load behind the mesh that stands for them.
        std::uint32_t minLodLevel = 0;

        // The sphere in the world whose share of the view picks the level. Without one, the group takes the sphere around the members of the finest level that it shows and that has any, which follows them as they move.
        std::optional<math::Sphere3D> bounds{};

        // The group that this one is a member of, and the level at which it shows there.
        LodGroup3D lodGroup{};
        std::uint32_t lodGroupLevel = 0;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // The group and the level that an instance is a member of, or no valid group.
    struct Membership {
        LodGroup3D group{};
        std::uint32_t level = 0;

        friend bool operator==(const Membership&, const Membership&) = default;
    };

    // A group with its options, its sphere, the level that the views drew last, and the slots of the instances and of the groups that are its members.
    struct Group {
        Options options{};
        math::Sphere3D bounds{};
        std::uint32_t generation = 1;
        std::uint32_t level = 0;
        std::uint32_t parent = kNone;
        bool used = false;
        bool moved = false;
        std::vector<std::uint32_t> instances;
        std::vector<std::uint32_t> groups;
    };

    // What an instance is in its group: the slot of the group, its level, its place among the members of the group, and whether the group shows another level, so the instance casts no shadow.
    struct Member {
        std::uint32_t group = kNone;
        std::uint32_t level = 0;
        std::uint32_t entry = 0;
        bool leftOut = false;
    };

    // Adds a group. Throws `std::invalid_argument` for screen sizes that do not fall from below 1 to above 0, a bias, a finest level or a sphere that is not valid, and a group that does not exist, has no such level or lies too deep.
    LodGroup3D add(const Options& options);

    // Removes a group, whose members then show as if they had none.
    void remove(LodGroup3D group);
    [[nodiscard]] bool contains(LodGroup3D group) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept {
        return count;
    }

    // Changes a group, checked as `add` checks it, and refuses to take away a level that has members and a group that is a member of itself.
    void set(LodGroup3D group, const Options& value);

    // Checks the screen sizes, the bias, the finest level and the sphere of a group, as `add` does.
    static void checkOptions(const Options& value);
    [[nodiscard]] const Group& get(LodGroup3D group) const;

    // Makes the instance of a slot a member of a group, or of none for a handle that is not valid.
    void join(std::uint32_t instance, const Membership& value);
    void leave(std::uint32_t instance) noexcept;
    void checkMembership(const Membership& value) const;
    [[nodiscard]] Membership getMembership(std::uint32_t instance) const noexcept;

    // Whether the instance of a slot shows up close, since it has no group or lies in the finest level that every group around it shows, which is what a ray meets.
    [[nodiscard]] bool isDetailed(std::uint32_t instance) const noexcept;

    // Notes that the bounds of the instance of a slot changed.
    void move(std::uint32_t instance) noexcept;

    // Moves the spheres of the groups to an origin moved by the offset.
    void shiftOrigin(const math::DVec3& offset) noexcept;

    // Brings the order of the groups, and the spheres of those whose members moved, up to date with the bounds of the instances, by their slots.
    void update(core::FunctionRef<const math::Sphere3D&(std::uint32_t)> getBounds);

    // The slots of the groups at the last update, each after the group that it is a member of, the groups by their slots, and the members by the slots of the instances, which end after the last instance that joined a group.
    [[nodiscard]] std::span<const std::uint32_t> getOrder() const noexcept {
        return order;
    }
    [[nodiscard]] std::span<const Group> getGroups() const noexcept {
        return groups;
    }
    [[nodiscard]] std::span<const Member> getMembers() const noexcept {
        return members;
    }

    // Keeps the level that a view drew the group of a slot at.
    void keepLevel(std::uint32_t group, std::uint32_t level);

  private:
    [[nodiscard]] std::uint32_t slotOf(LodGroup3D group) const;
    void checkParent(const Options& value, std::uint32_t slot) const;
    [[nodiscard]] std::uint32_t getHeight(std::uint32_t slot) const noexcept;
    [[nodiscard]] bool isLeftOut(std::uint32_t slot) const noexcept;
    [[nodiscard]] math::Sphere3D measure(const Group& group, core::FunctionRef<const math::Sphere3D&(std::uint32_t)> getBounds) const;
    void joinParent(std::uint32_t slot);
    void leaveParent(std::uint32_t slot) noexcept;
    void sort();
    void markMoved(std::uint32_t slot) noexcept;

    // Tells the members of a group whether it shows their level, inside a group that shows it or not.
    void spread(std::uint32_t slot, bool leftOut) noexcept;

    std::vector<Group> groups;
    std::vector<std::uint32_t> freeSlots;
    std::vector<std::uint32_t> order;
    std::vector<Member> members;
    std::size_t count = 0;
    bool ordered = true;
    bool moved = false;
};

} // namespace haylen::graphics3d
