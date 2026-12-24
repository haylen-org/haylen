#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/animation/Loop.hpp"

namespace haylen::animation3d {

// Animators that the app controls together, such as the dancers of a crowd or the parts of a machine: the clip, the pause, the speed and its changes, the loop mode and the holding of the last pose that the group sets reach each of its animators at once. An animator that joins takes what the group set, and joins the clip of the group at the time of the first animator that plays it, so it moves in step. An animator whose node is gone leaves the group, which every member of the group finds before it acts.
class AnimatorGroup3D final {
  public:
    // Adds an animator. Throws `std::invalid_argument` for an animator of the group already or a handle whose node holds no animator, and what the animator throws for what the group set, such as a clip that it lacks, before it joins.
    void add(Animator3D animator);

    // Removes the animator, or does nothing for an animator that is not in the group.
    void remove(const Animator3D& animator);

    // The animators of the group, in the order they joined it.
    [[nodiscard]] std::span<const Animator3D> getAnimators();

    // The clip that the group plays by name, or nothing until the group plays one. Setting another one plays that clip from its start on every animator, while the one that the group plays already goes on. Throws `std::invalid_argument` before any animator changes for a name that an animator of the group lacks.
    [[nodiscard]] const std::optional<std::string>& getClip() const noexcept {
        return clip;
    }
    void setClip(std::string_view name);

    // These set the same of every animator, and are nothing until the group sets them. Throws `std::invalid_argument` for a speed that is not finite before any animator changes.
    [[nodiscard]] std::optional<bool> isPaused() const noexcept {
        return paused;
    }
    void setPaused(bool value);
    [[nodiscard]] std::optional<float> getSpeed() const noexcept {
        return speed;
    }
    void setSpeed(float value);
    [[nodiscard]] std::optional<animation::Loop> getLoop() const noexcept {
        return loop;
    }
    void setLoop(animation::Loop value);
    [[nodiscard]] std::optional<bool> isHolding() const noexcept {
        return holding;
    }
    void setHolding(bool value);

    // Moves the speed of every animator as `Animator3D::fadeSpeed` does, and makes it the speed of the group. Throws `std::invalid_argument` for a speed that is not finite and seconds that are not finite or below zero, before any animator changes.
    void fadeSpeed(float value, float seconds = 0.0F);

    // The time of the first animator of the group, which the others share while they move in step, or nothing for a group without animators.
    [[nodiscard]] std::optional<float> getTime();

    // Sets the time of the clip of every animator, or the time an animator that plays nothing starts its next clip at. Throws `std::invalid_argument` before any animator changes for a time that is not finite, below zero or past the clip of an animator.
    void setTime(float value);

  private:
    static void checkSpeed(float value);
    [[nodiscard]] static bool holdsClip(const Animator3D& animator, std::string_view name);

    // Lets go of the animators whose node is gone.
    void prune();

    std::vector<Animator3D> animators;
    std::optional<std::string> clip;
    std::optional<bool> paused;
    std::optional<float> speed;
    std::optional<animation::Loop> loop;
    std::optional<bool> holding;
};

} // namespace haylen::animation3d
