#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::nodes3d {

BehaviorPlayer3D::BehaviorPlayer3D(std::shared_ptr<const BehaviorGraph3D> source, BehaviorTarget3D& object, const Options& settings) : graph(std::move(source)), target(object), options(settings), random(settings.seed) {
    if (options.maxOperations == 0 || options.maxDelays == 0 || options.maxInterpolations == 0) {
        throw std::invalid_argument("The limits of a behavior graph need to be 1 or more.");
    }

    animations.resize(target.getAnimationCount());
    state.resize(graph->getStateSize());
    evaluated.resize(graph->getNodes().size());
    values.reserve(graph->getValues().size());
    for (const BehaviorGraphData3D::Constant& constant : graph->getValues()) {
        values.push_back(resolve(constant));
    }

    for (const BehaviorGraphData3D::Variable& variable : graph->getData().variables) {
        variables.push_back(resolve(variable.value));
    }

    for (const BehaviorGraphData3D::Event& event : graph->getData().events) {
        std::vector<BehaviorValue3D>& sockets = eventValues.emplace_back();
        for (const BehaviorGraphData3D::Socket& socket : event.sockets) {
            sockets.push_back(resolve(socket.value));
        }
    }
}

void BehaviorPlayer3D::update(double seconds) {
    if (!problem.empty()) {
        return;
    }

    operations = 0;
    if (started) {
        now += std::max(seconds, 0.0);
    } else {
        started = true;
        const std::array<BehaviorValue3D, 1> start{beginEvent()};
        fire(BehaviorGraph3D::Trigger::Kind::Start, 0, start);
    }

    deliverWaiting();
    const double sinceLast = ticked ? now - lastTick : std::numeric_limits<double>::quiet_NaN();
    const std::array<BehaviorValue3D, 3> tick{BehaviorValue3D::fromFloat(now), BehaviorValue3D::fromFloat(sinceLast), beginEvent()};
    ticked = true;
    lastTick = now;
    fire(BehaviorGraph3D::Trigger::Kind::Tick, 0, tick);
    advance(variableInterpolations, true);
    advance(propertyInterpolations, false);
    applyDelays();
    advanceAnimations();
}

std::span<const BehaviorValue3D> BehaviorPlayer3D::getEventValues(std::size_t event) const {
    return eventValues.at(event);
}

void BehaviorPlayer3D::emit(std::size_t event, std::span<const BehaviorValue3D> sent) {
    checkEvent(event, sent);
    const bool full = waiting.size() >= kMaxWaiting || waitingValues.size() + sent.size() >= BehaviorGraph3D::kMaxValues;
    if (problem.empty() && full) {
        throw std::logic_error(std::format("The behavior graph cannot take the event \"{}\", since {} events wait for its next update already. A graph takes no update while its behavior is paused or its node is off, so send it events only while it runs.", graph->getData().events[event].id, waiting.size()));
    }

    queue(event, sent);
}

void BehaviorPlayer3D::select(const Selection& selection) {
    checkNode(selection.node);
    if (!problem.empty()) {
        return;
    }

    const BehaviorValue3D none = BehaviorValue3D::getDefault(BehaviorValue3D::Type::Float3);
    waiting.push_back({
        .kind = BehaviorGraph3D::Trigger::Kind::Select,
        .node = selection.node,
        .controller = selection.controller,
        .ray = {selection.point ? BehaviorValue3D::fromVec3(*selection.point) : none, selection.origin ? BehaviorValue3D::fromVec3(*selection.origin) : none},
    });
}

void BehaviorPlayer3D::hover(std::int32_t controller, std::optional<std::size_t> node) {
    if (node) {
        checkNode(*node);
    }

    // A pointer that stays where it is, which an app reports in every frame, moves nothing.
    const auto last = std::ranges::find_if(waiting.rbegin(), waiting.rend(), [controller](const Waiting& event) { return event.kind == BehaviorGraph3D::Trigger::Kind::HoverIn && event.controller == controller; });
    const auto held = std::ranges::find(hovered, controller, &std::pair<std::int32_t, std::size_t>::first);
    const std::optional<std::size_t> under = held != hovered.end() ? std::optional(held->second) : std::nullopt;
    if (!problem.empty() || node == (last != waiting.rend() ? last->node : under)) {
        return;
    }

    waiting.push_back({.kind = BehaviorGraph3D::Trigger::Kind::HoverIn, .node = node, .controller = controller});
}

void BehaviorPlayer3D::setVariable(std::size_t variable, const BehaviorValue3D& value) {
    if (variable >= variables.size()) {
        throw std::invalid_argument(std::format("The behavior graph holds {} variables and none at the index {}.", variables.size(), variable));
    }

    if (value.type != variables[variable].type) {
        throw std::invalid_argument(std::format("The variable \"{}\" of the behavior graph needs a value of the type \"{}\".", graph->getData().variables[variable].name, core::EnumNames<BehaviorValue3D::Type>::name(variables[variable].type)));
    }

    std::erase_if(variableInterpolations, [variable](const Interpolation& interpolation) { return interpolation.variable == variable; });
    variables[variable] = value;
}

void BehaviorPlayer3D::send(std::size_t event, std::span<const BehaviorValue3D> sent) {
    queue(event, sent);
    target.sendEvent(event, sent);
}

bool BehaviorPlayer3D::isMoving() const noexcept {
    if (!problem.empty()) {
        return false;
    }

    const bool ticks = std::ranges::any_of(graph->getTriggers(), [](const BehaviorGraph3D::Trigger& trigger) { return trigger.kind == BehaviorGraph3D::Trigger::Kind::Tick; });
    return !started || ticks || !waiting.empty() || !delays.empty() || !variableInterpolations.empty() || !propertyInterpolations.empty() || playingCount > 0;
}

bool BehaviorPlayer3D::interpolateVariable(std::size_t variable, const BehaviorValue3D& value, const Motion& motion, BehaviorGraph3D::Flow done) {
    if (!isPlayable(motion) || variableInterpolations.size() >= options.maxInterpolations) {
        return false;
    }

    std::erase_if(variableInterpolations, [variable](const Interpolation& interpolation) { return interpolation.variable == variable; });
    variableInterpolations.push_back({.number = nextNumber++, .variable = variable, .start = now, .motion = motion, .from = variables[variable], .to = value, .done = done});
    return true;
}

bool BehaviorPlayer3D::interpolateProperty(const BehaviorTarget3D::Property& property, const BehaviorValue3D& value, const Motion& motion, BehaviorGraph3D::Flow done) {
    if (!isPlayable(motion) || propertyInterpolations.size() >= options.maxInterpolations) {
        return false;
    }

    std::erase_if(propertyInterpolations, [&property](const Interpolation& interpolation) { return interpolation.property.id == property.id; });
    propertyInterpolations.push_back({.number = nextNumber++, .property = property, .start = now, .motion = motion, .from = getProperty(property), .to = value, .done = done});
    return true;
}

BehaviorReference3D BehaviorPlayer3D::addDelay(std::uint32_t node, double duration, BehaviorGraph3D::Flow done) {
    if (!std::isfinite(duration) || duration < 0.0 || delays.size() >= options.maxDelays) {
        return {};
    }

    const Delay delay{.time = now + duration, .number = nextNumber++, .node = node, .done = done};
    const auto position = std::ranges::upper_bound(delays, delay.time, {}, &Delay::time);
    delays.insert(position, delay);
    return {.kind = BehaviorReference3D::Kind::Delay, .id = delay.number};
}

void BehaviorPlayer3D::cancelDelay(const BehaviorReference3D& delay) {
    if (delay.kind == BehaviorReference3D::Kind::Delay) {
        std::erase_if(delays, [&delay](const Delay& entry) { return entry.number == delay.id; });
    }
}

void BehaviorPlayer3D::cancelDelays(std::uint32_t node) {
    std::erase_if(delays, [node](const Delay& entry) { return entry.node == node; });
}

bool BehaviorPlayer3D::startAnimation(const BehaviorReference3D& animation, double start, double end, double speed, BehaviorGraph3D::Flow done) {
    if (!holdsAnimation(animation) || !std::isfinite(start) || std::isnan(end) || !std::isfinite(speed) || speed <= 0.0) {
        return false;
    }

    Animation& entry = animations[static_cast<std::size_t>(animation.id)];
    playingCount += entry.playing ? 0 : 1;
    entry = {.playing = true, .number = nextNumber++, .created = now, .start = start, .end = end, .stop = end, .speed = speed, .endDone = done, .playhead = entry.playhead, .virtualPlayhead = entry.virtualPlayhead};
    return true;
}

bool BehaviorPlayer3D::stopAnimation(const BehaviorReference3D& animation) {
    if (!holdsAnimation(animation)) {
        return false;
    }

    Animation& entry = animations[static_cast<std::size_t>(animation.id)];
    playingCount -= entry.playing ? 1 : 0;
    entry.playing = false;
    return true;
}

bool BehaviorPlayer3D::stopAnimationAt(const BehaviorReference3D& animation, double time, BehaviorGraph3D::Flow done) {
    if (!holdsAnimation(animation) || std::isnan(time)) {
        return false;
    }

    Animation& entry = animations[static_cast<std::size_t>(animation.id)];
    if (entry.playing) {
        entry.stop = time;
        entry.stopDone = done;
    }

    return true;
}

void BehaviorPlayer3D::stopPropagation(const BehaviorReference3D& event, bool immediate) {
    if (event.kind != BehaviorReference3D::Kind::Event || event.id != currentEvent) {
        return;
    }

    stopped = true;
    stoppedAtOnce = stoppedAtOnce || immediate;
}

std::optional<BehaviorTarget3D::Property> BehaviorPlayer3D::findProperty(std::string_view pointer) {
    const std::optional<BehaviorTarget3D::Property> own = findOwnProperty(pointer);
    return own ? own : target.findProperty(pointer);
}

BehaviorValue3D BehaviorPlayer3D::getProperty(const BehaviorTarget3D::Property& property) {
    return (property.id >> 63U) != 0 ? getOwnProperty(property) : target.getProperty(property);
}

void BehaviorPlayer3D::setProperty(const BehaviorTarget3D::Property& property, const BehaviorValue3D& value) {
    std::erase_if(propertyInterpolations, [&property](const Interpolation& interpolation) { return interpolation.property.id == property.id; });
    target.setProperty(property, value);
}

BehaviorValue3D BehaviorPlayer3D::resolve(const BehaviorGraphData3D::Constant& constant) {
    if (constant.pointer.empty()) {
        return constant.value;
    }

    const std::optional<BehaviorTarget3D::Property> property = findProperty(constant.pointer);
    return property && property->type == BehaviorValue3D::Type::Ref ? getProperty(*property) : BehaviorValue3D::getDefault(BehaviorValue3D::Type::Ref);
}

std::optional<BehaviorTarget3D::Property> BehaviorPlayer3D::findOwnProperty(std::string_view pointer) const {
    constexpr std::string_view kRoot = "/extensions/KHR_interactivity/";
    constexpr std::string_view kAnimations = "/animations/";

    // clang-format off
    const auto readNumber = [](std::string_view& rest) -> std::optional<std::uint64_t> {
        std::uint64_t number = 0;
        const auto [end, error] = std::from_chars(rest.data(), rest.data() + rest.size(), number);
        if (error != std::errc() || (rest.front() == '0' && end != rest.data() + 1)) {
            return std::nullopt;
        }

        rest.remove_prefix(static_cast<std::size_t>(end - rest.data()));
        return number;
    };
    // clang-format on

    if (pointer.starts_with(kAnimations)) {
        std::string_view rest = pointer.substr(kAnimations.size());
        const std::optional<std::uint64_t> index = readNumber(rest);
        if (!index || *index >= animations.size() || !rest.starts_with(kRoot)) {
            return std::nullopt;
        }

        const std::optional<Own> named = AnimationPaths::fromName(rest.substr(kRoot.size()));
        return named ? std::optional(makeOwn(*named, *index, *named == Own::Playing ? BehaviorValue3D::Type::Bool : BehaviorValue3D::Type::Float)) : std::nullopt;
    }

    if (!pointer.starts_with(kRoot)) {
        return std::nullopt;
    }

    std::string_view rest = pointer.substr(kRoot.size());
    if (const std::optional<Own> limit = LimitPaths::fromName(rest)) {
        return makeOwn(*limit, 0, BehaviorValue3D::Type::Int);
    }

    const bool ofDelay = rest.starts_with("delays/");
    if (!ofDelay && !rest.starts_with("events/")) {
        return std::nullopt;
    }

    rest.remove_prefix(rest.find('/') + 1);
    const std::optional<std::uint64_t> number = readNumber(rest);
    if (!number || !rest.empty()) {
        return std::nullopt;
    }

    const bool holds = ofDelay ? std::ranges::find(delays, *number, &Delay::number) != delays.end() : *number > 0 && *number < nextNumber;
    return holds ? std::optional(makeOwn(ofDelay ? Own::Delay : Own::Event, *number, BehaviorValue3D::Type::Ref)) : std::nullopt;
}

BehaviorValue3D BehaviorPlayer3D::getOwnProperty(const BehaviorTarget3D::Property& property) const {
    // clang-format off
    const auto toInt = [](std::size_t count) {
        return BehaviorValue3D::fromInt(static_cast<std::int32_t>(std::min<std::size_t>(count, std::numeric_limits<std::int32_t>::max())));
    };
    // clang-format on

    const std::uint64_t number = property.id & 0xFFFFFFFFFFFFULL;
    const auto index = static_cast<std::size_t>(number);
    switch (static_cast<Own>((property.id >> 48U) & 0x7FFFU)) {
    case Own::Playing:
        return BehaviorValue3D::fromBool(animations[index].playing);
    case Own::FirstKey:
        return BehaviorValue3D::fromFloat(target.getAnimationRange(index).start);
    case Own::LastKey:
        return BehaviorValue3D::fromFloat(target.getAnimationRange(index).end);
    case Own::Playhead:
        return BehaviorValue3D::fromFloat(animations[index].playhead);
    case Own::VirtualPlayhead:
        return BehaviorValue3D::fromFloat(animations[index].virtualPlayhead);
    case Own::Delay:
        return BehaviorValue3D::fromReference({.kind = BehaviorReference3D::Kind::Delay, .id = number});
    case Own::Event:
        return BehaviorValue3D::fromReference({.kind = BehaviorReference3D::Kind::Event, .id = number});
    case Own::MaxAnimations:
        return toInt(std::max<std::size_t>(animations.size(), 1));
    case Own::MaxDelays:
        return toInt(options.maxDelays);
    case Own::MaxPropertyInterpolations:
    case Own::MaxVariableInterpolations:
        return toInt(options.maxInterpolations);
    }

    return BehaviorValue3D::getDefault(property.type);
}

BehaviorTarget3D::Property BehaviorPlayer3D::makeOwn(Own own, std::uint64_t index, BehaviorValue3D::Type type) noexcept {
    return {.id = (1ULL << 63U) | (static_cast<std::uint64_t>(own) << 48U) | (index & 0xFFFFFFFFFFFFULL), .type = type};
}

// The events that arrive while these run wait for the next update.
void BehaviorPlayer3D::deliverWaiting() {
    std::swap(waiting, delivering);
    std::swap(waitingValues, deliveringValues);
    waiting.clear();
    waitingValues.clear();
    for (const Waiting& event : delivering) {
        if (!problem.empty()) {
            break;
        }

        if (event.kind == BehaviorGraph3D::Trigger::Kind::Select) {
            deliverSelection(event);
        } else if (event.kind == BehaviorGraph3D::Trigger::Kind::HoverIn) {
            deliverHover(event);
        } else {
            const std::size_t count = eventValues[event.event].size();
            deliveringValues[event.firstValue + count] = beginEvent();
            fire(event.kind, event.event, std::span(deliveringValues).subspan(event.firstValue, count + 1));
        }
    }
}

void BehaviorPlayer3D::deliverSelection(const Waiting& event) {
    const std::array<BehaviorValue3D, 5> outputs{BehaviorValue3D::fromReference({.kind = BehaviorReference3D::Kind::Node, .id = *event.node}), BehaviorValue3D::fromInt(event.controller), event.ray[0], event.ray[1], beginEvent()};
    for (std::optional<std::size_t> node = event.node; node && !stopped; node = target.getParent(*node)) {
        fire(BehaviorGraph3D::Trigger::Kind::Select, *node, outputs);
    }
}

// The nodes that hold both the node that the pointer left and the one that it entered hear nothing, since the pointer stays within them.
void BehaviorPlayer3D::deliverHover(const Waiting& event) {
    const auto entry = std::ranges::find(hovered, event.controller, &std::pair<std::int32_t, std::size_t>::first);
    const std::optional<std::size_t> left = entry != hovered.end() ? std::optional(entry->second) : std::nullopt;
    if (left == event.node) {
        return;
    }

    if (!event.node) {
        hovered.erase(entry);
    } else if (left) {
        entry->second = *event.node;
    } else {
        hovered.emplace_back(event.controller, *event.node);
    }

    listHolders(left, leaving);
    listHolders(event.node, entering);
    while (!leaving.empty() && !entering.empty() && leaving.back() == entering.back()) {
        leaving.pop_back();
        entering.pop_back();
    }

    climb(BehaviorGraph3D::Trigger::Kind::HoverOut, event.controller, left, leaving);
    climb(BehaviorGraph3D::Trigger::Kind::HoverIn, event.controller, event.node, entering);
}

void BehaviorPlayer3D::listHolders(std::optional<std::size_t> node, std::vector<std::size_t>& holders) const {
    holders.clear();
    for (; node; node = target.getParent(*node)) {
        holders.push_back(*node);
    }
}

void BehaviorPlayer3D::climb(BehaviorGraph3D::Trigger::Kind kind, std::int32_t controller, std::optional<std::size_t> from, const std::vector<std::size_t>& holders) {
    if (!from) {
        return;
    }

    const std::array<BehaviorValue3D, 3> outputs{BehaviorValue3D::fromReference({.kind = BehaviorReference3D::Kind::Node, .id = *from}), BehaviorValue3D::fromInt(controller), beginEvent()};
    for (const std::size_t node : holders) {
        if (stopped) {
            return;
        }

        fire(kind, node, outputs);
    }
}

void BehaviorPlayer3D::checkNode(std::size_t node) const {
    if (node >= target.getNodeCount()) {
        throw std::invalid_argument(std::format("The model holds {} nodes and none at the index {}.", target.getNodeCount(), node));
    }
}

// The reference of the event follows its values, and the delivery fills it in.
void BehaviorPlayer3D::queue(std::size_t event, std::span<const BehaviorValue3D> sent) {
    if (!problem.empty()) {
        return;
    }

    if (waitingValues.size() + sent.size() >= BehaviorGraph3D::kMaxValues) {
        problem = std::format("The behavior graph stopped, since its events of one update hold more than {} values. Check the loop that sends the event \"{}\".", BehaviorGraph3D::kMaxValues, graph->getData().events[event].id);
        return;
    }

    waiting.push_back({.kind = BehaviorGraph3D::Trigger::Kind::Event, .event = event, .firstValue = waitingValues.size()});
    waitingValues.insert(waitingValues.end(), sent.begin(), sent.end());
    waitingValues.push_back(BehaviorValue3D::getDefault(BehaviorValue3D::Type::Ref));
}

void BehaviorPlayer3D::checkEvent(std::size_t event, std::span<const BehaviorValue3D> sent) const {
    const std::vector<BehaviorGraphData3D::Event>& events = graph->getData().events;
    if (event >= events.size()) {
        throw std::invalid_argument(std::format("The behavior graph holds {} events and none at the index {}.", events.size(), event));
    }

    const std::vector<BehaviorGraphData3D::Socket>& sockets = events[event].sockets;
    if (sent.size() != sockets.size()) {
        throw std::invalid_argument(std::format("The event \"{}\" of the behavior graph needs {} values and got {}.", events[event].id, sockets.size(), sent.size()));
    }

    for (std::size_t index = 0; index < sockets.size(); ++index) {
        if (sent[index].type != sockets[index].value.value.type) {
            throw std::invalid_argument(std::format("The value \"{}\" of the event \"{}\" needs the type \"{}\".", sockets[index].id, events[event].id, core::EnumNames<BehaviorValue3D::Type>::name(sockets[index].value.value.type)));
        }
    }
}

BehaviorValue3D BehaviorPlayer3D::beginEvent() {
    currentEvent = nextNumber++;
    stopped = false;
    stoppedAtOnce = false;
    return BehaviorValue3D::fromReference({.kind = BehaviorReference3D::Kind::Event, .id = currentEvent});
}

void BehaviorPlayer3D::fire(BehaviorGraph3D::Trigger::Kind kind, std::size_t index, std::span<const BehaviorValue3D> outputs) {
    // clang-format off
    const auto heard = std::ranges::equal_range(graph->getTriggers(), std::pair(kind, index), {}, [](const BehaviorGraph3D::Trigger& trigger) {
        return std::pair(trigger.kind, trigger.index);
    });
    // clang-format on
    for (const BehaviorGraph3D::Trigger& trigger : heard) {
        if (stoppedAtOnce || !problem.empty()) {
            return;
        }

        const BehaviorGraph3D::Node& node = graph->getNodes()[trigger.node];
        if (trigger.carriesValues) {
            std::copy_n(outputs.begin(), std::min<std::size_t>(outputs.size(), node.outputCount), values.begin() + static_cast<std::ptrdiff_t>(node.firstOutput));
        }

        run({.node = trigger.node});
    }
}

// The flows that a node activates join the list in the order of their calls, and turning them around makes the first one the next to run.
void BehaviorPlayer3D::run(BehaviorGraph3D::Flow flow) {
    if (flow.node == BehaviorGraph3D::kNone) {
        return;
    }

    steps.clear();
    steps.push_back({.node = flow.node, .entry = flow.entry});
    while (!steps.empty()) {
        const Step step = steps.back();
        steps.pop_back();
        if (!countOperation(step.node)) {
            return;
        }

        ++activation;
        const BehaviorGraph3D::Node& node = graph->getNodes()[step.node];
        if (!node.code) {
            continue;
        }

        const std::size_t first = steps.size();
        BehaviorCall3D call(*this, step.node);
        node.code->activate(call, step.entry, step.step);
        std::reverse(steps.begin() + static_cast<std::ptrdiff_t>(first), steps.end());
    }
}

// The nodes that a node reads come before it in the graph, so the list only holds each path back through the graph and never a loop.
void BehaviorPlayer3D::evaluate(std::uint32_t node) {
    pending.clear();
    pending.push_back(node);
    while (!pending.empty()) {
        const std::uint32_t current = pending.back();
        if (!isStale(current)) {
            pending.pop_back();
            continue;
        }

        const std::size_t count = pending.size();
        const BehaviorGraph3D::Node& entry = graph->getNodes()[current];
        for (std::size_t index = 0; index < entry.inputCount; ++index) {
            const std::uint32_t source = graph->getInputs()[entry.firstInput + index].node;
            if (source != BehaviorGraph3D::kNone && isStale(source)) {
                pending.push_back(source);
            }
        }

        if (pending.size() > count) {
            continue;
        }

        pending.pop_back();
        evaluated[current] = activation;
        if (entry.code && countOperation(current)) {
            BehaviorCall3D call(*this, current);
            entry.code->evaluate(call);
        }
    }
}

bool BehaviorPlayer3D::isStale(std::uint32_t node) const noexcept {
    return graph->getNodes()[node].pure && evaluated[node] != activation;
}

bool BehaviorPlayer3D::countOperation(std::uint32_t node) {
    if (!problem.empty()) {
        return false;
    }

    // An operation of many sockets or of a long configuration costs more, as the work it does.
    const BehaviorGraph3D::Node& entry = graph->getNodes()[node];
    operations += 1 + (entry.inputCount + entry.outputCount + entry.flowCount) / 16 + (entry.code ? entry.code->getExtraCost() : 0);
    if (operations <= options.maxOperations) {
        return true;
    }

    problem = std::format("The behavior graph ran {} operations in one update without an end and stopped at the node {}, \"{}\". Check the loop that leads to that node.", options.maxOperations, node, entry.operation);
    return false;
}

bool BehaviorPlayer3D::isPlayable(const Motion& motion) noexcept {
    const bool lasts = std::isfinite(motion.duration) && motion.duration >= 0.0;
    const bool curves = std::isfinite(motion.first.x) && std::isfinite(motion.first.y) && std::isfinite(motion.second.x) && std::isfinite(motion.second.y);
    return lasts && curves && motion.first.x >= 0.0F && motion.first.x <= 1.0F && motion.second.x >= 0.0F && motion.second.x <= 1.0F;
}

// The flow of an interpolation that ends may end others or start new ones, so the numbers of those that run are taken first and each one is found again.
void BehaviorPlayer3D::advance(std::vector<Interpolation>& interpolations, bool ofVariables) {
    running.clear();
    for (const Interpolation& interpolation : interpolations) {
        running.push_back(interpolation.number);
    }

    for (const std::uint64_t number : running) {
        const auto entry = std::ranges::lower_bound(interpolations, number, {}, &Interpolation::number);
        if (!problem.empty() || entry == interpolations.end() || entry->number != number) {
            continue;
        }

        const double elapsed = now - entry->start;
        const double progress = elapsed / entry->motion.duration;
        if (progress <= 0.0) {
            continue;
        }

        const bool ends = std::isnan(progress) || progress >= 1.0;
        BehaviorValue3D value = entry->to;
        if (!ends) {
            const float share = math::Easing::cubicBezier(static_cast<float>(progress), entry->motion.first.x, entry->motion.first.y, entry->motion.second.x, entry->motion.second.y);
            value = entry->from.interpolate(entry->to, static_cast<double>(share), entry->motion.slerp);
        }

        if (ofVariables) {
            variables[entry->variable] = value;
        } else {
            target.setProperty(entry->property, value);
        }

        ++activation;
        if (ends) {
            const BehaviorGraph3D::Flow done = entry->done;
            interpolations.erase(entry);
            run(done);
        }
    }
}

// The delays stand in the order of their times. A delay that a flow of another one schedules waits for the next update.
void BehaviorPlayer3D::applyDelays() {
    const std::uint64_t first = nextNumber;
    while (problem.empty() && !delays.empty() && delays.front().time <= now && delays.front().number < first) {
        const BehaviorGraph3D::Flow done = delays.front().done;
        delays.erase(delays.begin());
        run(done);
    }
}

void BehaviorPlayer3D::advanceAnimations() {
    const std::uint64_t first = nextNumber;
    for (std::size_t index = 0; index < animations.size() && playingCount > 0; ++index) {
        Animation& animation = animations[index];
        if (!animation.playing || animation.number >= first || !problem.empty()) {
            continue;
        }

        const bool forward = animation.start < animation.end;
        const double moved = (now - animation.created) * animation.speed;
        const double time = animation.start + (forward ? moved : -moved);
        double shown = time;
        std::optional<BehaviorGraph3D::Flow> done;
        const bool stopsBetween = forward ? animation.stop >= animation.start && animation.stop < animation.end : animation.stop <= animation.start && animation.stop > animation.end;
        if (animation.start == animation.end) {
            shown = animation.start;
            done = animation.endDone;
        } else if (stopsBetween && (forward ? time >= animation.stop : time <= animation.stop)) {
            shown = animation.stop;
            done = animation.stopDone;
        } else if (forward ? time >= animation.end : time <= animation.end) {
            // A speed that carries the time past every number reaches an end without a time of its own, where the animation shows its start.
            shown = std::isfinite(animation.end) ? animation.end : animation.start;
            done = animation.endDone;
        }

        if (done) {
            animation.playing = false;
            --playingCount;
        }

        showAnimation(index, shown);
        ++activation;
        if (done) {
            run(*done);
        }
    }
}

// A time past the last key repeats the animation, where the last key itself belongs to the pass that it ends.
void BehaviorPlayer3D::showAnimation(std::size_t index, double time) {
    const double length = target.getAnimationRange(index).end;
    double shown = 0.0;
    if (length > 0.0) {
        const double pass = time > 0.0 ? std::ceil((time - length) / length) : std::floor(time / length);
        shown = std::clamp(time - pass * length, 0.0, length);
    }

    animations[index].virtualPlayhead = time;
    animations[index].playhead = shown;
    target.applyAnimation(index, shown);
}

bool BehaviorPlayer3D::holdsAnimation(const BehaviorReference3D& animation) const noexcept {
    return animation.kind == BehaviorReference3D::Kind::Animation && animation.id < animations.size();
}

} // namespace haylen::nodes3d
