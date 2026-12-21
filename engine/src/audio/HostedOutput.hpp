#pragma once

#include <miniaudio.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/OutputSettings.hpp"
#include "haylen/platform/AudioMixProvider.hpp"
#include "haylen/platform/AudioOutputClient.hpp"
#include "haylen/platform/AudioPlaybackClient.hpp"

namespace haylen::audio {

// One opening of the audio output of the platform, `haylen.platform.AudioOutput`, as the custom backend of a miniaudio context, which holds it as its user data. The device of that context opens one playback of the output, lends it the mix through `haylen.platform.AudioMix` and converts the mix to the format the playback reports, whose channels play the speakers of the named layout of their count.
class HostedOutput final {
  public:
    HostedOutput(platform::AudioOutputClient value, OutputSettings::Latency outputLatency) noexcept;

    HostedOutput(const HostedOutput&) = delete;
    HostedOutput& operator=(const HostedOutput&) = delete;

    // Makes a context of the configuration open its devices through this output alone.
    void configure(ma_context_config& config) noexcept;

    // The sentence of the output that refused to open, empty while it did not refuse.
    [[nodiscard]] const std::string& getRefusal() const noexcept {
        return refusal;
    }

    [[nodiscard]] bool isLocked() const noexcept;
    [[nodiscard]] std::optional<std::string> getFailure() const;

  private:
    // The mix that a playback reads, which mixes one period at most into samples of its own through the device it belongs to.
    class DeviceMix final : public platform::AudioMixProvider {
      public:
        // Keeps room for one period of the format of the playback, on the thread that opens the device.
        void prepare(const platform::AudioPlaybackClient::Format& format);

        [[nodiscard]] std::span<const std::byte> render(std::uint32_t frames) noexcept override;

        ma_device* device = nullptr;

      private:
        std::vector<float> samples;
        std::uint32_t channels = 0;
    };

    [[nodiscard]] static platform::AudioOutputClient::Latency toContract(OutputSettings::Latency value) noexcept;
    [[nodiscard]] static std::optional<ChannelLayout::Kind> toLayout(std::uint32_t channels) noexcept;
    static ma_result initContext(ma_context* context, const ma_context_config* config, ma_backend_callbacks* callbacks);
    static ma_result initDevice(ma_device* device, const ma_device_config* config, ma_device_descriptor* descriptor, ma_device_descriptor* capture);
    static ma_result uninitDevice(ma_device* device);
    static ma_result startDevice(ma_device* device);
    static ma_result stopDevice(ma_device* device);
    [[nodiscard]] static HostedOutput& from(ma_device* device) noexcept;

    platform::AudioOutputClient output;
    OutputSettings::Latency latency;
    DeviceMix mix;
    platform::AudioPlaybackClient playback;
    std::string refusal;
};

} // namespace haylen::audio
