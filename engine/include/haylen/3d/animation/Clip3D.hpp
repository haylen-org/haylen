#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::gltf {
struct GltfDocument3D;
}

namespace haylen::animation3d {

class BoneMap3D;

// An animation of a model or a scene: tracks that move the properties of its nodes, bones and components over the same time, and named events at moments of it, such as a footstep. A clip is data that many players and characters share, and it never changes once made, so every edit returns a new clip.
class Clip3D final : public std::enable_shared_from_this<Clip3D> {
  public:
    static void describe(core::TypeBuilder<Clip3D>& type);

    // The parts of a new clip. Without a duration, the clip lasts until its last key or event.
    struct Description {
        std::string name{};
        std::vector<Track3D> tracks{};
        std::vector<animation::Event> events{};
        std::optional<float> duration{};
    };

    // A clip that plays the morph targets of a mesh one after another, each one fully at its frame and fading into the next.
    struct MorphSequence {
        std::string name{};
        std::string target{};
        std::size_t targetCount = 0;
        float framesPerSecond = 30.0F;

        // Fades the last target back into the first, so a looping player wraps without a jump.
        bool loop = true;
    };

    // How `retargeted` moves a clip to another skeleton.
    struct Retargeting {
        // The keys that each bone takes in a second.
        float framesPerSecond = 30.0F;

        // The bones of the skeleton of the clip, by name, whose motion stays behind, such as the fingers of a clip for a skeleton without them.
        std::vector<std::string> ignoredBones{};
    };

    // Throws `std::invalid_argument` for two tracks of the same property of one target, an event at a time that is not finite or below zero or without a name, and a duration shorter than a track or an event.
    explicit Clip3D(Description description);

    // The track of the graphics of 3D that a clip of a glTF file keys for each property of a material that a pointer of `KHR_animation_pointer` names, whose target is the pointer, such as `/materials/0/pbrMetallicRoughness/baseColorFactor`, and whose numbers are those of the file.
    static constexpr std::string_view kMaterialTrack = "haylen.graphics3d.material";

    // The track of the graphics of 3D that a clip of a glTF file keys for the playhead or the loop of the video of a texture of `KHR_texture_video`, whose target is the pointer, such as `/textures/0/extensions/KHR_texture_video/playhead`.
    static constexpr std::string_view kVideoTrack = "haylen.graphics3d.video";

    // The track of the graphics of 3D that a clip of a glTF file keys for a property of a source or of a node of an audio graph of `KHR_audio_graph`, whose target is the pointer, such as `/extensions/KHR_audio_graph/graphs/0/nodes/0/params/gain`.
    static constexpr std::string_view kSoundTrack = "haylen.graphics3d.sound";

    // Makes the clip of an animation of a glTF document. Its tracks name each node by its name when no other node of the file takes it, or by the glTF pointer of the node, such as `/nodes/3`, otherwise, so a clip of another file whose nodes carry the same names moves the same nodes, and the bones of `Skeleton3D::fromGltf` take the same names. A channel of `KHR_animation_pointer` keys the transform, the morph weights, the visibility, the selectability or the hoverability of a node, the morph weights of the nodes of a mesh that do not key their own, the field of view, the orthographic size and the planes of the `camera3d` components of the nodes of a camera, the color, intensity, range and cone of the `light3d` components of the nodes of a light, the properties of a material through the track `kMaterialTrack`, the video of a texture through the track `kVideoTrack` and the sources and the graphs of sounds through the track `kSoundTrack`. Throws `std::out_of_range` for an animation the document lacks and `gltf::GltfReadError3D` with a sentence that names the file and the animation for data that does not make a clip.
    [[nodiscard]] static Clip3D fromGltf(const gltf::GltfDocument3D& document, std::size_t animation);

    // Whether `fromGltf` keys what a channel of an animation of a glTF document animates, which it does for every channel of a node and every pointer of `KHR_animation_pointer` but those that name the width of an orthographic camera or the aspect ratio of a perspective one, which follow the view that draws the camera, and those that name a property the reader does not know.
    [[nodiscard]] static bool keysGltfChannel(const gltf::GltfDocument3D& document, std::size_t animation, std::size_t channel);

    // Throws `std::invalid_argument` for no targets, a rate that is not positive or more keys than `Track3D::kMaxKeys`.
    [[nodiscard]] static Clip3D fromMorphSequence(const MorphSequence& sequence);

    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }
    [[nodiscard]] float getDuration() const noexcept {
        return duration;
    }
    [[nodiscard]] std::span<const Track3D> getTracks() const noexcept {
        return tracks;
    }

    // The events in the order of their times.
    [[nodiscard]] std::span<const animation::Event> getEvents() const noexcept {
        return events;
    }

    // The numbers that a sample writes: the components of every track, one after another in the order of the tracks.
    [[nodiscard]] std::size_t getValueCount() const noexcept {
        return valueCount;
    }

    // The place of the first number of a track in what a sample writes. Throws `std::out_of_range` for a track the clip lacks.
    [[nodiscard]] std::size_t getValueOffset(std::size_t track) const;
    [[nodiscard]] std::optional<std::size_t> findTrack(std::string_view target, std::string_view property) const noexcept;

    // The bytes that the keys of every track take.
    [[nodiscard]] std::size_t getMemorySize() const noexcept;

    // Writes the value of every track at a time into `values`, which holds at least `getValueCount()` numbers, with one cursor for each track that keeps its key from one sample to the next. A time before zero or after the end gives the values at the ends. Allocates nothing. Throws `std::invalid_argument` for buffers that are too small, and what `Track3D::sample` throws.
    void sample(float time, std::span<float> values, std::span<std::size_t> cursors) const;

    [[nodiscard]] Clip3D renamed(std::string value) const;

    // Returns the part from `start` to `end`, moved to start at zero, with its events. Throws `std::invalid_argument` for ends that are not finite, not in order or past the clip.
    [[nodiscard]] Clip3D trimmed(float start, float end) const;

    // Returns this clip followed by `next`, whose tracks join the tracks of the same property and target and whose events follow. A track of one clip alone holds its value through the other. Throws `std::invalid_argument` for tracks of one property that differ in type, interpolation or count of components.
    [[nodiscard]] Clip3D joined(const Clip3D& next) const;

    // Returns the clip with keys at a fixed rate for every track that interpolates, while tracks of steps keep their keys. Throws what `Track3D::resampled` throws.
    [[nodiscard]] Clip3D resampled(float framesPerSecond) const;

    // Returns the clip with the fewest keys that bring back every value within `tolerance`, as `Track3D::optimized` describes.
    [[nodiscard]] Clip3D optimized(float tolerance) const;

    // Returns the clip with fewer keys and with its values in 16-bit steps where that keeps them within `tolerance`, in the units of each track and in radians for rotations. Tracks whose range is too large for steps that fine, and tracks of booleans, strings and Bezier curves, keep their floats.
    [[nodiscard]] Clip3D compressed(float tolerance) const;

    // Returns the clip relative to the pose of `reference` at `time`, which `PoseSampler3D::sampleAdditive` adds over another pose as an additive layer: positions and other values less the reference, scales divided by it and rotations turned back by it. Tracks of booleans and strings stay as they are. Throws `std::invalid_argument` for a track that the reference lacks.
    [[nodiscard]] Clip3D toAdditive(const Clip3D& reference, float time) const;

    // Returns the clip of the skeleton of `from` moved onto the skeleton of `to` by the bones of the humanoid profile that both maps give. Each bone of `to` turns in the space of the body as its bone of `from` turns, measured from the pose where every limb points as the profile stands, arms out to the sides and legs straight down, so skeletons whose rest poses, bone axes and proportions differ move alike. The hips move by the change of their place, scaled by the height of the hips over the feet, the other bones keep the lengths of `to`, and scales carry over as a ratio to the rest scale. The new tracks hold keys at the rate of `options`, the tracks of the clip that move no bone of `from` stay as they are, and the events carry over. Throws `std::invalid_argument` for a rate that is not positive, an ignored bone that the skeleton lacks, a bone that the clip moves and the map of `from` leaves out, unless it stands above the hips, a bone of the profile that the clip moves and the map of `to` lacks without a bone below it, a bone track of another type than `PoseSampler3D` takes, and a skeleton that does not stand with its head over its hips and its legs apart.
    [[nodiscard]] Clip3D retargeted(const BoneMap3D& from, const BoneMap3D& to, const Retargeting& options) const;

  private:
    // How much farther than its numbers a rotation may turn in radians: four numbers that each move by an error move the quaternion by up to twice as much, and a rotation turns twice as far as its quaternion.
    static constexpr float kTurnPerQuantizationError = 4.0F;

    std::string name;
    std::vector<Track3D> tracks;
    std::vector<animation::Event> events;
    std::vector<std::size_t> offsets;
    std::size_t valueCount = 0;
    float duration = 0.0F;
};

} // namespace haylen::animation3d
