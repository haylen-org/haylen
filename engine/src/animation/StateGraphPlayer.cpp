#include "haylen/animation/StateGraphPlayer.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::animation {

StateGraphPlayer::StateGraphPlayer(std::shared_ptr<const StateGraph> stateGraph, std::shared_ptr<Target> playTarget) : graph(std::move(stateGraph)), target(std::move(playTarget)), values(graph->getValueCount()) {
    if (!target) {
        throw std::invalid_argument("A state graph player needs a target that plays clips.");
    }

    for (const std::string& name : graph->getClipNames()) {
        if (!target->hasClip(name)) {
            throw std::invalid_argument("The state graph plays the clip \"" + name + "\", which its target lacks.");
        }
    }

    for (const StateGraph::Parameter& parameter : graph->getParameters()) {
        values[parameter.slot] = parameter.value[0];
        if (parameter.kind == StateGraph::Kind::Vector) {
            values[parameter.slot + 1] = parameter.value[1];
        }
    }

    current = graph->getInitial();
    const StateGraph::State& start = graph->getStates()[current];
    if (start.by) {
        point = graph->pickPoint(start, values, 0);
    }

    playState(false, {});
}

const StateGraph::Parameter& StateGraphPlayer::find(std::string_view name, StateGraph::Kind kind) const {
    const StateGraph::Parameter* parameter = graph->findParameter(name);
    if (parameter == nullptr) {
        throw std::invalid_argument("The state graph has no parameter \"" + std::string(name) + "\".");
    }

    if (parameter->kind != kind) {
        throw std::invalid_argument("The parameter \"" + std::string(name) + "\" is a " + std::string(core::EnumNames<StateGraph::Kind>::name(parameter->kind)) + ", not a " + std::string(core::EnumNames<StateGraph::Kind>::name(kind)) + ".");
    }

    return *parameter;
}

void StateGraphPlayer::setNumber(std::string_view name, float value) {
    values[find(name, StateGraph::Kind::Number).slot] = value;
}

void StateGraphPlayer::setBoolean(std::string_view name, bool value) {
    values[find(name, StateGraph::Kind::Boolean).slot] = value ? 1.0F : 0.0F;
}

void StateGraphPlayer::setVector(std::string_view name, math::Vec2 value) {
    const std::size_t slot = find(name, StateGraph::Kind::Vector).slot;
    values[slot] = value.x;
    values[slot + 1] = value.y;
}

void StateGraphPlayer::trigger(std::string_view name) {
    values[find(name, StateGraph::Kind::Trigger).slot] = 1.0F;
}

float StateGraphPlayer::getNumber(std::string_view name) const {
    return values[find(name, StateGraph::Kind::Number).slot];
}

bool StateGraphPlayer::getBoolean(std::string_view name) const {
    return values[find(name, StateGraph::Kind::Boolean).slot] != 0.0F;
}

math::Vec2 StateGraphPlayer::getVector(std::string_view name) const {
    const std::size_t slot = find(name, StateGraph::Kind::Vector).slot;
    return {values[slot], values[slot + 1]};
}

void StateGraphPlayer::playState(bool keepTime, const StateGraph::Fade& fade) {
    const float cycle = keepTime ? target->getCycleDuration() : 0.0F;
    const float share = cycle > 0.0F ? target->getTime() / cycle : 0.0F;
    const StateGraph::State& state = graph->getStates()[current];
    if (state.by) {
        facing = state.points[point].at;
        playing = state.points[point].clip;
    } else {
        playing = state.clip;
    }

    target->play(playing, share, fade);
}

// A blend space starts at the point that lies nearest the direction the player faced in the state before, until its vector turns it, and a fade that syncs starts the clip at the share of a pass the clip before reached.
void StateGraphPlayer::enterState(std::size_t state, const StateGraph::Fade& fade) {
    const std::string from = getState();
    current = state;
    stateTime = 0.0F;
    const StateGraph::State& entered = graph->getStates()[current];
    if (entered.by) {
        point = graph->pickPoint(entered, values, StateGraph::nearestPoint(entered, facing));
    }

    playState(fade.sync, fade);
    stateChanged.emit(from, entered.name);
}

void StateGraphPlayer::enter(std::string_view state) {
    const std::optional<std::size_t> found = graph->findState(state);
    if (!found) {
        throw std::invalid_argument("The state graph has no state \"" + std::string(state) + "\".");
    }

    enterState(*found, {});
}

void StateGraphPlayer::update(float deltaSeconds) {
    updating.emit(deltaSeconds);
    stateTime += deltaSeconds;
    const StateGraph::State& state = graph->getStates()[current];
    if (state.by) {
        const std::size_t picked = graph->pickPoint(state, values, point);
        if (picked != point) {
            point = picked;
            playState(true, {});
        }
    }

    // The first transition that may fire wins, and it consumes the triggers its condition reads.
    for (const StateGraph::Transition& transition : graph->getTransitions()) {
        if (transition.from ? *transition.from != current : transition.to == current) {
            continue;
        }

        if (transition.exitTime > 0.0F && target->getElapsed() < transition.exitTime * target->getCycleDuration()) {
            continue;
        }

        if (transition.condition && !graph->evaluate(*transition.condition, values)) {
            continue;
        }

        for (const std::size_t slot : transition.triggers) {
            values[slot] = 0.0F;
        }

        enterState(transition.to, transition.fade);
        return;
    }
}

} // namespace haylen::animation
