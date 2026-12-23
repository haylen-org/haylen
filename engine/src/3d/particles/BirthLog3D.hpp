#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The births of an emitter on the GPU whose particles may still live, gathered in groups born within a share of the longest lifetime. The CPU never reads the particles, so the log tells how many of them may live at most and the box that every one of them stays in, by which views draw the emitter or leave it out. The programs of modules move particles and lengthen their lives as they like, so the particles of an emitter with modules last until a read of the GPU counts them out.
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

    // Lets the programs of modules change the particles, or ends that, where the ones that they changed live for their lifetime at most from then on.
    void setLasting(bool value) noexcept;

    // Whether a program of a module may have moved a particle that may still live, so the boxes and the speed of the log do not hold it.
    [[nodiscard]] bool hasLoose() const noexcept;

    // The births so far, which a read of the count of the live particles notes as it is asked for.
    [[nodiscard]] std::uint64_t getBirths() const noexcept {
        return total;
    }

    // Takes how many particles lived once the births were as many as the read noted, and leaves out the oldest ones beyond that count while they last, since the others leave with their lifetimes.
    void settle(std::uint64_t noted, std::size_t live);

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
    // Particles born from the first to the last moment, with the births of the log once the last of them was born, whether a program of a module changed them and the highest motion that they took since.
    struct Group {
        Birth birth{};
        double first = 0.0;
        double last = 0.0;
        std::size_t count = 0;
        std::uint64_t through = 0;
        bool loose = false;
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
    std::uint64_t total = 0;
    bool lasting = false;
    double now = 0.0;
    float longestStep = 0.0F;
};

} // namespace haylen::particles3d
