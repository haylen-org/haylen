#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "model/GltfRepacker.hpp"

namespace haylen::tools::model {

// Prepares the animations of a glTF file, as the key `animation` of the `models` profiles of `haylen.json` asks: it cuts the one animation of a file into named clips, leaves out the tracks of the transforms that the clips do not keep, takes the walk of the root of each skeleton across the ground out of the clips, gives the tracks keys at a fixed rate, drops the keys that the others bring back within an error and keeps the rotations and morph weights in 16-bit steps, in this order. The morph weights and the properties that `KHR_animation_pointer` names besides the transforms of nodes always stay.
class ClipPreparer final {
  public:
    // The transforms of nodes that a clip may leave out.
    enum class Transform : std::uint8_t {
        Translation,
        Rotation,
        Scale,
    };

    // A named clip that the animation of a file holds from one time to another in seconds.
    struct Cut {
        std::string name;
        double start = 0.0;
        double end = 0.0;
    };

    // What a preparation does to the animations, each part off by default. The type `ClipPreparation` of the type registry describes the numbers and the flags, and the clips and the tracks come beside them.
    struct Options {
        // The clips to cut, or none to keep the animations of the file whole.
        std::vector<Cut> clips;
        // The transforms that the clips keep, or none for all of them.
        std::vector<Transform> tracks;
        // The keys that every track that interpolates takes in a second, or 0 to keep the keys of the file.
        double sampleRate = 0.0;
        // The largest error that dropped keys and 16-bit steps leave, in meters and radians, or 0 to keep every key.
        double maxError = 0.0;
        // Whether the rotations and the morph weights take normalized 16-bit steps, half the bytes of floats.
        bool quantizeClips = false;
        // Whether the clips play in place, without the walk of the root of each skeleton.
        bool inPlace = false;

        static void describe(core::TypeBuilder<Options>& type);

        // Whether the options change anything, so a file without them keeps its animations as they are.
        [[nodiscard]] bool changesClips() const noexcept {
            return !clips.empty() || !tracks.empty() || sampleRate > 0.0 || maxError > 0.0 || quantizeClips || inPlace;
        }
    };

    // Writes the animations of the document again into the file of the repacker, whose `write` then takes them as rewritten. Throws `std::invalid_argument` with a sentence that names the file for clips of a file that does not hold exactly one animation, for a clip that does not lie in it and for clips or tracks that would move the animations that the behavior graphs of the file start.
    static void prepare(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Options& options);

  private:
    // The size of a normalized 16-bit step, which is also the most that a value moves in all: half a step in the file, and half a step again in the track of the app, whose steps are finer.
    static constexpr float kStep = 1.0F / 32767.0F;
    // How much farther than the numbers of a quaternion a rotation may turn in radians, since four numbers that move by one step each move the quaternion by two, and a rotation turns twice as far as its quaternion.
    static constexpr float kTurnPerStep = 4.0F;

    // A channel of an animation with its keys, whether its values are booleans, which stay unsigned bytes, and whether the format takes them as normalized integers, as it takes rotations and morph weights.
    struct Channel {
        std::size_t index = 0;
        std::optional<std::size_t> node;
        std::optional<Transform> transform;
        bool boolean = false;
        bool normalizes = false;
        animation3d::Track3D track;
    };

    // The keys that a channel writes, and whether they take 16-bit steps.
    struct Edit {
        animation3d::Track3D track;
        bool steps = false;
    };

    ClipPreparer(GltfRepacker& target, const gltf::GltfDocument3D& source, const Options& requested) : repacker(target), document(source), options(requested) {}

    [[nodiscard]] core::Json writeAnimation(std::size_t animation, const std::vector<Channel>& channels, const Cut& cut);
    [[nodiscard]] core::Json writeSampler(const Channel& channel, const Edit& edited);
    [[nodiscard]] std::size_t writeTimes(std::span<const float> times);
    void checkCut(const Cut& cut, double duration) const;
    [[nodiscard]] std::vector<Channel> readChannels(std::size_t animation) const;
    [[nodiscard]] Edit edit(const Channel& channel, const Cut& cut, const std::set<std::size_t>& walkers) const;
    [[nodiscard]] bool takesSteps(const Channel& channel, const animation3d::Track3D& track) const;

    // The joints that carry each skeleton across the ground, the highest joint of each skin that the channels move.
    [[nodiscard]] std::set<std::size_t> findWalkers(const std::vector<Channel>& channels) const;
    [[nodiscard]] std::size_t getDepth(std::size_t node) const;
    [[nodiscard]] std::size_t countDescendants(std::size_t node) const;
    [[nodiscard]] animation3d::Track3D pin(const animation3d::Track3D& track, std::size_t node) const;
    // Returns the track with a key at the time, where it holds its last value, so a clip keeps its length.
    [[nodiscard]] static animation3d::Track3D holdUntil(const animation3d::Track3D& track, float time);
    // The values as normalized shorts, the bytes of an accessor.
    [[nodiscard]] static std::vector<std::uint8_t> toShorts(std::span<const float> values);
    // The type of the accessor that holds the values of a track, which gives the weights of morph targets one after another.
    [[nodiscard]] static gltf::GltfAccessor3D::Type getAccessorType(animation3d::Track3D::Type type);
    [[nodiscard]] static std::optional<Transform> findTransform(const gltf::GltfAnimation3D::Channel& channel, const std::optional<gltf::GltfAnimationPointer3D>& pointer);

    GltfRepacker& repacker;
    const gltf::GltfDocument3D& document;
    const Options& options;
    std::map<std::vector<float>, std::size_t> writtenTimes;
};

} // namespace haylen::tools::model

namespace haylen::core {

template <> struct EnumNames<haylen::tools::model::ClipPreparer::Transform> : EnumTable<haylen::tools::model::ClipPreparer::Transform> {
    static constexpr std::array<Entry, 3> kNames{{{"translation", Value::Translation}, {"rotation", Value::Rotation}, {"scale", Value::Scale}}};
};

} // namespace haylen::core
