#include "haylen/animation/StateGraphPlayer.hpp"

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "haylen/math/Easing.hpp"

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

    std::size_t clips = 0;
    for (const StateGraph::State& state : graph->getStates()) {
        if (!state.tree) {
            continue;
        }

        const BlendTree& tree = graph->getTrees()[*state.tree];
        if (!target->canBlend(false)) {
            throw std::invalid_argument("The state \"" + state.name + "\" plays a blend tree, which its target cannot blend, since it shows one clip at a time. Play the tree on a 2D or a 3D animator.");
        }
        if (tree.hasAdditive() && !target->canBlend(true)) {
            throw std::invalid_argument("The state \"" + state.name + "\" plays a blend tree that adds clips to the pose, which its target cannot add. Play the tree on a 3D animator, or blend its clips without \"add\".");
        }

        clips += tree.getNodes().size();
    }

    for (const BlendTree& tree : graph->getTrees()) {
        playbacks.push_back(tree.makePlayback());
    }

    leaves.reserve(clips);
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

    playState(0.0F, {});
    blendTrees(0.0F);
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

std::size_t StateGraphPlayer::require(std::string_view state) const {
    const std::optional<std::size_t> found = graph->findState(state);
    if (!found) {
        throw std::invalid_argument("The state graph has no state \"" + std::string(state) + "\".");
    }

    return *found;
}

void StateGraphPlayer::setNumber(std::string_view name, float value) {
    const std::size_t slot = find(name, StateGraph::Kind::Number).slot;
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The parameter \"" + std::string(name) + "\" needs a finite number.");
    }

    values[slot] = value;
}

void StateGraphPlayer::setBoolean(std::string_view name, bool value) {
    values[find(name, StateGraph::Kind::Boolean).slot] = value ? 1.0F : 0.0F;
}

void StateGraphPlayer::setVector(std::string_view name, math::Vec2 value) {
    const std::size_t slot = find(name, StateGraph::Kind::Vector).slot;
    if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
        throw std::invalid_argument("The parameter \"" + std::string(name) + "\" needs a vector of finite numbers.");
    }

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

float StateGraphPlayer::getPlayed() const {
    return graph->getStates()[current].tree ? stateTime * leadSpeed : target->getElapsed();
}

float StateGraphPlayer::getCycle() const {
    if (graph->getStates()[current].tree) {
        return playing.empty() ? 0.0F : target->getDuration(playing);
    }

    return target->getCycleDuration();
}

float StateGraphPlayer::getShare() const {
    const float cycle = getCycle();
    if (!(cycle > 0.0F)) {
        return 0.0F;
    }

    return graph->getStates()[current].tree ? std::fmod(getPlayed(), cycle) / cycle : target->getTime() / cycle;
}

bool StateGraphPlayer::hasPlayed(const StateGraph::Transition& transition) const {
    return transition.exitTime <= 0.0F || getPlayed() >= transition.exitTime * getCycle();
}

// A tree state plays no clip of the target, whose leaves `blendTrees` hands it.
void StateGraphPlayer::playState(float share, const StateGraph::Fade& with) {
    const StateGraph::State& state = graph->getStates()[current];
    if (state.tree) {
        return;
    }

    if (state.by) {
        facing = state.points[point].at;
        playing = state.points[point].clip;
    } else {
        playing = state.clip;
    }

    target->play(playing, share, with);
}

// A blend space starts at the point that lies nearest the direction the player faced in the state before, until its vector turns it, and a fade that syncs starts the clip at the share of a pass the clip before reached. The tree of the state left fades out from the share it had, as a tree that fades out under a clip goes on fading out, while a tree that fades out under a tree gives way to the newer one.
void StateGraphPlayer::enterState(std::size_t state, const StateGraph::Fade& with) {
    const float share = with.sync ? getShare() : 0.0F;
    const float faded = fade.seconds > 0.0F ? math::Easing::apply(fade.curve, std::min(1.0F, fadeTime / fade.seconds)) : 1.0F;
    const std::string from = getState();
    if (graph->getStates()[current].tree) {
        fadingTree = current;
        fadingShare = faded;
    } else if (fadingTree) {
        fadingShare *= 1.0F - faded;
    }
    if (fadingTree == state) {
        fadingTree.reset();
    }

    current = state;
    stateTime = 0.0F;
    fade = with;
    fadeTime = 0.0F;
    const StateGraph::State& entered = graph->getStates()[current];
    if (entered.tree) {
        playbacks[*entered.tree] = graph->getTrees()[*entered.tree].makePlayback();
    }
    if (entered.by) {
        point = graph->pickPoint(entered, values, StateGraph::nearestPoint(entered, facing));
    }

    playState(share, with);
    stateChanged.emit(from, entered.name);
}

void StateGraphPlayer::enter(std::string_view state) {
    const std::size_t found = require(state);
    route.clear();
    enterState(found, {});
}

void StateGraphPlayer::travel(std::string_view state) {
    const std::size_t found = require(state);
    std::optional<std::vector<std::size_t>> way = graph->findRoute(current, found);
    if (!way) {
        throw std::invalid_argument("No transitions of the state graph lead from the state \"" + getState() + "\" to \"" + std::string(state) + "\".");
    }

    route = std::move(*way);
    routeStep = 0;
}

void StateGraphPlayer::update(float deltaSeconds) {
    updating.emit(deltaSeconds);
    stateTime += deltaSeconds;
    fadeTime += deltaSeconds;
    const StateGraph::State& state = graph->getStates()[current];
    if (state.by) {
        const std::size_t picked = graph->pickPoint(state, values, point);
        if (picked != point) {
            const float cycle = target->getCycleDuration();
            point = picked;
            playState(cycle > 0.0F ? target->getTime() / cycle : 0.0F, {});
        }
    }

    // A way that `travel` follows takes its next transition once the state played its exit time, and ends when the app enters a state off the way.
    if (!route.empty()) {
        const StateGraph::Transition& next = graph->getTransitions()[route[routeStep]];
        if (!next.leaves(current)) {
            route.clear();
        } else if (hasPlayed(next)) {
            ++routeStep;
            if (routeStep == route.size()) {
                route.clear();
            }

            enterState(next.to, next.fade);
        }

        blendTrees(deltaSeconds);
        return;
    }

    // The first transition that may fire wins, and it consumes the triggers its condition reads.
    for (const StateGraph::Transition& transition : graph->getTransitions()) {
        if (!transition.leaves(current) || !hasPlayed(transition)) {
            continue;
        }

        if (transition.condition && !graph->evaluate(*transition.condition, values)) {
            continue;
        }

        for (const std::size_t slot : transition.triggers) {
            values[slot] = 0.0F;
        }

        enterState(transition.to, transition.fade);
        break;
    }

    blendTrees(deltaSeconds);
}

void StateGraphPlayer::evaluateTree(std::size_t state, float share, float deltaSeconds) {
    const std::size_t tree = *graph->getStates()[state].tree;
    const std::size_t first = leaves.size();
    // clang-format off
    const auto duration = [this](std::string_view clip) {
        return target->getDuration(clip);
    };
    // clang-format on
    graph->getTrees()[tree].evaluate(values, playbacks[tree], deltaSeconds, share, duration, leaves);
    for (std::size_t index = first; index < leaves.size(); ++index) {
        leaves[index].key = (static_cast<std::uint64_t>(state) << 32U) | static_cast<std::uint64_t>(leaves[index].node);
    }
}

// The tree of the state that plays comes in along the curve of the fade that entered it, the tree that fades out goes out from the share it had, and the clip of the target under them takes the rest of the weight.
void StateGraphPlayer::blendTrees(float deltaSeconds) {
    leaves.clear();
    const float faded = fade.seconds > 0.0F ? math::Easing::apply(fade.curve, std::min(1.0F, fadeTime / fade.seconds)) : 1.0F;
    float weight = 0.0F;
    if (fadingTree) {
        const float share = fadingShare * (1.0F - faded);
        if (share > 0.0F) {
            evaluateTree(*fadingTree, share, deltaSeconds);
            weight += share;
        } else {
            fadingTree.reset();
        }
    }

    const std::size_t first = leaves.size();
    if (graph->getStates()[current].tree) {
        evaluateTree(current, faded, deltaSeconds);
        weight += faded;
    }

    // The heaviest clip of the tree that plays names the clip of the player and measures its exit times.
    const BlendTree::Leaf* lead = nullptr;
    for (std::size_t index = first; index < leaves.size(); ++index) {
        if (!leaves[index].additive && (lead == nullptr || leaves[index].weight > lead->weight)) {
            lead = &leaves[index];
        }
    }
    if (lead != nullptr) {
        playing.assign(lead->clip);
        leadSpeed = std::abs(lead->speed);
    }

    if (weight > 0.0F || !leaves.empty()) {
        target->blend(leaves, std::min(1.0F, weight));
        blending = true;
    } else if (blending) {
        target->blend({}, 0.0F);
        blending = false;
    }
}

} // namespace haylen::animation
