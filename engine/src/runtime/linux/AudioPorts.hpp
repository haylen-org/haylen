#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>

#include "runtime/SystemObserver.hpp"
#include "runtime/linux/AudioRoute.hpp"

namespace haylen::platform::linux {

// Follows the port that plays the default output of the sound server through the client library of PulseAudio, which PipeWire also serves and which the engine loads at run time with its main loop of GLib, so apps also run on systems without it. The library names the kind of each port, such as headphones, a headset or speakers, as the sound card or the Bluetooth device describes itself, from version 14, and a port that names no kind, an older library or a system without a sound server leave the headphones unknown. The events of the server arrive while the main context of GLib runs, once per frame on the frame thread.
class AudioPorts final : public SystemObserver {
  public:
    explicit AudioPorts(std::shared_ptr<AudioRoute> value);

    void observe() override;
    void stop() override;

  private:
    // The functions of the client library and its main loop of GLib, with its types as opaque pointers.
    struct Library {
        const char* (*getVersion)() = nullptr;
        void* (*newMainLoop)(void* context) = nullptr;
        void* (*getMainLoopApi)(void* loop) = nullptr;
        void (*freeMainLoop)(void* loop) = nullptr;
        void* (*newContext)(void* api, const char* name) = nullptr;
        void (*unrefContext)(void* context) = nullptr;
        int (*connect)(void* context, const char* server, int flags, const void* spawn) = nullptr;
        void (*disconnect)(void* context) = nullptr;
        int (*getState)(const void* context) = nullptr;
        void (*setStateCallback)(void* context, void (*callback)(void* context, void* data), void* data) = nullptr;
        void (*setSubscribeCallback)(void* context, void (*callback)(void* context, int event, std::uint32_t index, void* data), void* data) = nullptr;
        void* (*subscribe)(void* context, int mask, void (*callback)(void* context, int success, void* data), void* data) = nullptr;
        void* (*getSinkByName)(void* context, const char* name, void (*callback)(void* context, const void* sink, int last, void* data), void* data) = nullptr;
        void (*unrefOperation)(void* operation) = nullptr;
    };

    // The layouts of `pa_sample_spec`, `pa_channel_map`, `pa_cvolume`, `pa_sink_port_info` and of `pa_sink_info` up to its active port, where the kind of a port arrived with version 14 of the library.
    struct SampleSpec {
        int format;
        std::uint32_t rate;
        std::uint8_t channels;
    };

    struct ChannelMap {
        std::uint8_t channels;
        std::array<int, 32> map;
    };

    struct Volume {
        std::uint8_t channels;
        std::array<std::uint32_t, 32> values;
    };

    struct Port {
        const char* name;
        const char* description;
        std::uint32_t priority;
        int available;
        const char* availabilityGroup;
        std::uint32_t type;
    };

    struct Sink {
        const char* name;
        std::uint32_t index;
        const char* description;
        SampleSpec sampleSpec;
        ChannelMap channelMap;
        std::uint32_t ownerModule;
        Volume volume;
        int mute;
        std::uint32_t monitorSource;
        const char* monitorSourceName;
        std::uint64_t latency;
        const char* driver;
        int flags;
        void* properties;
        std::uint64_t configuredLatency;
        std::uint32_t baseVolume;
        int state;
        std::uint32_t volumeSteps;
        std::uint32_t card;
        std::uint32_t portCount;
        const Port** ports;
        const Port* activePort;
    };

    // The values of `PA_CONTEXT_NOAUTOSPAWN`, the states `PA_CONTEXT_READY`, `PA_CONTEXT_FAILED` and `PA_CONTEXT_TERMINATED`, the masks of the sinks and the server, the facilities of the events and the name of the default sink.
    static constexpr int kNoAutospawn = 0x0001;
    static constexpr int kReady = 4;
    static constexpr int kFailed = 5;
    static constexpr int kTerminated = 6;
    static constexpr int kSinkMask = 0x0001;
    static constexpr int kServerMask = 0x0080;
    static constexpr int kFacilityMask = 0x000F;
    static constexpr int kSinkFacility = 0x0000;
    static constexpr const char* kDefaultSink = "@DEFAULT_SINK@";
    static constexpr int kFirstVersionWithPortKinds = 14;

    // The kinds of `pa_device_port_type_t` that tell whether headphones play.
    enum class PortKind : std::uint32_t {
        Speaker = 2,
        Headphones = 3,
        Line = 4,
        Headset = 6,
        Handset = 7,
        Earpiece = 8,
        Spdif = 9,
        Hdmi = 10,
        Tv = 11,
        Portable = 16,
        Handsfree = 17,
        Car = 18,
        Hifi = 19,
    };

    [[nodiscard]] bool load();
    [[nodiscard]] static AudioRouteClient::Headphones toHeadphones(std::uint32_t kind) noexcept;
    [[nodiscard]] static int getMajorVersion(const char* version) noexcept;
    void query();
    void finish(void* operation) noexcept;
    void hear(const Sink& sink);
    void forget();
    void release() noexcept;
    void changeState(void* client);
    void hearEvent(int event, std::uint32_t index);
    void takeSink(const void* sink, int last);
    static void stateChanged(void* client, void* data);
    static void eventArrived(void* client, int event, std::uint32_t index, void* data);
    static void sinkFound(void* client, const void* sink, int last, void* data);

    std::shared_ptr<AudioRoute> route;
    Library library;
    void* loop = nullptr;
    void* context = nullptr;
    std::uint32_t sinkIndex = 0;
    std::string sinkName;
    std::string portName;
};

} // namespace haylen::platform::linux
