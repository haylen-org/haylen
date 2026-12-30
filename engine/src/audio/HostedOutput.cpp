#include "audio/HostedOutput.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <span>
#include <string_view>

#include "audio/ChannelMap.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::audio {

HostedOutput::HostedOutput(audio::OutputClient value, OutputSettings::Latency outputLatency) noexcept : output(value), latency(outputLatency) {}

void HostedOutput::configure(ma_context_config& config) noexcept {
    config.custom.onContextInit = &HostedOutput::initContext;
    config.pUserData = this;
}

bool HostedOutput::isLocked() const noexcept {
    return playback.isPresent() && playback.isLocked();
}

bool HostedOutput::isInterrupted() const noexcept {
    return playback.isPresent() && playback.isInterrupted();
}

bool HostedOutput::canRest() const noexcept {
    return playback.isPresent() && playback.canRest();
}

std::optional<std::string> HostedOutput::getFailure() const {
    if (!playback.isPresent()) {
        return std::nullopt;
    }

    const std::string_view failure = playback.getFailure();
    return failure.empty() ? std::nullopt : std::optional<std::string>(failure);
}

void HostedOutput::DeviceMix::prepare(const audio::PlaybackClient::Format& format) {
    channels = format.channels;
    samples.assign(static_cast<std::size_t>(format.periodFrames) * format.channels, 0.0F);
}

// The device leaves the samples as they were while it stops, so they start as silence and the output never plays the period before again. A playback asks for one period at most, which the samples hold.
std::span<const std::byte> HostedOutput::DeviceMix::render(std::uint32_t frames) noexcept {
    const std::uint32_t period = channels == 0 ? 0 : static_cast<std::uint32_t>(samples.size() / channels);
    const std::uint32_t rendered = std::min(frames, period);
    const std::span<float> target(samples.data(), static_cast<std::size_t>(rendered) * channels);
    std::ranges::fill(target, 0.0F);
    ma_device_handle_backend_data_callback(device, target.data(), nullptr, rendered);
    return std::as_bytes(target);
}

audio::OutputClient::Latency HostedOutput::toContract(OutputSettings::Latency value) noexcept {
    // The latencies of the contract list their values in the order of the latencies of the engine.
    static_assert(static_cast<int>(audio::OutputClient::Latency::Low) == static_cast<int>(OutputSettings::Latency::Low) && static_cast<int>(audio::OutputClient::Latency::Balanced) == static_cast<int>(OutputSettings::Latency::Balanced) && static_cast<int>(audio::OutputClient::Latency::PowerSaving) == static_cast<int>(OutputSettings::Latency::PowerSaving));
    return static_cast<audio::OutputClient::Latency>(value);
}

std::optional<ChannelLayout::Kind> HostedOutput::toLayout(std::uint32_t channels) noexcept {
    switch (channels) {
    case 1:
        return ChannelLayout::Kind::Mono;
    case 2:
        return ChannelLayout::Kind::Stereo;
    case 4:
        return ChannelLayout::Kind::Quad;
    case 6:
        return ChannelLayout::Kind::Surround51;
    case 8:
        return ChannelLayout::Kind::Surround71;
    default:
        return std::nullopt;
    }
}

ma_result HostedOutput::initContext(ma_context*, const ma_context_config*, ma_backend_callbacks* callbacks) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        callbacks->onDeviceInit = &initDevice;
        callbacks->onDeviceUninit = &uninitDevice;
        callbacks->onDeviceStart = &startDevice;
        callbacks->onDeviceStop = &stopDevice;
        return MA_SUCCESS;
    });
    // clang-format on
}

// The playback plays in the format it reports, and the device converts the mix of the engine to it. A playback of a channel count that no named layout has plays no speakers that the engine knows, so the output refuses it.
ma_result HostedOutput::initDevice(ma_device* device, const ma_device_config* config, ma_device_descriptor* descriptor, ma_device_descriptor*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        if (config->deviceType != ma_device_type_playback) {
            return MA_DEVICE_TYPE_NOT_SUPPORTED;
        }

        HostedOutput& self = from(device);
        self.mix.device = device;
        try {
            self.playback = self.output.open({.sampleRate = descriptor->sampleRate, .channels = descriptor->channels, .latency = toContract(self.latency)}, self.mix.getClient());
        } catch (const std::exception& error) {
            self.refusal = core::ExceptionText::describe(error);
            return MA_ERROR;
        }

        const audio::PlaybackClient::Format format = self.playback.getFormat();
        const std::optional<ChannelLayout::Kind> layout = toLayout(format.channels);
        if (!layout) {
            self.refusal = std::format("The audio output of the platform opened {} channels, which no layout of the mixer plays. Open 1, 2, 4, 6 or 8 channels.", format.channels);
            self.playback.release();
            self.playback = {};
            return MA_FORMAT_NOT_SUPPORTED;
        }

        self.mix.prepare(format);
        descriptor->format = ma_format_f32;
        descriptor->sampleRate = format.sampleRate;
        descriptor->channels = format.channels;
        ChannelMap::write(ChannelLayout(*layout), std::span(descriptor->channelMap, MA_MAX_CHANNELS));
        descriptor->periodSizeInFrames = format.periodFrames;
        descriptor->periodCount = format.periods;
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result HostedOutput::uninitDevice(ma_device* device) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        HostedOutput& self = from(device);
        self.playback.release();
        self.playback = {};
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result HostedOutput::startDevice(ma_device* device) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        from(device).playback.start();
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result HostedOutput::stopDevice(ma_device* device) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        from(device).playback.stop();
        return MA_SUCCESS;
    });
    // clang-format on
}

HostedOutput& HostedOutput::from(ma_device* device) noexcept {
    return *static_cast<HostedOutput*>(device->pContext->pUserData);
}

} // namespace haylen::audio
