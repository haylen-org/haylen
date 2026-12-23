#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The births of an emitter on the GPU whose particles may still live, gathered in groups born within a share of the longest lifetime. The CPU never reads the particles, so the log tells how many of them may live at most and the box that every one of them stays in, by which views draw the emitter or leave it out.
class BirthLog3D final {
  public:
    // How particles born together move at most: the box they are born in, their speed as they leave, their lifetime in seconds, the reach of their copy around their position in meters, and the seconds of motion that a quad stretches over.
    struct Birth {
        math::Box3D box{};
        float speed = 0.0F;
        float lifetime = 0.0F;
        float extent = 0.0F;
        float stretch = 0.0F;
    };

    // What moves the particles of a step at most: the gravity in the space of the particles, the length of every acceleration besides it, the speed of a wind that carries them, the damping, the share of the velocity that the curve of the speed passes on, and how far the push of surfaces lengthens a way. A gravity that turns, as in the space of an emitter that turns, or that a surface turns away joins the other accelerations.
    struct Motion {
        math::Vec3 gravity{};
        float acceleration = 0.0F;
        float carried = 0.0F;
        float damping = 0.0F;
        float gain = 1.0F;
    };

    // Moves the clock by a step, in which the live particles take the motion.
    void advance(float deltaSeconds, const Motion& motion);
    void add(const Birth& birth, std::size_t count, const Motion& motion);
    void clear() noexcept;

    // Moves the boxes to an origin of the world that moved by the offset.
    void shiftOrigin(const math::DVec3& offset) noexcept;

    // Whether a particle may live, and how many may at most, up to the room of the emitter. A particle that ended in the last step still counts, since it may have fired a sub-emitter there.
    [[nodiscard]] bool isEmpty() const noexcept {
        return groups.empty();
    }
    [[nodiscard]] std::size_t getCount(std::size_t room) const noexcept;

    // The box that holds the positions of the particles that may live, or the box of their copies as well, and the highest speed of them.
    [[nodiscard]] math::Box3D getPlaces() const noexcept;
    [[nodiscard]] math::Box3D getBounds() const noexcept;
    [[nodiscard]] float getSpeed() const noexcept;

  private:
    // Particles born from the first to the last moment, with the highest motion that they took since.
    struct Group {
        Birth birth{};
        double first = 0.0;
        double last = 0.0;
        std::size_t count = 0;
        math::Vec3 lowestGravity{};
        math::Vec3 highestGravity{};
        float acceleration = 0.0F;
        float carried = 0.0F;
        float damping = 0.0F;
        float gain = 1.0F;
    };

    // The groups that share the longest lifetime.
    static constexpr double kShare = 1.0 / 60.0;

    static void take(Group& group, const Motion& motion) noexcept;
    [[nodiscard]] float getAge(const Group& group) const noexcept;
    [[nodiscard]] float getSpeed(const Group& group) const noexcept;

    // The box of the positions of a group, which moved for at most its age: its speed and the accelerations that may point anywhere reach the same way to every side, and the gravity only its own.
    [[nodiscard]] math::Box3D getPlaces(const Group& group) const noexcept;

    std::vector<Group> groups;
    double now = 0.0;
    float longestStep = 0.0F;
};

} // namespace haylen::particles3d
