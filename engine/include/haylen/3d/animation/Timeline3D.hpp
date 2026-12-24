#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/Event.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation3d {

// A sequence of a cinema scene over a subtree of 3D nodes, read once from a description or a `.timeline` file and shared by its players: the segments of the clips that the animators of nodes play, the cuts between camera nodes, the segments of the sounds of nodes, the events at moments of the sequence and the keys of properties of nodes and of their components. Every node is a path of names under the root that a `TimelinePlayer3D` plays the sequence on, such as `hero/sword`, or the root itself with an empty path.
class Timeline3D final : public assets::SharedAsset<Timeline3D> {
  public:
    static void describe(core::TypeBuilder<Timeline3D>& type);

    // The longest sequence, an hour, and the most entries of each list, of segments, cuts, sounds, events, tracks and keys, so a hostile file never asks for more than a bounded amount of work in one update.
    static constexpr float kMaxDuration = 3600.0F;
    static constexpr std::size_t kMaxEntries = 4096;

    // A stretch of the sequence in which the animator of a node shows a clip: from `start` for `duration` seconds, from the time `offset` of the clip at `speed` times the time of the sequence, wrapping around the ends of the clip. A segment that starts before the segment before it ends comes in over their overlap, its share growing along the curve `ease`.
    struct ClipSegment {
        float start = 0.0F;
        float duration = 0.0F;
        std::string clip{};
        float offset = 0.0F;
        float speed = 1.0F;
        math::Easing::Type ease = math::Easing::Type::Linear;
    };

    // The segments of the clips of the animator of one node, in order of their starts and of their ends, of which at most two overlap at a time.
    struct ClipTrack {
        std::string node{};
        std::vector<ClipSegment> segments{};
    };

    // The moment that the sequence cuts to a camera node, which it shows until the next cut.
    struct CameraCut {
        float time = 0.0F;
        std::string node{};
    };

    // A stretch of the sequence in which the `sound3d` component of a node plays from the second `offset` of its sound, with the sound of the package path `sound` when it names one, and stops once it ends.
    struct SoundSegment {
        float start = 0.0F;
        float duration = 0.0F;
        std::string node{};
        std::string sound{};
        float offset = 0.0F;
    };

    // What a track of keys moves: the position, rotation, scale or visibility of the node, or a property of one of its components, which `component` and `property` name.
    enum class Target : std::uint8_t {
        Position,
        Rotation,
        Scale,
        Visible,
        Component,
    };

    // A value of a track at a time, which holds until the next key with `animation::Interpolation::Step` and travels to it along the curve `ease` with `animation::Interpolation::Linear`, as JSON, which a player reads for the kind of the property it moves.
    struct Key {
        float time = 0.0F;
        core::Json value{};
        animation::Interpolation interpolation = animation::Interpolation::Linear;
        math::Easing::Type ease = math::Easing::Type::Linear;
    };

    // The keys of one property of one node, in order of their times, which no other track of the sequence moves.
    struct PropertyTrack {
        std::string node{};
        Target target = Target::Position;
        std::string component{};
        std::string property{};
        std::vector<Key> keys{};
    };

    // Reads a description with the keys `name`, `duration`, `clips`, `cameras`, `sounds`, `events` and `properties`, as the guide of 3D animation shows. Throws `std::invalid_argument` with the sentence of the reader for a value of another shape, a time outside the sequence, two clip tracks of one node, segments of one node out of order or of which three overlap, sounds of one node that overlap, cuts, sounds and keys out of order, two tracks of one property, a value that the transform or the visibility of a node cannot take, an interpolation other than `step` and `linear`, or other than `step` for the visibility, and a list longer than `kMaxEntries`.
    [[nodiscard]] static Timeline3D read(const core::JsonReader& description);

    // The value of a key of the position, rotation, scale or visibility of a node: a vector of three numbers, a rotation of four numbers in the order `x`, `y`, `z` and `w`, which a player normalizes, or a boolean. Throws `std::invalid_argument` with the sentence of the reader for another value, or for a component target.
    [[nodiscard]] static core::Variant readNodeValue(Target target, const core::JsonReader& value);

    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }
    [[nodiscard]] float getDuration() const noexcept {
        return duration;
    }
    [[nodiscard]] std::span<const ClipTrack> getClips() const noexcept {
        return clips;
    }
    [[nodiscard]] std::span<const CameraCut> getCameras() const noexcept {
        return cameras;
    }
    [[nodiscard]] std::span<const SoundSegment> getSounds() const noexcept {
        return sounds;
    }
    // The events in order of their times, those of one time in the order of the description.
    [[nodiscard]] std::span<const animation::Event> getEvents() const noexcept {
        return events;
    }
    [[nodiscard]] std::span<const PropertyTrack> getProperties() const noexcept {
        return properties;
    }

    // Replaces the sequence with `fresh`, as the reload of a changed `.timeline` file does, once every player of the sequence checked that it plays `fresh`, and then moves each player to it at the time it reached, and the players report their cuts to other cameras once they all moved. Throws the error of the first player that refuses `fresh`, which leaves the sequence and its players as they were. A player whose root node is gone refuses nothing.
    void replace(Timeline3D fresh);

    // Connects a slot to `replace`, which hears the sequence that comes before anything changes and throws to refuse it, hears that the sequence holds the new one, or hears that every player follows the new one, until its owner ends.
    core::Connection onChecking(core::Signal<const Timeline3D&>::Slot slot, core::Signal<const Timeline3D&>::Options options = {}) const;
    core::Connection onReplaced(core::Signal<>::Slot slot, core::Signal<>::Options options = {}) const;
    core::Connection onFollowed(core::Signal<>::Slot slot, core::Signal<>::Options options = {}) const;

  private:
    // The slots of the players of the sequence, which a replaced description leaves with the sequence.
    struct Listeners {
        core::Signal<const Timeline3D&> checking;
        core::Signal<> replaced;
        core::Signal<> followed;
    };

    Timeline3D() = default;

    [[nodiscard]] static float readTime(const core::JsonReader& value, float end);
    [[nodiscard]] static std::size_t readCount(const core::JsonReader& list);
    [[nodiscard]] static std::string readNode(const core::JsonReader& value);
    void readClips(const core::JsonReader& list);
    void readCameras(const core::JsonReader& list);
    void readSounds(const core::JsonReader& list);
    void readEvents(const core::JsonReader& list);
    void readProperties(const core::JsonReader& list);
    [[nodiscard]] PropertyTrack readProperty(const core::JsonReader& entry) const;
    [[nodiscard]] static bool isSameProperty(const PropertyTrack& first, const PropertyTrack& second) noexcept;
    [[nodiscard]] static Key readKey(const core::JsonReader& entry, const PropertyTrack& track, float end);

    std::string name;
    float duration = 0.0F;
    std::vector<ClipTrack> clips;
    std::vector<CameraCut> cameras;
    std::vector<SoundSegment> sounds;
    std::vector<animation::Event> events;
    std::vector<PropertyTrack> properties;
    std::unique_ptr<Listeners> listeners = std::make_unique<Listeners>();
};

} // namespace haylen::animation3d

namespace haylen::core {

template <> struct EnumNames<haylen::animation3d::Timeline3D::Target> : EnumTable<haylen::animation3d::Timeline3D::Target> {
    static constexpr std::array<Entry, 5> kNames{{{"position", Value::Position}, {"rotation", Value::Rotation}, {"scale", Value::Scale}, {"visible", Value::Visible}, {"component", Value::Component}}};
};

} // namespace haylen::core
