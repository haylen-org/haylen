#include "audio/HostedOutput.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include "platform/BoundaryGuard.hpp"

namespace haylen::audio {

HostedOutput::HostedOutput(std::shared_ptr<port::AudioOutput> value, OutputSettings::Latency outputLatency) noexcept : output(std::move(value)), latency(outputLatency) {}

void HostedOutput::configure(ma_context_config& config) noexcept {
    config.custom.onContextInit = &HostedOutput::initContext;
    config.pUserData = this;
}

bool HostedOutput::isLocked() const noexcept {
    return playback != nullptr && playback->isLocked();
}

std::optional<std::string> HostedOutput::getFailure() const {
    return playback != nullptr ? playback->getFailure() : std::nullopt;
}

// The device leaves the samples as they were while it stops, so they start as silence and the output never plays the period before again.
void HostedOutput::DeviceStream::render(std::span<float> samples) noexcept {
    std::ranges::fill(samples, 0.0F);
    const ma_uint32 frames = static_cast<ma_uint32>(samples.size() / device->playback.internalChannels);
    ma_device_handle_backend_data_callback(device, samples.data(), nullptr, frames);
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

// The playback plays in the format it reports, and the device converts the mix of the engine to it.
ma_result HostedOutput::initDevice(ma_device* device, const ma_device_config* config, ma_device_descriptor* descriptor, ma_device_descriptor*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        if (config->deviceType != ma_device_type_playback) {
            return MA_DEVICE_TYPE_NOT_SUPPORTED;
        }

        HostedOutput& self = from(device);
        self.stream.device = device;
        try {
            self.playback = self.output->open({.sampleRate = descriptor->sampleRate, .channels = descriptor->channels, .latency = self.latency}, self.stream);
        } catch (const std::exception& error) {
            self.refusal = error.what();
            return MA_ERROR;
        }

        const port::AudioOutput::Format format = self.playback->getFormat();
        descriptor->format = ma_format_f32;
        descriptor->sampleRate = format.sampleRate;
        descriptor->channels = format.channels;
        ma_channel_map_init_standard(ma_standard_channel_map_default, descriptor->channelMap, MA_MAX_CHANNELS, format.channels);
        descriptor->periodSizeInFrames = format.periodFrames;
        descriptor->periodCount = format.periods;
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result HostedOutput::uninitDevice(ma_device* device) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        from(device).playback.reset();
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result HostedOutput::startDevice(ma_device* device) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        from(device).playback->start();
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result HostedOutput::stopDevice(ma_device* device) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        from(device).playback->stop();
        return MA_SUCCESS;
    });
    // clang-format on
}

HostedOutput& HostedOutput::from(ma_device* device) noexcept {
    return *static_cast<HostedOutput*>(device->pContext->pUserData);
}

} // namespace haylen::audio
