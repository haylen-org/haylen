#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/Loop.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation {

// A tree of blend nodes that mixes the clips of one state of a state graph from its parameters, which the animators of 2D and of 3D share: clips, blends of two and of three inputs, an additive input over a base, a one-shot that fades a clip in over a base and out again, a scale and a seek of time, a pick of one input by index with a crossfade, and blend spaces of one and of two dimensions, whose points of two dimensions a Delaunay triangulation joins. Any node may take a mask of bones, which the clips under it move by their weights, and named trees of the graph join a tree as subtrees. A tree evaluates into a flat list of leaves, the clips with their weights, which a target blends: the override leaves by weights that it normalizes for each bone, so the bones that a mask leaves out take the inputs beside it, and then the additive leaves.
class BlendTree final {
  public:
    // The most nodes that one tree holds, which bounds the work of a description that names its subtrees again and again.
    static constexpr std::size_t kMaxNodes = 4096;

    enum class Kind : std::uint8_t {
        Clip,
        Blend2,
        Blend3,
        Add,
        OneShot,
        TimeScale,
        Seek,
        Select,
        BlendSpace,
        Tree,
    };

    // What a node reads a parameter as, which `ParameterSlot` checks against the parameter of the graph.
    enum class Use : std::uint8_t {
        Number,
        Vector,
        Trigger,
    };

    // The weights of bones by their names, from 0 to 1, where an empty mask moves every bone.
    using Mask = std::map<std::string, float, std::less<>>;

    // Finds the slot of the value of a parameter that the reader names for a use, and fails through the reader for a parameter that the graph lacks or of another kind.
    using ParameterSlot = core::FunctionRef<std::size_t(const core::JsonReader& name, Use use)>;

    // The seconds of one pass of a clip that a target holds, which a one-shot lasts.
    using ClipDuration = core::FunctionRef<float(std::string_view clip)>;

    struct Node {
        Kind kind = Kind::Clip;
        std::vector<std::size_t> inputs{};

        // The places of the points of a blend space, sorted for one dimension, and the corners of the triangles of a blend space of two dimensions, three for each triangle, with the points on its hull in order around it.
        std::vector<math::Vec2> points{};
        std::vector<std::size_t> triangles{};
        std::vector<std::size_t> hull{};

        // The slot of the parameter that the node reads, or nothing for a node that keeps a constant value.
        std::optional<std::size_t> by{};

        // The weight of an additive input, the scale of time, or the speed of a clip, without a parameter.
        float value = 1.0F;
        std::string clip{};
        Loop loop = Loop::Loop;

        // The seconds that a one-shot fades in and out, or that a pick of an input crossfades.
        float fadeIn = 0.0F;
        float fadeOut = 0.0F;
        bool sync = false;

        // The mask of the bones that a clip moves, the product of the masks of the nodes above it, as an index into the masks of the tree.
        std::size_t mask = 0;

        // The first clip under a one-shot, whose pass it lasts.
        std::size_t firstClip = 0;
    };

    // A clip that a target blends in one update: the clip node that it comes from, which names it across updates, its weight among the leaves, its speed, whether it adds to the pose, its mask, where it jumps to in its clip, and the node whose leaves keep step with the heaviest of them.
    struct Leaf {
        std::size_t node = 0;
        std::string_view clip{};
        float weight = 0.0F;
        float speed = 1.0F;
        Loop loop = Loop::Loop;
        bool additive = false;
        const Mask* mask = nullptr;
        std::optional<float> seek{};
        std::optional<std::size_t> group{};

        // The name of the leaf among the leaves of every tree of a graph, which a player sets.
        std::uint64_t key = 0;
    };

    // The value that a parameter takes once every tree that plays read it: 0 for a trigger that fired one-shots, and -1 for a seek that was carried out.
    struct Answer {
        std::size_t slot = 0;
        float value = 0.0F;
    };

    // The time that the one-shots and the picks of a tree keep for one player, one entry for each node.
    struct Playback {
        struct Entry {
            bool active = false;
            float elapsed = 0.0F;
            float duration = 0.0F;

            // The part of the pose that a one-shot held as it fired, which its fade in starts from.
            float entered = 0.0F;
            std::size_t current = 0;
            std::optional<std::size_t> previous{};
            bool restart = false;
        };

        std::vector<Entry> entries{};
    };

    // Reads a node, which is the name of a clip or an object with `node`, and the named trees that a node of the kind `tree` takes in, from the object `trees` of the graph or nothing. Throws `std::invalid_argument` through the reader, which names the node at fault.
    [[nodiscard]] static BlendTree parse(const core::JsonReader& root, const std::optional<core::JsonReader>& trees, ParameterSlot parameter);

    [[nodiscard]] const std::vector<Node>& getNodes() const noexcept {
        return nodes;
    }
    [[nodiscard]] const std::vector<Mask>& getMasks() const noexcept {
        return masks;
    }

    // Every clip of the tree, once each.
    [[nodiscard]] std::vector<std::string> getClipNames() const;

    // A playback of the tree from its start.
    [[nodiscard]] Playback makePlayback() const;

    // Appends the leaves of the tree for the values of a player to `leaves`, each weighed by `weight`, moving the time of its one-shots and picks by the seconds, and appends the triggers that fired and the seeks that it carried out to `answers`, which the player applies after its last tree, so one press reaches every one-shot that it fires. It skips every input that shows nothing, which keeps no time.
    void evaluate(const std::vector<float>& values, Playback& playback, float deltaSeconds, float weight, ClipDuration duration, std::vector<Leaf>& leaves, std::vector<Answer>& answers) const;

  private:
    class Parser;

    // What the nodes above a node hand it: its weight, the scale of its time, whether it adds, where its clips jump to and which node keeps them in step.
    struct Reach {
        float weight = 1.0F;
        float speed = 1.0F;
        bool additive = false;

        // The time that the app asks the clips to jump to, or else whether they start again, each from the end that its speed leaves.
        std::optional<float> seek{};
        bool restart = false;
        std::optional<std::size_t> group{};
    };

    // The state of one evaluation.
    struct Pass {
        const std::vector<float>& values;
        Playback& playback;
        float deltaSeconds;
        ClipDuration duration;
        std::vector<Leaf>& leaves;
        std::vector<Answer>& answers;
    };

    void visit(std::size_t index, const Reach& reach, Pass& pass) const;
    [[nodiscard]] static float getShotShare(const Node& node, const Playback::Entry& entry) noexcept;
    void visitOneShot(std::size_t index, const Reach& reach, Pass& pass) const;
    void visitSelect(std::size_t index, const Reach& reach, Pass& pass) const;
    void visitLine(const Node& node, const Reach& reach, Pass& pass) const;
    void visitPlane(const Node& node, const Reach& reach, Pass& pass) const;

    // Hands an input its share of the weight of the node, unless the share shows nothing.
    void visitShare(std::size_t input, float share, const Reach& reach, Pass& pass) const;

    // The time that a clip jumps to for a seek, which a clip that loops wraps around its ends and a clip that plays once stops at its end.
    [[nodiscard]] static float placeSeek(const Node& clip, float seek, float duration) noexcept;

    // The number that a node reads, its parameter or its constant value.
    [[nodiscard]] static float readValue(const Node& node, const std::vector<float>& values) noexcept;

    std::vector<Node> nodes;
    std::vector<Mask> masks;
    std::size_t root = 0;
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::BlendTree::Kind> : EnumTable<haylen::animation::BlendTree::Kind> {
    static constexpr std::array<Entry, 10> kNames{{{"clip", Value::Clip}, {"blend2", Value::Blend2}, {"blend3", Value::Blend3}, {"add", Value::Add}, {"oneShot", Value::OneShot}, {"timeScale", Value::TimeScale}, {"seek", Value::Seek}, {"select", Value::Select}, {"blendSpace", Value::BlendSpace}, {"tree", Value::Tree}}};
};

template <> struct EnumNames<haylen::animation::BlendTree::Use> : EnumTable<haylen::animation::BlendTree::Use> {
    static constexpr std::array<Entry, 3> kNames{{{"number", Value::Number}, {"vector", Value::Vector}, {"trigger", Value::Trigger}}};
};

} // namespace haylen::core
