#include "haylen/animation/StateGraphPlayer.hpp"

#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::animation {

void StateGraphPlayer::describe(core::TypeBuilder<StateGraphPlayer>& type) {
    type.name("StateGraphPlayer");
}

StateGraphPlayer::StateGraphPlayer(std::shared_ptr<const StateGraph> stateGraph, std::shared_ptr<Target> playTarget) : graph(std::move(stateGraph)), target(std::move(playTarget)) {
    if (!target) {
        throw std::invalid_argument("A state graph player needs a target that plays clips.");
    }

    check(*graph, *target);
    bind(nullptr);
    start();
    static_cast<void>(graph->onChecking([this](const StateGraph& fresh) { check(fresh, *target); }, {.owner = following.getLifetime()}));
    static_cast<void>(graph->onReplaced([this](const StateGraph& before) { follow(before); }, {.owner = following.getLifetime()}));
    static_cast<void>(graph->onFollowed([this] { reportFollowed(); }, {.owner = following.getLifetime()}));
}

void StateGraphPlayer::check(const StateGraph& checked, const Target& checker) {
    for (const std::string& name : checked.getClipNames()) {
        if (!checker.hasClip(name)) {
            throw std::invalid_argument("The state graph plays the clip \"" + name + "\", which its target lacks.");
        }
    }

    for (const StateGraph::State& state : checked.getStates()) {
        if (state.tree && !checker.canBlend()) {
            throw std::invalid_argument("The state \"" + state.name + "\" plays a blend tree, which its target cannot blend, since it shows one clip at a time. Play the tree on a 2D or a 3D animator.");
        }
    }
}

void StateGraphPlayer::bind(const StateGraph* before) {
    std::vector<float> bound(graph->getValueCount());
    for (const StateGraph::Parameter& parameter : graph->getParameters()) {
        const StateGraph::Parameter* kept = before != nullptr ? before->findParameter(parameter.name) : nullptr;
        const bool keeps = kept != nullptr && kept->kind == parameter.kind;
        bound[parameter.slot] = keeps ? values[kept->slot] : parameter.value[0];
        if (parameter.kind == StateGraph::Kind::Vector) {
            bound[parameter.slot + 1] = keeps ? values[kept->slot + 1] : parameter.value[1];
        }
    }
    values = std::move(bound);

    std::size_t clips = 0;
    playbacks.clear();
    for (const BlendTree& tree : graph->getTrees()) {
        playbacks.push_back(tree.makePlayback());
        clips += tree.getNodes().size();
    }
    leaves.reserve(clips);
}

// A blend space starts at the point that lies nearest the direction the player faced before.
void StateGraphPlayer::start() {
    current = graph->getInitial();
    stateTime = 0.0;
    treeTime = 0.0F;
    fade = {};
    fadeTime = 0.0F;
    enteredShare = 0.0F;
    const StateGraph::State& initial = graph->getStates()[current];
    if (initial.by) {
        point = graph->pickPoint(initial, values, StateGraph::nearestPoint(initial, facing));
    }

    playState(0.0F, {});
    blendTrees(0.0F);
}

// The tree that fades out goes on by its path when the new graph still holds it, and a state that keeps its clip goes on playing it, while a changed clip starts at the share of the pass that the clip before reached.
void StateGraphPlayer::follow(const StateGraph& before) {
    const StateGraph::State& left = before.getStates()[current];
    const float share = getShare(left);
    const std::optional<std::string> faded = fadingTree ? std::optional<std::string>(before.getStates()[*fadingTree].name) : std::nullopt;
    bind(&before);
    route.clear();
    routeStep = 0;

    fadingTree.reset();
    const std::optional<std::size_t> fading = faded ? graph->findState(*faded) : std::nullopt;
    if (fading && graph->getStates()[*fading].name == *faded && graph->getStates()[*fading].tree) {
        fadingTree = fading;
    }

    const std::optional<std::size_t> kept = graph->findState(left.name);
    if (!kept || graph->getStates()[*kept].name != left.name) {
        start();
        if (!leftState) {
            leftState = left.name;
        }
        return;
    }

    current = *kept;
    const StateGraph::State& state = graph->getStates()[current];
    if (state.by) {
        point = graph->pickPoint(state, values, StateGraph::nearestPoint(state, facing));
    }

    const std::string& clip = state.by ? state.points[point].clip : state.clip;
    if (!state.tree && (left.tree || clip != playing)) {
        playState(share, {});
    }

    blendTrees(0.0F);
}

void StateGraphPlayer::reportFollowed() {
    if (const std::optional<std::string> left = std::exchange(leftState, std::nullopt)) {
        const std::string entered = getState();
        stateChanged.emit(*left, entered);
    }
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

double StateGraphPlayer::getPlayed(const StateGraph::State& state) const {
    return state.tree ? static_cast<double>(treeTime) : target->getElapsed();
}

float StateGraphPlayer::getCycle(const StateGraph::State& state) const {
    if (state.tree) {
        return playing.empty() ? 0.0F : target->getDuration(playing);
    }

    return target->getCycleDuration();
}

float StateGraphPlayer::getShare(const StateGraph::State& state) const {
    const float cycle = getCycle(state);
    if (!(cycle > 0.0F)) {
        return 0.0F;
    }

    const double played = state.tree ? static_cast<double>(treeTime) : target->getTime();
    return static_cast<float>(std::fmod(played, static_cast<double>(cycle)) / static_cast<double>(cycle));
}

bool StateGraphPlayer::hasPlayed(const StateGraph::Transition& transition) const {
    const StateGraph::State& state = graph->getStates()[current];
    return transition.exitTime <= 0.0F || getPlayed(state) >= static_cast<double>(transition.exitTime * getCycle(state));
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

// A listener or the target may replace the graph, so the names of the change are copies. A blend space starts at the point that lies nearest the direction the player faced in the state before, until its vector turns it, and a fade that syncs starts the clip at the share of a pass the clip before reached. The tree of the state left fades out from the share it had, as a tree that fades out under a clip goes on fading out, while a tree that fades out under a tree gives way to the newer one, which takes its share. A tree that still shows when its state enters comes in from the share it has with the times of its one-shots and picks, so a transition that turns back halfway never jumps.
void StateGraphPlayer::enterState(std::size_t state, const StateGraph::Fade& with) {
    const float share = with.sync ? getShare(graph->getStates()[current]) : 0.0F;
    const float faded = getFaded();
    const std::string from = getState();
    const bool leavesTree = graph->getStates()[current].tree.has_value();
    const float shown = leavesTree ? getTreeShare(faded) : 0.0F;
    const float leaving = fadingTree ? fadingShare * (1.0F - faded) : 0.0F;
    float fadingOut = fadingTree != state ? leaving : 0.0F;
    enteredShare = 0.0F;
    if (fadingTree == state) {
        enteredShare = leaving;
        fadingTree.reset();
    }
    if (leavesTree && state == current) {
        enteredShare = shown;
    } else if (leavesTree) {
        fadingTree = current;
        fadingOut += shown;
    }
    fadingShare = fadingOut;

    current = state;
    stateTime = 0.0;
    treeTime = 0.0F;
    fade = with;
    fadeTime = 0.0F;
    const StateGraph::State& entered = graph->getStates()[current];
    if (entered.tree && !(enteredShare > 0.0F)) {
        playbacks[*entered.tree] = graph->getTrees()[*entered.tree].makePlayback();
    }
    if (entered.by) {
        point = graph->pickPoint(entered, values, StateGraph::nearestPoint(entered, facing));
    }

    const std::string to = entered.name;
    playState(share, with);
    stateChanged.emit(from, to);
}

void StateGraphPlayer::enter(std::string_view state) {
    const std::size_t found = require(state);
    target->requireCharacter();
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
    target->requireCharacter();
    updating.emit(deltaSeconds);
    stateTime += static_cast<double>(deltaSeconds);
    treeTime += deltaSeconds * leadSpeed;
    fadeTime += deltaSeconds;
    const StateGraph::State& state = graph->getStates()[current];
    if (state.by) {
        const std::size_t picked = graph->pickPoint(state, values, point);
        if (picked != point) {
            const float cycle = target->getCycleDuration();
            point = picked;
            playState(cycle > 0.0F ? static_cast<float>(target->getTime() / static_cast<double>(cycle)) : 0.0F, {});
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

float StateGraphPlayer::getFaded() const {
    return fade.seconds > 0.0F ? math::Easing::apply(fade.curve, std::min(1.0F, fadeTime / fade.seconds)) : 1.0F;
}

float StateGraphPlayer::getTreeShare(float faded) const noexcept {
    return enteredShare + (1.0F - enteredShare) * faded;
}

void StateGraphPlayer::evaluateTree(std::size_t state, float share, float deltaSeconds) {
    const std::size_t tree = *graph->getStates()[state].tree;
    const std::size_t first = leaves.size();
    // clang-format off
    const auto duration = [this](std::string_view clip) {
        return target->getDuration(clip);
    };
    // clang-format on
    graph->getTrees()[tree].evaluate(values, playbacks[tree], deltaSeconds, share, duration, leaves, answers);
    for (std::size_t index = first; index < leaves.size(); ++index) {
        BlendTree::Leaf& leaf = leaves[index];
        leaf.key = (static_cast<std::uint64_t>(state) << 32U) | static_cast<std::uint64_t>(leaf.node);
        if (leaf.group) {
            leaf.group = state * BlendTree::kMaxNodes + *leaf.group;
        }
    }
}

// The tree of the state that plays comes in from the share it had along the curve of the fade that entered it, the tree that fades out goes out from the share it had, and the clip of the target under them takes the rest of the weight.
void StateGraphPlayer::blendTrees(float deltaSeconds) {
    leaves.clear();
    answers.clear();
    const float faded = getFaded();
    const float entering = getTreeShare(faded);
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
        evaluateTree(current, entering, deltaSeconds);
        weight += entering;
    }

    // Both trees read a trigger or a seek before it goes back, so a press during a crossfade fires the shot of the tree that comes in too, which reads nothing while the fade still gives it no share.
    const bool waits = graph->getStates()[current].tree && !(entering > 0.0F);
    if (!waits) {
        for (const BlendTree::Answer& answer : answers) {
            values[answer.slot] = answer.value;
        }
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
