#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::audio {

// A graph that makes and shapes sound, as `KHR_audio_graph` describes one: sources feed its nodes, each connection hands what a node makes to another node, and its outputs feed emitters. Sums meet where several connections end at one input, and no path of the graph comes back to where it started.
struct SoundGraph {
    enum class Kind : std::uint8_t {
        Oscillator,
        Gain,
        Delay,
        Waveshaper,
        Lowpass,
        Highpass,
        Bandpass,
        LowShelf,
        HighShelf,
        Peak,
        Notch,
        Allpass,
        ChannelSplitter,
        ChannelMerger,
        ChannelMixer,
        AudioMixer,
    };

    // The wave of an oscillator, where a custom one, whose shape no file can give, plays as a sine.
    enum class Waveform : std::uint8_t {
        Sine,
        Square,
        Triangle,
        Sawtooth,
        Custom,
    };

    // How a gain moves to a new value over its duration, where a custom way, which no file can describe, moves as a linear one.
    enum class Interpolation : std::uint8_t {
        Linear,
        Custom,
    };

    // How a sound changes its count of channels: by the speakers that its channels feed, so mono sounds from both sides of stereo, or channel by channel, which drops the channels past the count and leaves the ones that nothing feeds silent.
    enum class ChannelInterpretation : std::uint8_t {
        Speakers,
        Discrete,
    };

    // A node with the parameters of every kind, of which it reads those of its own: the frequency in hertz of an oscillator or a filter, the detune of an oscillator in cents, the share of its period that a square wave stays up, the quality factor of a filter, the gain, a factor for a gain node and decibels for the shelf and peak filters, the seconds that a gain takes to a new value, the time of a delay and the longest that it takes in seconds, the distortion of a waveshaper from 0 to 1 or its curve, which takes the place of the distortion, with the factor that it samples faster by, and the channels that a mixer of channels makes. A bypassed node hands its input on as it is.
    struct Node {
        std::string label{};
        Kind kind = Kind::Gain;
        bool bypass = false;
        Waveform waveform = Waveform::Sine;
        float frequency = 440.0F;
        float detune = 0.0F;
        float pulseWidth = 0.5F;
        float qualityFactor = 1.0F;
        float gain = 1.0F;
        Interpolation interpolation = Interpolation::Linear;
        float duration = 0.0F;
        float delayTime = 0.0F;
        float maxDelayTime = 1.0F;
        float amount = 0.0F;
        std::uint32_t oversample = 1;
        std::vector<float> curve{};
        std::uint32_t outputChannels = 2;
        ChannelInterpretation channelInterpretation = ChannelInterpretation::Speakers;
    };

    // One of the outputs or of the inputs of a node, where only a splitter has several outputs, one for each channel, and only a merger several inputs, one for each channel.
    struct Port {
        std::size_t node = 0;
        std::size_t index = 0;
    };

    struct Connection {
        Port from{};
        Port to{};
    };

    // A source that feeds an input of a node, and an output of a node that feeds an emitter, by their places in the lists beside the graph.
    struct Input {
        std::size_t source = 0;
        Port to{};
    };
    struct Output {
        Port from{};
        std::size_t emitter = 0;
    };

    // The most channels that the nodes of a graph carry.
    static constexpr std::uint32_t kMaxChannels = 8;

    std::string name{};
    std::vector<Node> nodes{};
    std::vector<Connection> connections{};
    std::vector<Input> inputs{};

    // A graph without outputs plays what its last nodes make without a place.
    std::vector<Output> outputs{};
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<audio::SoundGraph::Kind> : EnumTable<audio::SoundGraph::Kind> {
    static constexpr std::array<Entry, 16> kNames{{{"oscillator", Value::Oscillator}, {"gain", Value::Gain}, {"delay", Value::Delay}, {"waveshaper", Value::Waveshaper}, {"lowpass", Value::Lowpass}, {"highpass", Value::Highpass}, {"bandpass", Value::Bandpass}, {"lowShelf", Value::LowShelf}, {"highShelf", Value::HighShelf}, {"peak", Value::Peak}, {"notch", Value::Notch}, {"allpass", Value::Allpass}, {"channelSplitter", Value::ChannelSplitter}, {"channelMerger", Value::ChannelMerger}, {"channelMixer", Value::ChannelMixer}, {"audioMixer", Value::AudioMixer}}};
};

template <> struct EnumNames<audio::SoundGraph::Waveform> : EnumTable<audio::SoundGraph::Waveform> {
    static constexpr std::array<Entry, 5> kNames{{{"sine", Value::Sine}, {"square", Value::Square}, {"triangle", Value::Triangle}, {"sawtooth", Value::Sawtooth}, {"custom", Value::Custom}}};
};

template <> struct EnumNames<audio::SoundGraph::Interpolation> : EnumTable<audio::SoundGraph::Interpolation> {
    static constexpr std::array<Entry, 2> kNames{{{"linear", Value::Linear}, {"custom", Value::Custom}}};
};

template <> struct EnumNames<audio::SoundGraph::ChannelInterpretation> : EnumTable<audio::SoundGraph::ChannelInterpretation> {
    static constexpr std::array<Entry, 2> kNames{{{"speakers", Value::Speakers}, {"discrete", Value::Discrete}}};
};

} // namespace haylen::core
