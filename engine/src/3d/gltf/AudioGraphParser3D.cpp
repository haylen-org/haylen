#include "3d/gltf/AudioGraphParser3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/gltf/FormatNames3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::gltf {

using audio::SoundGraph;
using Kind = SoundGraph::Kind;

GltfAudioGraph3D AudioGraphParser3D::parse(const core::Json& graph, const Counts& counts) {
    AudioGraphParser3D parser;
    const auto name = graph.find("name");
    parser.data.name = name != graph.end() && name->is_string() ? name->get<std::string>() : std::string();
    try {
        parser.readNodes(graph);
        parser.readConnections(graph);
        parser.readBindings(graph, counts);
        parser.requireOrder();
        return {.graph = std::move(parser.data)};
    } catch (const std::invalid_argument& error) {
        return {.graph = {.name = std::move(parser.data.name)}, .problem = error.what()};
    }
}

void AudioGraphParser3D::readNodes(const core::Json& object) {
    const core::Json* list = findList(object, "nodes", kMaxNodes);
    if (list == nullptr || list->empty()) {
        fail("The audio graph needs at least one node in its \"nodes\".");
    }

    for (std::size_t index = 0; index < list->size(); ++index) {
        const std::string owner = std::format("The node {} of the audio graph", index);
        const core::Json& item = (*list)[index];
        if (!item.is_object()) {
            fail(owner + " is not an object.");
        }

        SoundGraph::Node node;
        node.kind = readName<FormatNames3D::AudioNodeKinds, Kind>(item, "kind", owner, std::nullopt);
        const auto label = item.find("label");
        node.label = label != item.end() && label->is_string() ? label->get<std::string>() : std::string();
        const auto bypass = item.find("bypass");
        if (bypass != item.end() && !bypass->is_boolean()) {
            fail(owner + " needs its \"bypass\" as true or false.");
        }

        node.bypass = bypass != item.end() && bypass->get<bool>();
        readParameters(item.contains("params") ? requireObject(item, "params", owner) : core::Json::object(), owner, node);
        data.nodes.push_back(std::move(node));
    }
}

void AudioGraphParser3D::readParameters(const core::Json& parameters, const std::string& owner, SoundGraph::Node& node) {
    using Interpretation = SoundGraph::ChannelInterpretation;
    using InterpretationNames = core::EnumNames<Interpretation>;
    switch (node.kind) {
    case Kind::Oscillator:
        node.waveform = readName<core::EnumNames<SoundGraph::Waveform>, SoundGraph::Waveform>(parameters, "type", owner, std::nullopt);
        node.frequency = readNumber(parameters, "frequency", owner, 440.0F, 0.0F);
        node.detune = readNumber(parameters, "detune", owner, 0.0F, std::nullopt);
        node.pulseWidth = readNumber(parameters, "pulseWidth", owner, 0.5F, 0.0F, 1.0F);
        break;
    case Kind::Gain:
        node.gain = readNumber(parameters, "gain", owner, 1.0F, 0.0F);
        node.interpolation = readName<core::EnumNames<SoundGraph::Interpolation>, SoundGraph::Interpolation>(parameters, "interpolation", owner, SoundGraph::Interpolation::Linear);
        node.duration = readNumber(parameters, "duration", owner, 0.0F, 0.0F);
        break;
    case Kind::Delay:
        node.delayTime = readNumber(parameters, "delayTime", owner, 0.0F, 0.0F);
        node.maxDelayTime = readNumber(parameters, "maxDelayTime", owner, 1.0F, 0.0F);
        break;
    case Kind::Waveshaper:
        node.amount = readNumber(parameters, "amount", owner, 0.0F, 0.0F, 1.0F);
        node.oversample = readName<FormatNames3D::Oversamples, std::uint32_t>(parameters, "oversample", owner, 1U);
        readCurve(parameters, owner, node);
        break;
    case Kind::LowShelf:
    case Kind::HighShelf:
    case Kind::Peak:
        node.gain = readNumber(parameters, "gain", owner, 0.0F, std::nullopt);
        [[fallthrough]];
    case Kind::Lowpass:
    case Kind::Highpass:
    case Kind::Bandpass:
    case Kind::Notch:
    case Kind::Allpass:
        node.frequency = readNumber(parameters, "frequency", owner, std::nullopt, 0.0F);
        node.qualityFactor = readNumber(parameters, "qualityFactor", owner, 1.0F, 0.0F);
        break;
    case Kind::ChannelSplitter:
    case Kind::ChannelMerger:
        node.channelInterpretation = readName<InterpretationNames, Interpretation>(parameters, "channelInterpretation", owner, Interpretation::Discrete);
        break;
    case Kind::ChannelMixer: {
        const auto count = parameters.find("outputChannels");
        const double channels = count != parameters.end() && count->is_number() ? count->get<double>() : 0.0;
        if (channels < 1.0 || channels != std::trunc(channels) || channels > SoundGraph::kMaxChannels) {
            fail(std::format("{} needs a whole number \"outputChannels\" from 1 to {}.", owner, SoundGraph::kMaxChannels));
        }

        node.outputChannels = static_cast<std::uint32_t>(channels);
        node.channelInterpretation = readName<InterpretationNames, Interpretation>(parameters, "channelInterpretation", owner, Interpretation::Speakers);
        break;
    }
    case Kind::AudioMixer:
        break;
    }
}

void AudioGraphParser3D::readCurve(const core::Json& parameters, const std::string& owner, SoundGraph::Node& node) {
    const auto curve = parameters.find("curve");
    if (curve == parameters.end()) {
        return;
    }

    if (!curve->is_array() || curve->size() > kMaxCurve) {
        fail(std::format("{} needs its \"curve\" as a list of up to {} numbers.", owner, kMaxCurve));
    }

    for (const core::Json& value : *curve) {
        const double level = value.is_number() ? value.get<double>() : 2.0;
        if (level < -1.0 || level > 1.0) {
            fail(owner + " needs numbers from -1 to 1 in its \"curve\".");
        }

        node.curve.push_back(static_cast<float>(level));
    }
}

void AudioGraphParser3D::readConnections(const core::Json& object) {
    const core::Json* list = findList(object, "connections", kMaxLinks);
    for (std::size_t index = 0; list != nullptr && index < list->size(); ++index) {
        const std::string owner = std::format("The connection {} of the audio graph", index);
        const core::Json& item = (*list)[index];
        const SoundGraph::Connection connection{.from = readPort(requireObject(item, "from", owner), "output", owner), .to = readPort(requireObject(item, "to", owner), "input", owner)};
        if (data.nodes[connection.to.node].kind == Kind::Oscillator) {
            fail(std::format("{} feeds the node {}, an oscillator, which takes no input.", owner, connection.to.node));
        }

        data.connections.push_back(connection);
    }
}

void AudioGraphParser3D::readBindings(const core::Json& object, const Counts& counts) {
    const core::Json* inputs = findList(object, "inputs", kMaxLinks);
    for (std::size_t index = 0; inputs != nullptr && index < inputs->size(); ++index) {
        const std::string owner = std::format("The input {} of the audio graph", index);
        const core::Json& item = (*inputs)[index];
        const SoundGraph::Input input{.source = readIndex(item, "source", owner, counts.sources), .to = readPort(item, "input", owner)};
        if (data.nodes[input.to.node].kind == Kind::Oscillator) {
            fail(std::format("{} feeds the node {}, an oscillator, which takes no input.", owner, input.to.node));
        }

        data.inputs.push_back(input);
    }

    const core::Json* outputs = findList(object, "outputs", kMaxLinks);
    for (std::size_t index = 0; outputs != nullptr && index < outputs->size(); ++index) {
        const std::string owner = std::format("The output {} of the audio graph", index);
        const core::Json& item = (*outputs)[index];
        data.outputs.push_back({.from = readPort(item, "output", owner), .emitter = readIndex(item, "emitter", owner, counts.emitters)});
    }
}

void AudioGraphParser3D::requireOrder() const {
    std::vector<std::size_t> waits(data.nodes.size(), 0);
    for (const SoundGraph::Connection& connection : data.connections) {
        ++waits[connection.to.node];
    }

    std::vector<std::size_t> ready;
    for (std::size_t node = 0; node < waits.size(); ++node) {
        if (waits[node] == 0) {
            ready.push_back(node);
        }
    }

    for (std::size_t next = 0; next < ready.size(); ++next) {
        for (const SoundGraph::Connection& connection : data.connections) {
            if (connection.from.node == ready[next] && --waits[connection.to.node] == 0) {
                ready.push_back(connection.to.node);
            }
        }
    }

    if (ready.size() < data.nodes.size()) {
        // A node that waits may only follow the loop, and a walk back through the nodes that wait ends inside it.
        const auto waiting = std::ranges::find_if(waits, [](std::size_t count) { return count > 0; });
        auto looped = static_cast<std::size_t>(waiting - waits.begin());
        for (std::size_t step = 0; step < waits.size(); ++step) {
            // clang-format off
            looped = std::ranges::find_if(data.connections, [&waits, looped](const SoundGraph::Connection& connection) {
                return connection.to.node == looped && waits[connection.from.node] > 0;
            })->from.node;
            // clang-format on
        }

        fail(std::format("The connections of the audio graph lead from the node {} back to it, which no audio graph may do.", looped));
    }
}

SoundGraph::Port AudioGraphParser3D::readPort(const core::Json& object, std::string_view key, const std::string& owner) const {
    SoundGraph::Port port{.node = readIndex(object, "node", owner, data.nodes.size())};
    const Kind kind = data.nodes[port.node].kind;
    const bool several = key == "output" ? kind == Kind::ChannelSplitter : kind == Kind::ChannelMerger;
    if (object.contains(key)) {
        port.index = readIndex(object, key, owner, several ? SoundGraph::kMaxChannels : 1);
    }

    return port;
}

const core::Json* AudioGraphParser3D::findList(const core::Json& object, std::string_view key, std::size_t limit) {
    const auto list = object.find(key);
    if (list == object.end()) {
        return nullptr;
    }

    if (!list->is_array()) {
        fail(std::format("The audio graph needs its \"{}\" as a list.", key));
    }

    if (list->size() > limit) {
        fail(std::format("The audio graph holds {} elements in its \"{}\", and Haylen plays graphs of up to {}.", list->size(), key, limit));
    }

    return &*list;
}

const core::Json& AudioGraphParser3D::requireObject(const core::Json& object, std::string_view key, const std::string& owner) {
    const auto found = object.find(key);
    if (found == object.end() || !found->is_object()) {
        fail(std::format("{} needs an object \"{}\".", owner, key));
    }

    return *found;
}

std::size_t AudioGraphParser3D::readIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count) {
    const auto index = object.find(key);
    const double number = index != object.end() && index->is_number() ? index->get<double>() : -1.0;
    if (number < 0.0 || number != std::trunc(number) || number >= static_cast<double>(count)) {
        fail(std::format("{} needs a whole number \"{}\" from 0 and below {}.", owner, key, count));
    }

    return static_cast<std::size_t>(number);
}

float AudioGraphParser3D::readNumber(const core::Json& object, std::string_view key, const std::string& owner, std::optional<float> fallback, std::optional<float> minimum, std::optional<float> maximum) {
    const auto value = object.find(key);
    if (value == object.end() && fallback) {
        return *fallback;
    }

    if (value == object.end() || !value->is_number() || std::abs(value->get<double>()) > std::numeric_limits<float>::max()) {
        fail(std::format("{} needs a number \"{}\".", owner, key));
    }

    const auto number = value->get<float>();
    if (maximum && (number < minimum.value_or(number) || number > *maximum)) {
        fail(std::format("{} needs a number \"{}\" from {} to {}.", owner, key, minimum.value_or(0.0F), *maximum));
    }

    if (minimum && number < *minimum) {
        fail(std::format("{} needs a number \"{}\" of {} or more.", owner, key, *minimum));
    }

    return number;
}

template <typename Names, typename Value> Value AudioGraphParser3D::readName(const core::Json& object, std::string_view key, const std::string& owner, std::optional<Value> fallback) {
    const auto text = object.find(key);
    if (text == object.end() && fallback) {
        return *fallback;
    }

    const std::optional<Value> value = text != object.end() && text->is_string() ? Names::fromName(text->template get<std::string>()) : std::nullopt;
    if (!value) {
        fail(text == object.end() ? std::format("{} lacks its \"{}\".", owner, key) : std::format("{} holds {} in its \"{}\", which \"KHR_audio_graph\" does not define.", owner, text->dump(), key));
    }

    return *value;
}

void AudioGraphParser3D::fail(const std::string& sentence) {
    throw std::invalid_argument(sentence);
}

} // namespace haylen::gltf
