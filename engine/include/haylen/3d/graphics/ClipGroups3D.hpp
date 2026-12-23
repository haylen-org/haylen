#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Plane3D.hpp"

namespace haylen::graphics3d {

// The clip groups of a render world, which holds one and reads and changes it through its own calls. A group cuts every instance that joins it by its planes, such as the open section of an engine whose stand stays whole. A group inside another one is cut by the planes of both.
class ClipGroups3D final {
  public:
    struct Options {
        // The planes of the group in the world, which move with its origin, each with a normal of length one that points at the side that stays. A group without any cuts nothing, such as while its section is closed.
        std::vector<math::Plane3D> planes{};
        ClipPlanes3D::Mode mode = ClipPlanes3D::Mode::Union;

        // Whether the planes cut the shadows of the instances too. Without it an open machine casts the shadow of the whole one.
        bool shadows = false;

        // The material that closes the cuts through the instances whose own materials have no cap and do not keep from writing their depth, which `Material3D::checkClipCap` has to take, or none, which shows their inside.
        std::optional<Material3D> cap{};

        // The group that this one lies in.
        ClipGroup3D parent{};

        friend bool operator==(const Options&, const Options&) = default;
    };

    ClipGroups3D();

    // Adds a group. Throws `std::invalid_argument` for planes that `ClipPlanes3D::check` refuses, a cap that `Material3D::checkClipCap` refuses and a parent that does not exist.
    ClipGroup3D add(const Options& options);

    // Removes a group, whose instances and groups then show as if they had none, and does nothing for a handle that names none.
    void remove(ClipGroup3D group);
    [[nodiscard]] bool contains(ClipGroup3D group) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept {
        return groups.size() - freeSlots.size();
    }

    // Changes a group, checked as `add` checks it, and refuses a group that lies in itself.
    void set(ClipGroup3D group, const Options& value);
    [[nodiscard]] const Options& get(ClipGroup3D group) const;

    // Throws `std::invalid_argument` for a handle that names a group that these groups do not hold, and takes one that names none.
    void checkMember(ClipGroup3D group) const;

    // How many planes cut an instance of the group, its own and those of the groups around it, and those planes, which `gather` adds to what else cuts the instance. For its shadow only the groups that cut shadows count. A handle that names no group has none. Throws `std::invalid_argument` as `ClipPlanes3D::add` does.
    [[nodiscard]] std::size_t countPlanes(ClipGroup3D group, bool forShadow) const noexcept;
    void gather(ClipGroup3D group, bool forShadow, ClipPlanes3D& planes) const;

    // The cap of the group, or of the nearest group around it that has one, or null.
    [[nodiscard]] const Material3D* findCap(ClipGroup3D group) const noexcept;

    // A number that changes with everything that changes how the group cuts, 0 for a handle that names no group, and one that changes with every group.
    [[nodiscard]] std::uint64_t getVersion(ClipGroup3D group) const noexcept;
    [[nodiscard]] std::uint64_t getVersion() const noexcept {
        return lastVersion;
    }

    // Moves the planes of the groups to an origin moved by the offset.
    void shiftOrigin(const math::DVec3& offset) noexcept;

  private:
    static void check(const Options& options);

    struct Group {
        Options options{};
        std::uint32_t generation = 1;
        std::uint64_t version = 0;
        bool used = false;
    };

    // The group of a handle, or null for one that names none.
    [[nodiscard]] const Group* find(ClipGroup3D group) const noexcept;
    [[nodiscard]] Group& getGroup(ClipGroup3D group);

    std::vector<Group> groups;
    std::vector<std::uint32_t> freeSlots;
    std::uint64_t lastVersion = 0;
    std::uint32_t world = 0;
};

} // namespace haylen::graphics3d
