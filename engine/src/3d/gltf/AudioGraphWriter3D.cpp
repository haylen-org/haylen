#include "3d/gltf/AudioGraphWriter3D.hpp"

#include <cstddef>
#include <string_view>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"
#include "3d/gltf/ObjectWriter3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::gltf {

using audio::SoundGraph;
using Kind = SoundGraph::Kind;

core::Json AudioGraphWriter3D::write(const GltfAudioGraph3D& audio, const core::Json& source) {
    core::Json root = source.is_object() ? source : core::Json::object();
    if (!audio.problem.empty()) {
        return root;
    }

    const SoundGraph& graph = audio.graph;
    ObjectWriter3D::setName(root, graph.name);
    // clang-format off
    const auto writeList = [&root](std::string_view key, const auto& items, auto write) {
        const core::Json before = root.contains(key) ? root[key] : core::Json::array();
        core::Json list = core::Json::array();
        for (std::size_t index = 0; index < items.size(); ++index) {
            core::Json object = index < before.size() ? before[index] : core::Json::object();
            write(items[index], object);
            list.push_back(std::move(object));
        }

        return list;
    };
    root["nodes"] = writeList("nodes", graph.nodes, &AudioGraphWriter3D::writeNode);
    root["connections"] = writeList("connections", graph.connections, [](const SoundGraph::Connection& connection, core::Json& object) {
        writePort(connection.from, "output", object["from"]);
        writePort(connection.to, "input", object["to"]);
    });
    ObjectWriter3D::set(root, "inputs", writeList("inputs", graph.inputs, [](const SoundGraph::Input& input, core::Json& object) {
        object["source"] = input.source;
        writePort(input.to, "input", object);
    }), core::Json::array());
    ObjectWriter3D::set(root, "outputs", writeList("outputs", graph.outputs, [](const SoundGraph::Output& output, core::Json& object) {
        object["emitter"] = output.emitter;
        writePort(output.from, "output", object);
    }), core::Json::array());
    // clang-format on
    return root;
}

void AudioGraphWriter3D::writePort(SoundGraph::Port port, const char* key, core::Json& object) {
    object["node"] = port.node;
    ObjectWriter3D::set(object, key, port.index, 0);
}

// A node that took another kind keeps no parameter of the one before.
void AudioGraphWriter3D::writeNode(const SoundGraph::Node& node, core::Json& object) {
    const std::string_view kind = FormatNames3D::AudioNodeKinds::name(node.kind);
    if (!object.contains("kind") || object["kind"] != core::Json(kind) || !object.contains("params")) {
        object["params"] = core::Json::object();
    }

    object["kind"] = kind;
    ObjectWriter3D::set(object, "label", node.label, "");
    ObjectWriter3D::set(object, "bypass", node.bypass, false);
    writeParameters(node, object["params"]);
}

void AudioGraphWriter3D::writeParameters(const SoundGraph::Node& node, core::Json& parameters) {
    using Interpretation = SoundGraph::ChannelInterpretation;
    // clang-format off
    const auto setNumber = [&parameters](std::string_view key, float value, double fallback) {
        ObjectWriter3D::set(parameters, key, ObjectWriter3D::number(value), fallback);
    };
    const auto setInterpretation = [&parameters, &node](Interpretation fallback) {
        ObjectWriter3D::set(parameters, "channelInterpretation", core::EnumNames<Interpretation>::name(node.channelInterpretation), core::EnumNames<Interpretation>::name(fallback));
    };
    // clang-format on
    switch (node.kind) {
    case Kind::Oscillator:
        parameters["type"] = core::EnumNames<SoundGraph::Waveform>::name(node.waveform);
        setNumber("frequency", node.frequency, 440.0);
        setNumber("detune", node.detune, 0.0);
        setNumber("pulseWidth", node.pulseWidth, 0.5);
        break;
    case Kind::Gain:
        setNumber("gain", node.gain, 1.0);
        ObjectWriter3D::set(parameters, "interpolation", core::EnumNames<SoundGraph::Interpolation>::name(node.interpolation), core::EnumNames<SoundGraph::Interpolation>::name(SoundGraph::Interpolation::Linear));
        setNumber("duration", node.duration, 0.0);
        break;
    case Kind::Delay:
        setNumber("delayTime", node.delayTime, 0.0);
        setNumber("maxDelayTime", node.maxDelayTime, 1.0);
        break;
    case Kind::Waveshaper:
        setNumber("amount", node.amount, 0.0);
        ObjectWriter3D::set(parameters, "oversample", FormatNames3D::Oversamples::name(node.oversample), FormatNames3D::Oversamples::name(1));
        ObjectWriter3D::set(parameters, "curve", ObjectWriter3D::numbers(node.curve), core::Json::array());
        break;
    case Kind::LowShelf:
    case Kind::HighShelf:
        parameters["frequency"] = ObjectWriter3D::number(node.frequency);
        setNumber("gain", node.gain, 0.0);
        break;
    case Kind::Peak:
        setNumber("gain", node.gain, 0.0);
        [[fallthrough]];
    case Kind::Lowpass:
    case Kind::Highpass:
    case Kind::Bandpass:
    case Kind::Notch:
    case Kind::Allpass:
        parameters["frequency"] = ObjectWriter3D::number(node.frequency);
        setNumber("qualityFactor", node.qualityFactor, 1.0);
        break;
    case Kind::ChannelSplitter:
    case Kind::ChannelMerger:
        setInterpretation(Interpretation::Discrete);
        break;
    case Kind::ChannelMixer:
        parameters["outputChannels"] = node.outputChannels;
        setInterpretation(Interpretation::Speakers);
        break;
    case Kind::AudioMixer:
        break;
    }
}

} // namespace haylen::gltf
