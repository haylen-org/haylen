#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/Playhead.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/core/VariantMath.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"

namespace haylen::animation3d {

// Plays a `Timeline3D` on the nodes under a root, with a time that moves by the seconds of each update times its speed and wraps or turns at the ends as its loop mode says, or stops at its end once. Every update and every time set shows the sequence at its time: each animator of a clip track pauses and shows the clip of the segment at that time, holding the first segment before it starts and the last pose of a segment after it ends, each track of keys writes its property where its value changed, and the camera is the node of the last cut at that time, or of the first cut before it. A sound starts from its beginning when the time moves forward past the start of its segment and stops once the time leaves it, so a time set, which passes no events, starts no sound and stops every sound that plays. The player reports the events it passes in an update and the end of a sequence that plays once on the thread that updates it.
class TimelinePlayer3D final {
  public:
    struct Options {
        animation::Loop loop = animation::Loop::Once;
        float speed = 1.0F;
        bool paused = false;
        float time = 0.0F;
    };

    // Finds every node, animator, clip, sound component and property that the sequence names under the root, through the component types, which outlive the player and which it reads again when the sequence is replaced, and shows the sequence at the time of the options. Throws `std::invalid_argument` for no sequence, a root that is gone, a node that the root lacks under it, a node of a clip track without an animator or whose animator lacks a clip of a segment, a node of a sound without a `sound3d` component, a component type that the types lack, a node without a component of a track, a property that the type lacks or cannot write, a value of a key that the property cannot take, a key that travels on a property whose values hold until the next key, such as a text, a speed that is not finite and a time outside the sequence.
    TimelinePlayer3D(std::shared_ptr<const Timeline3D> timeline, nodes3d::Node3D root, const nodes::ComponentTypes& types, const Options& options);

    TimelinePlayer3D(const TimelinePlayer3D&) = delete;
    TimelinePlayer3D& operator=(const TimelinePlayer3D&) = delete;

    [[nodiscard]] const std::shared_ptr<const Timeline3D>& getTimeline() const noexcept {
        return timeline;
    }
    [[nodiscard]] const nodes3d::Node3D& getRoot() const noexcept {
        return root;
    }

    // The time in the sequence, from zero to its duration.
    [[nodiscard]] float getTime() const noexcept {
        return playhead.getTime();
    }

    // Moves to a time and shows the sequence there, as a scrub of a tool does, without the events between, and stops every sound that plays. Throws `std::invalid_argument` for a time outside the sequence.
    void setTime(float value);

    [[nodiscard]] float getSpeed() const noexcept {
        return playhead.getSpeed();
    }
    // Throws `std::invalid_argument` for a speed that is not finite.
    void setSpeed(float value);
    [[nodiscard]] animation::Loop getLoop() const noexcept {
        return playhead.getLoop();
    }
    void setLoop(animation::Loop value) noexcept {
        playhead.setLoop(value);
    }
    [[nodiscard]] bool isPaused() const noexcept {
        return paused;
    }

    // Whether a player of `animation::Loop::Once` reached the end it plays toward.
    [[nodiscard]] bool isFinished() const noexcept {
        return playhead.isFinished();
    }

    // Plays on from the time it holds, or from the start, or from the end while the speed is negative, once a sequence that plays once finished.
    void play();

    // Holds the time and stops every sound that plays, so the next `play` starts the sounds whose segments the time passes after it.
    void pause();

    // Pauses and moves to the start, or to the end while the speed is negative, as `setTime` moves.
    void stop();

    // The camera node of the cut at the time, or an invalid node for a sequence without cuts.
    [[nodiscard]] nodes3d::Node3D getCamera() const;

    // Whether an update moves the time: it is not paused, not at the end of a sequence that plays once, and its speed is not zero.
    [[nodiscard]] bool isMoving() const noexcept {
        return !paused && !playhead.isFinished() && playhead.getSpeed() != 0.0F;
    }

    // Moves the time by `deltaSeconds` times the speed unless paused, shows the sequence and then reports the events passed and the end of a sequence that plays once. Allocates nothing once the events of one update fit what earlier updates held and every animator shows the clip of its segment. Throws `std::invalid_argument` for a time step that is not finite or below zero, and `std::logic_error` when a listener of the player updates it.
    void update(float deltaSeconds);

    // Reports each event the player passes.
    core::Signal<const animation::Event&> eventFired;

    // Reports that a player of `animation::Loop::Once` reached the end it plays toward, with the name of the sequence and the time it ended at.
    core::Signal<const animation::Event&> completed;

  private:
    // Where a sound stands: waiting for the time to move past its start, playing, or passed by a time set or a move backward inside its segment, which keeps it silent until the time leaves the segment.
    enum class SoundState : std::uint8_t {
        Waiting,
        Playing,
        Passed,
    };

    struct ClipBinding {
        Animator3D animator;
        std::size_t track = 0;

        // The duration of the clip of each segment, in the order of the segments.
        std::vector<float> durations{};
    };

    struct SoundBinding {
        nodes::Component component{};
        SoundState state = SoundState::Waiting;
    };

    // The values of the keys of a track for the kind of the property it moves, how they travel, and the key and share it wrote last, so a track writes only where its value changed.
    struct PropertyBinding {
        nodes3d::Node3D node{};
        nodes::Component component{};
        std::vector<core::Variant> values{};
        core::VariantMath::Interpolation travel = core::VariantMath::Interpolation::Linear;
        std::optional<std::size_t> writtenKey{};
        float writtenShare = -1.0F;
    };

    // What the player found for one sequence, in the order of its lists.
    struct Bindings {
        std::vector<ClipBinding> clips{};
        std::vector<SoundBinding> sounds{};
        std::vector<nodes3d::Node3D> cameras{};
        std::vector<PropertyBinding> properties{};
    };

    [[nodiscard]] Bindings bind(const Timeline3D& sequence) const;
    [[nodiscard]] nodes3d::Node3D findNode(const std::string& path) const;
    [[nodiscard]] ClipBinding bindClips(const Timeline3D::ClipTrack& track, std::size_t index) const;
    [[nodiscard]] PropertyBinding bindProperty(const Timeline3D::PropertyTrack& track) const;
    [[nodiscard]] nodes::Component findComponent(const nodes3d::Node3D& node, std::string_view type, std::string_view use) const;

    // Moves the player from the sequence that `Timeline3D::replace` replaced to the bindings that its check found, at the time it reached.
    void follow();

    // Shows the sequence at the time of the playhead, where `forward` tells whether the time moved forward, which starts the sounds whose starts it passed, and a time set or a move backward starts none.
    void show(bool forward);
    void showClips(float time);
    void showSounds(float time, bool forward);
    void showProperties(float time);
    // Stops the sounds that play and marks the sounds that the time is inside as passed.
    void stopSounds();
    void silenceSounds();
    void report(bool completes);

    std::shared_ptr<const Timeline3D> timeline;
    nodes3d::Node3D root;
    const nodes::ComponentTypes* types = nullptr;
    animation::Playhead playhead;
    bool paused = false;
    bool emitting = false;
    Bindings bindings;
    std::optional<Bindings> checked;
    core::LifetimeSource following;
};

} // namespace haylen::animation3d
