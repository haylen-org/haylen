#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation {

// Runs a state graph on a target that plays the clips its states name, such as a sprite animator, one sprite of an animated batch, one layer of a 2D animator or a 3D animator. A player keeps the values of the parameters and the state, picks the point of a directional blend space by its vector, evaluates the blend tree of a state into the leaves that a target blends, and takes the first transition whose source, exit time and condition allow it on each update, consuming the triggers its condition reads, or the next transition of the way that `travel` follows. It switches the clips of its target and hands it the leaves of its trees, and never advances it, so the target updates as it always does. A player follows `StateGraph::replace` of its graph, such as the reload of a changed file: it refuses a graph that its target cannot play, as its constructor does, and then keeps the values of the parameters that the new graph names with the same kind and its state where the new graph holds a state of that path, with its time and the clip it plays unless the state plays another one now, or enters the initial state otherwise, while a way that `travel` follows ends.
class StateGraphPlayer final : public std::enable_shared_from_this<StateGraphPlayer> {
  public:
    static void describe(core::TypeBuilder<StateGraphPlayer>& type);

    // What a player drives, which each animator of both dimensions implements for itself.
    class Target {
      public:
        virtual ~Target() = default;

        // Throws `std::logic_error` once the character that the target plays on is gone, such as a sprite that left its batch, which every update and entry of the player asks first. A target whose character stays as long as the target never throws.
        virtual void requireCharacter() const {}

        [[nodiscard]] virtual bool hasClip(std::string_view name) const = 0;

        // Whether the target blends the leaves of blend trees, the leaves that add to the pose among them, which a target that shows one frame at a time does not.
        [[nodiscard]] virtual bool canBlend() const = 0;

        // The seconds of one pass of a clip of the target.
        [[nodiscard]] virtual float getDuration(std::string_view clip) const = 0;

        // The time in the clip playing, whose share of one pass a blend space carries to the clip of the point it changes to, which a target that counts it past the end of a pass, such as a sprite animator, lets grow.
        [[nodiscard]] virtual double getTime() const = 0;

        // The seconds of the clip playing that played since it started, which keep growing past the ends of a clip that loops, and which exit shares measure.
        [[nodiscard]] virtual double getElapsed() const = 0;

        // The seconds of one pass of the clip playing, which exit shares are shares of.
        [[nodiscard]] virtual float getCycleDuration() const = 0;

        // Plays a clip in a loop from a share of one pass, 0 at its start and past 1 for a blend space whose target counts its passes, crossfading from the clip before as the fade says where the target blends clips.
        virtual void play(const std::string& clip, double share, const StateGraph::Fade& fade) = 0;

        // Blends the leaves of the trees of the states that play over the clip that the target plays, which the leaves take the share `weight` of together, from 0 to 1, in every update of the player. The target lets go of the clip it plays once the leaves take the whole weight, and an empty list of no weight ends the blend. Only a target that `canBlend` gets leaves.
        virtual void blend(std::span<const BlendTree::Leaf> leaves, float weight) = 0;
    };

    // Starts in the initial state. Throws `std::invalid_argument` when the target lacks a clip that a state plays, or cannot blend the tree of a state.
    StateGraphPlayer(std::shared_ptr<const StateGraph> stateGraph, std::shared_ptr<Target> playTarget);

    // Each throws `std::invalid_argument` for a parameter the graph lacks or of another kind, and the setters for a value that is not finite.
    void setNumber(std::string_view name, float value);
    void setBoolean(std::string_view name, bool value);
    void setVector(std::string_view name, math::Vec2 value);
    void trigger(std::string_view name);
    [[nodiscard]] float getNumber(std::string_view name) const;
    [[nodiscard]] bool getBoolean(std::string_view name) const;
    [[nodiscard]] math::Vec2 getVector(std::string_view name) const;

    // Emits `updating` for the sources of parameters, then takes at most one transition, keeps the point of a blend space in step with its vector and hands the target the leaves of the trees that play. The time counts how long the state has lasted. Throws as `Target::requireCharacter` does.
    void update(float deltaSeconds);

    // Enters a state, or the initial state of a machine, at once, from its start, and ends a way that `travel` follows. Throws `std::invalid_argument` for a state the graph lacks, and as `Target::requireCharacter` does.
    void enter(std::string_view state);

    // Moves toward a state, or the initial state of a machine, along the fewest transitions of the graph, taking each one in an update once the exit share of its state played, whatever its condition says, while the other transitions wait until the player arrives or `enter` ends the way. Throws `std::invalid_argument` for a state the graph lacks or that no transitions lead to.
    void travel(std::string_view state);

    // Whether the player follows a way that `travel` set.
    [[nodiscard]] bool isTraveling() const noexcept {
        return !route.empty();
    }

    // The path of the state, with the machines that hold it in front.
    [[nodiscard]] const std::string& getState() const noexcept {
        return graph->getStates()[current].name;
    }
    [[nodiscard]] double getStateTime() const noexcept {
        return stateTime;
    }

    // The clip that plays, which is the heaviest clip of the tree of a state that plays one.
    [[nodiscard]] const std::string& getClip() const noexcept {
        return playing;
    }
    [[nodiscard]] const StateGraph& getGraph() const noexcept {
        return *graph;
    }

    // Emits the state left and the state entered.
    core::Signal<std::string_view, std::string_view> stateChanged;

    // Emits the seconds of each update before the update reads a parameter, so code that computes a condition the graph cannot express sets its parameters there, once per update of the player.
    core::Signal<float> updating;

  private:
    // Throws `std::invalid_argument` when the target lacks a clip that a state of the graph plays, or cannot blend the tree of a state.
    static void check(const StateGraph& checked, const Target& checker);

    // Moves the player from the graph that `StateGraph::replace` replaced to the graph that took its place, as the class says.
    void follow(const StateGraph& before);

    // Tells the state that `follow` entered once every player follows the graph.
    void reportFollowed();

    // Sets the values of the parameters, the playbacks of the trees and the room of the leaves for the graph, keeping the values of the parameters that `before` names with the same kind.
    void bind(const StateGraph* before);

    // Enters the initial state from its start, as the player starts.
    void start();

    [[nodiscard]] const StateGraph::Parameter& find(std::string_view name, StateGraph::Kind kind) const;
    [[nodiscard]] std::size_t require(std::string_view state) const;

    // Plays the clip of the current state from a share of one pass, crossfading as the fade says.
    void playState(double share, const StateGraph::Fade& with);
    void enterState(std::size_t state, const StateGraph::Fade& with);

    // The seconds that the state played and the seconds of one pass of its clip, the heaviest clip of a tree, which exit shares measure.
    [[nodiscard]] double getPlayed(const StateGraph::State& state) const;
    [[nodiscard]] float getCycle(const StateGraph::State& state) const;
    [[nodiscard]] bool hasPlayed(const StateGraph::Transition& transition) const;

    // The share of one pass of the clip of the state that played, which a fade that syncs starts the next clip at.
    [[nodiscard]] double getShare(const StateGraph::State& state) const;

    // The share of the fade that entered the state, along its curve, and the share that the tree of the state shows for it.
    [[nodiscard]] float getFaded() const;
    [[nodiscard]] float getTreeShare(float faded) const noexcept;

    // Evaluates the trees of the state that plays and of the state that fades out into the leaves of the target.
    void blendTrees(float deltaSeconds);

    // Appends the leaves of the tree of a state by the share, named for the state.
    void evaluateTree(std::size_t state, float share, float deltaSeconds);

    std::shared_ptr<const StateGraph> graph;
    std::shared_ptr<Target> target;
    std::vector<float> values;
    std::size_t current = 0;
    std::size_t point = 0;

    // The direction of the last point played, which a blend space that the player enters starts from.
    math::Vec2 facing{};
    std::string playing;
    double stateTime = 0.0;

    // The seconds that the heaviest clip of the tree of the state played, at the speed that it had in each update.
    double treeTime = 0.0;

    // The time of the trees of the graph, the leaves of an update and the parameters that its trees answered, whose room the next update reuses, the state of a tree that fades out under the state that plays with the share it fades out from, the fade of the state that plays with its seconds so far, and whether the target blends leaves.
    std::vector<BlendTree::Playback> playbacks;
    std::vector<BlendTree::Leaf> leaves;
    std::vector<BlendTree::Answer> answers;
    std::optional<std::size_t> fadingTree;
    float fadingShare = 0.0F;

    // The share that the tree of the current state had when its state entered, which a fade grows to the whole.
    float enteredShare = 0.0F;
    StateGraph::Fade fade{};
    float fadeTime = 0.0F;
    bool blending = false;

    // The speed of the heaviest clip of the tree that plays, which moves `treeTime`.
    float leadSpeed = 1.0F;

    // The transitions of a way that `travel` follows, and the next one to take.
    std::vector<std::size_t> route;
    std::size_t routeStep = 0;

    // The state left by a replaced graph without it, until `reportFollowed` tells it.
    std::optional<std::string> leftState;

    // The owner of the slots that follow the replacements of the graph.
    core::LifetimeSource following;
};

} // namespace haylen::animation
