#pragma once

#include <TargetConditionals.h>

#include <cstdint>

#include "haylen/platform/AudioRouteProvider.hpp"

#if TARGET_OS_OSX
#include <CoreAudio/CoreAudio.h>

#include <atomic>
#include <mutex>
#endif

namespace haylen::platform::apple {

// The route of the system audio output. The audio session of UIKit opens two channels on a route of more, such as a television with 5.1 speakers through HDMI or AirPlay, unless the app prefers more channels once its session is active, and it names the kind of each port that plays, such as headphones, the speaker or Bluetooth, which names no kind of device. The output takes the preferred channels the next time it opens, and the session forgets them when the route changes, so the mixer prefers them again before it opens the output on the new route. A Mac opens every channel of its output itself, and Core Audio names how its default output connects and, for the output of the Mac itself, whether the headphones jack or the speakers play. The audio library hears every change of the route of UIKit and every change of the default output of a Mac, so the route counts only the moves between the headphones jack and the speakers of the output of the Mac, which keep the same device.
class AudioRoute final : public AudioRouteProvider {
  public:
#if TARGET_OS_OSX
    AudioRoute();
    ~AudioRoute() override;

    AudioRoute(const AudioRoute&) = delete;
    AudioRoute& operator=(const AudioRoute&) = delete;
#endif

    [[nodiscard]] std::uint32_t getChannels() noexcept override;
    void request(std::uint32_t channels) override;
    [[nodiscard]] std::uint32_t getChanges() noexcept override;
    [[nodiscard]] AudioRouteClient::Headphones getHeadphones() noexcept override;

#if TARGET_OS_OSX
  private:
    // The data sources of the output of a Mac that its built-in headphones jack and speakers report.
    static constexpr UInt32 kHeadphonesSource = 'hdpn';
    static constexpr UInt32 kSpeakersSource = 'ispk';

    static constexpr AudioObjectPropertyAddress kDefaultOutput{kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    static constexpr AudioObjectPropertyAddress kDataSource{kAudioDevicePropertyDataSource, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMain};

    [[nodiscard]] static AudioObjectID getDefaultOutput() noexcept;
    [[nodiscard]] static AudioRouteClient::Headphones getBuiltInHeadphones(AudioObjectID device) noexcept;
    static OSStatus defaultOutputChanged(AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress* addresses, void* client);
    static OSStatus dataSourceChanged(AudioObjectID object, UInt32 count, const AudioObjectPropertyAddress* addresses, void* client);

    // Follows the data source of the device that plays as the default output, which Core Audio reports on a thread of its own.
    void watch(AudioObjectID device) noexcept;
    OSStatus follow(AudioObjectID device) noexcept;
    OSStatus count() noexcept;

    std::mutex mutex;
    AudioObjectID watched = kAudioObjectUnknown;
    std::atomic<std::uint32_t> changes = 0;
#endif
};

} // namespace haylen::platform::apple
