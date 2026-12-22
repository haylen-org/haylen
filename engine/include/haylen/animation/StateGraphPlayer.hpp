#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/StateGraph.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation {

// Runs a state graph on a target that plays the clips its states name, such as a sprite animator, one sprite of an animated batch, one layer of a 2D animator or a 3D animator. A player keeps the values of the parameters and the state, picks the point of a blend space by its vector, and takes the first transition whose source, exit time and condition allow it on each update, consuming the triggers its condition reads. It switches the clips of its target and never advances it, so the target updates as it always does.
class StateGraphPlayer final {
  public:
    // What a player drives, which each animator of both dimensions implements for itself.
    class Target {
      public:
        virtual ~Target() = default;

        [[nodiscard]] virtual bool hasClip(std::string_view name) const = 0;

        // The time in the clip playing, whose share of one pass a blend space carries to the clip of the point it changes to.
        [[nodiscard]] virtual float getTime() const = 0;

        // The seconds of the clip playing that played since it started, which keep growing past the ends of a clip that loops, and which exit times measure.
        [[nodiscard]] virtual float getElapsed() const = 0;

        // The seconds of one pass of the clip playing, which exit times are shares of.
        [[nodiscard]] virtual float getCycleDuration() const = 0;

        // Plays a clip in a loop from a share of one pass, 0 at its start, crossfading from the clip before as the fade says where the target blends clips.
        virtual void play(const std::string& clip, float share, const StateGraph::Fade& fade) = 0;
    };

    // Starts in the initial state. Throws `std::invalid_argument` when the target lacks a clip that a state plays.
    StateGraphPlayer(std::shared_ptr<const StateGraph> stateGraph, std::shared_ptr<Target> playTarget);

    // Each throws `std::invalid_argument` for a parameter the graph lacks or of another kind.
    void setNumber(std::string_view name, float value);
    void setBoolean(std::string_view name, bool value);
    void setVector(std::string_view name, math::Vec2 value);
    void trigger(std::string_view name);
    [[nodiscard]] float getNumber(std::string_view name) const;
    [[nodiscard]] bool getBoolean(std::string_view name) const;
    [[nodiscard]] math::Vec2 getVector(std::string_view name) const;

    // Emits `updating` for the sources of parameters, then takes at most one transition and keeps the point of a blend space in step with its vector. The time counts how long the state has lasted.
    void update(float deltaSeconds);

    // Enters a state at once, from its start. Throws `std::invalid_argument` for a state the graph lacks.
    void enter(std::string_view state);

    [[nodiscard]] const std::string& getState() const noexcept {
        return graph->getStates()[current].name;
    }
    [[nodiscard]] float getStateTime() const noexcept {
        return stateTime;
    }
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
    [[nodiscard]] const StateGraph::Parameter& find(std::string_view name, StateGraph::Kind kind) const;

    // Plays the clip of the current state from its start, or at the share of a pass the clip before it reached.
    void playState(bool keepTime, const StateGraph::Fade& fade);
    void enterState(std::size_t state, const StateGraph::Fade& fade);

    std::shared_ptr<const StateGraph> graph;
    std::shared_ptr<Target> target;
    std::vector<float> values;
    std::size_t current = 0;
    std::size_t point = 0;

    // The direction of the last point played, which a blend space that the player enters starts from.
    math::Vec2 facing{};
    std::string playing;
    float stateTime = 0.0F;
};

} // namespace haylen::animation
