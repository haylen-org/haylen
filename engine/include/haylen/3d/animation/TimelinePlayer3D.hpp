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
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/core/VariantMath.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation3d {

// Plays a `Timeline3D` on the nodes under a root, with a time that moves by the seconds of each update times its speed and wraps or turns at the ends as its loop mode says, or stops at its end once. Every update and every time set shows the sequence at its time: each animator of a clip track pauses and shows the clip of the segment at that time, or the crossfade between the clips of two segments that overlap there, holding the first segment before it starts and the last pose of a segment after it ends, each track of keys writes its property where its value changed, and the camera is the node of the last cut at that time, or of the first cut before it. A sound plays while updates move the time forward through its segment, from the offset of the segment, or from the point that matches the time when the time enters the segment past its start, as after a time set or a pause, at the pitch of its component. A time set, a pause, a time that moves backward or stands still and the end of the player stop every sound that it plays, and leave a sound that something else began again since. The player reports each change of the camera, and in an update also the events it passes and the end of a sequence that plays once, on the thread that moves it.
class TimelinePlayer3D final : public std::enable_shared_from_this<TimelinePlayer3D> {
  public:
    static void describe(core::TypeBuilder<TimelinePlayer3D>& type);

    struct Options {
        animation::Loop loop = animation::Loop::Once;
        float speed = 1.0F;
        bool paused = false;
        float time = 0.0F;
    };

    // A change of the camera of the sequence: the time in the sequence and the camera node it shows from then on, which is an invalid node once a sequence without cuts replaced the one before.
    struct CameraCut {
        float time = 0.0F;
        nodes3d::Node3D camera{};
    };

    // Finds every node, animator, clip, sound component and property that the sequence names under the root, through the component types, which outlive the player and which it reads again when the sequence is replaced, and shows the sequence at the time of the options. Throws `std::invalid_argument` for no sequence, a root that is gone, a node that the root lacks under it, a node of a clip track without an animator or whose animator lacks a clip of a segment, a node of a sound without a `sound3d` component, a component type that the types lack, a node without a component of a track, a property that the type lacks or cannot write, a value of a key that the property cannot take, a key that travels on a property whose values hold until the next key, such as a text, a speed that is not finite and a time outside the sequence.
    TimelinePlayer3D(std::shared_ptr<const Timeline3D> timeline, nodes3d::Node3D root, const nodes::ComponentTypes& types, const Options& options);
    ~TimelinePlayer3D();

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

    // Moves to a time and shows the sequence there, as a scrub of a tool does, without the events between, and stops every sound that plays, which the next update plays from the matching point. Throws `std::invalid_argument` for a time outside the sequence.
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

    // Holds the time and stops every sound that plays, which the first update after the next `play` goes on with from the matching point.
    void pause();

    // Pauses and moves to the start, or to the end while the speed is negative, as `setTime` moves.
    void stop();

    // The camera node of the cut at the time, or an invalid node for a sequence without cuts.
    [[nodiscard]] nodes3d::Node3D getCamera() const;

    // Whether an update moves the time: it is not paused, not at the end of a sequence that plays once, and its speed is not zero.
    [[nodiscard]] bool isMoving() const noexcept {
        return !paused && !playhead.isFinished() && playhead.getSpeed() != 0.0F;
    }

    // Moves the time by `deltaSeconds` times the speed unless paused, shows the sequence and then reports a change of the camera, the events passed and the end of a sequence that plays once. Allocates nothing but the data of the events it passes once they fit what earlier updates held and every animator shows the clips of its segments. Throws `std::invalid_argument` for a time step that is not finite or below zero, and `std::logic_error` when a listener of the player updates it.
    void update(float deltaSeconds);

    // Reports each event the player passes.
    core::Signal<const animation::Event&> eventFired;

    // Reports each change of the camera, once an update, a time set, a stop, a play from the start or a replaced sequence shows another camera node. A listener that moves the time hears the change that it makes once it returned.
    core::Signal<const CameraCut&> cameraCut;

    // Reports that a player of `animation::Loop::Once` reached the end it plays toward, with the name of the sequence and the time it ended at.
    core::Signal<const animation::Event&> completed;

  private:
    struct ClipBinding {
        Animator3D animator;
        std::size_t track = 0;

        // The duration of the clip of each segment, in the order of the segments.
        std::vector<float> durations{};
    };

    // The sound and the start that a component of a sound held at one moment.
    struct HeldSound {
        std::string path{};
        float startAt = 0.0F;
    };

    struct SoundBinding {
        nodes::Component component{};
        bool playing = false;

        // What the component held before the player set it, which it takes back once the sound stops, and what the player lent it.
        HeldSound held{};
        HeldSound lent{};

        // How many times the sound was stopped before the player began it, which grows once something else stops it.
        std::uint64_t stops = 0;
    };

    // Where a track stands at a time: the last key it reached and the share of the way to the next one.
    struct KeyPlace {
        std::size_t key = 0;
        float share = 0.0F;

        friend bool operator==(const KeyPlace&, const KeyPlace&) = default;
    };

    // The values of the keys of a track for the kind of the property it moves, how they travel, and the place it wrote last, so a track writes only where its value changed.
    struct PropertyBinding {
        nodes3d::Node3D node{};
        nodes::Component component{};
        const core::TypeDescriptor::Property* property = nullptr;
        std::vector<core::Variant> values{};
        core::VariantMath::Interpolation travel = core::VariantMath::Interpolation::Linear;
        std::optional<KeyPlace> written{};
    };

    // The tracks that move one component, by their places in the list of the sequence.
    struct ComponentBinding {
        nodes::Component component{};
        std::vector<std::size_t> tracks{};
    };

    // A property that a track moves to its place at a time, with the value that it held before.
    struct PropertyWrite {
        PropertyBinding* binding = nullptr;
        KeyPlace place{};
        core::Variant previous{};
    };

    // What the player found for one sequence, in the order of its lists.
    struct Bindings {
        std::vector<ClipBinding> clips{};
        std::vector<SoundBinding> sounds{};
        std::vector<nodes3d::Node3D> cameras{};
        std::vector<PropertyBinding> properties{};
        std::vector<ComponentBinding> components{};
    };

    [[nodiscard]] Bindings bind(const Timeline3D& sequence) const;
    [[nodiscard]] nodes3d::Node3D findNode(const std::string& path) const;
    [[nodiscard]] ClipBinding bindClips(const Timeline3D::ClipTrack& track, std::size_t index) const;
    [[nodiscard]] PropertyBinding bindProperty(const Timeline3D::PropertyTrack& track) const;
    [[nodiscard]] static bool isEndless(const core::Variant& value);
    [[nodiscard]] nodes::Component findComponent(const nodes3d::Node3D& node, std::string_view type, std::string_view use) const;

    // Moves the player from the sequence that `Timeline3D::replace` replaced to the bindings that its check found, at the time it reached, and leaves its cut to another camera to `reportCamera` once every player of the sequence moved.
    void follow();

    // Shows the clips and the properties of the sequence at the time of the playhead.
    void show();
    void showClips(float time);
    void showProperties(float time);

    // Writes the properties of one component together, which checks them once, and gives it back the values it held when it refuses them.
    void showComponent(const ComponentBinding& target, float time);

    [[nodiscard]] static KeyPlace findPlace(const Timeline3D::PropertyTrack& track, float time);
    [[nodiscard]] static core::Variant readValue(const PropertyBinding& binding, const KeyPlace& place);

    // The time of the clip of a segment that shows at a time of the sequence.
    [[nodiscard]] static float findClipTime(const Timeline3D::ClipSegment& segment, float length, float time) noexcept;

    // Whether the sequence plays forward, which sounds do alone.
    [[nodiscard]] bool isForward() const noexcept;

    // Plays the sounds that the time is inside after an update moved it by `moved` seconds, where a time that wrapped around the end starts them again, and stops the others.
    void playSounds(float moved, bool wrapped);
    static void startSound(const Timeline3D::SoundSegment& segment, SoundBinding& binding, float inside);
    static void stopSound(SoundBinding& binding);
    [[nodiscard]] static HeldSound readSound(const nodes::Component& component);
    void stopSounds();

    void report(bool completes);
    void reportCamera();

    std::shared_ptr<const Timeline3D> timeline;
    nodes3d::Node3D root;
    const nodes::ComponentTypes* types = nullptr;
    animation::Playhead playhead;
    bool paused = false;
    bool emitting = false;

    // Whether the player walks its bindings, which a replaced sequence would change.
    bool showing = false;

    // The events and the end that the running report hands its listeners, whose memory the next one reuses.
    std::vector<animation::Event> reporting;
    animation::Event ending;
    bool cuttingCamera = false;
    nodes3d::Node3D shownCamera;
    Bindings bindings;
    std::optional<Bindings> checked;

    // The properties that the component being shown takes, whose memory the next one reuses.
    std::vector<PropertyWrite> writes;
    core::LifetimeSource following;
};

} // namespace haylen::animation3d
