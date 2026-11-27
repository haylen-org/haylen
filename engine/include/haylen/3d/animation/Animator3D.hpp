#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/nodes/Component3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::animation3d {

// Handle to the `animator` component of a 3D node, which `Animation3DPlugin::getAnimatorType` names. The animator holds the clips that the app gives it and plays one of them by name in the update phase of the 3D nodes plugin. It writes the position, rotation and scale tracks of the bones of its skeleton into its pose, and those of the nodes of its subtree, found by their names when a clip starts, into the nodes. Its events reach the listeners after the update phase, once every animator of the frame moved. The properties `clip`, `time`, `speed`, `loop` and `paused` of the component are the ones of this handle, while the clips and the skeleton are not properties, so a saved animator keeps the name of its clip and gets its clips from the app again. Every method throws `std::logic_error` once the node is gone and `std::invalid_argument` once it holds no animator.
class Animator3D final {
  public:
    // Throws `std::invalid_argument` for a component of another type.
    explicit Animator3D(nodes3d::Component3D animator);

    [[nodiscard]] bool isValid() const noexcept {
        return component.isValid();
    }
    [[nodiscard]] const nodes3d::Component3D& getComponent() const noexcept {
        return component;
    }

    // Adds a clip by its name, and starts it when the animator names it and plays nothing. Throws `std::invalid_argument` for no clip, a clip without a name and a name the animator holds already.
    void addClip(std::shared_ptr<const Clip3D> clip);

    // Removes the clip of the name, or does nothing without one. The animator stops when it plays that clip, and keeps its name, so the clip plays again once a clip of the name returns.
    void removeClip(std::string_view name);

    [[nodiscard]] const std::vector<std::shared_ptr<const Clip3D>>& getClips() const;

    // The name of the clip that plays, or that waits until the animator holds a clip of the name, which is empty when the animator plays nothing.
    [[nodiscard]] const std::string& getClip() const;

    // Plays the clip of the name from its start, or from its end while the speed is negative, or stops for an empty name. Throws `std::invalid_argument` for a name that no clip of the animator has.
    void setClip(std::string_view name);

    // Whether a clip plays, which needs the clip that the animator names among its clips, and that clip, or null.
    [[nodiscard]] bool isPlaying() const;
    [[nodiscard]] std::shared_ptr<const Clip3D> getPlayingClip() const;

    // These work as those of `ClipPlayer3D`, with its errors. While no clip plays, they set how the next clip starts.
    [[nodiscard]] float getTime() const;
    void setTime(float value);
    [[nodiscard]] float getSpeed() const;
    void setSpeed(float value);
    [[nodiscard]] bool isPaused() const;
    void setPaused(bool value);
    [[nodiscard]] ClipPlayer3D::Loop getLoop() const;
    void setLoop(ClipPlayer3D::Loop value);
    [[nodiscard]] bool isFinished() const;

    // The values of every track of the playing clip, laid out as `Clip3D::sample` writes them, or none while no clip plays.
    [[nodiscard]] std::span<const float> getValues() const;

    // The skeleton that the tracks of bones move, which many animators share. A new skeleton starts a pose at its rest, and null takes the pose away.
    [[nodiscard]] const std::shared_ptr<const Skeleton3D>& getSkeleton() const;
    void setSkeleton(std::shared_ptr<const Skeleton3D> value);

    // The pose of the skeleton as of the last update, with its model matrices computed, or null without a skeleton.
    [[nodiscard]] const Pose3D* getPose() const;

    // Calls the slot for each event that the playing clip passes and for the end of a clip that plays once, after the update phase of the frame.
    core::Connection onEvent(core::Signal<const Clip3D::Event&>::Slot slot, core::Signal<const Clip3D::Event&>::Options options = {});
    core::Connection onComplete(core::Signal<>::Slot slot, core::Signal<>::Options options = {});

    friend bool operator==(const Animator3D& lhs, const Animator3D& rhs) noexcept {
        return lhs.component == rhs.component;
    }

  private:
    nodes3d::Component3D component;
};

} // namespace haylen::animation3d
