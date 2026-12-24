#import "runtime/apple/AudioRoute.hpp"

#if TARGET_OS_OSX
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#else
#import <AVFoundation/AVFoundation.h>

#include <format>
#include <stdexcept>
#endif

namespace haylen::platform::apple {

#if TARGET_OS_OSX
AudioRoute::AudioRoute() {
    if (AudioObjectAddPropertyListener(kAudioObjectSystemObject, &kDefaultOutput, &AudioRoute::defaultOutputChanged, this) != noErr) {
        core::Log::warning("The system did not report which device plays the sound, so the mixer hears that headphones plug into the jack of the Mac only when the app comes back.");
    }

    watch(getDefaultOutput());
}

AudioRoute::~AudioRoute() {
    AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &kDefaultOutput, &AudioRoute::defaultOutputChanged, this);
    watch(kAudioObjectUnknown);
}

std::uint32_t AudioRoute::getChannels() noexcept {
    return 0;
}

// Core Audio opens every channel of the output, so the mixer never asks a Mac for channels.
void AudioRoute::request(std::uint32_t) {}

std::uint32_t AudioRoute::getChanges() noexcept {
    return changes.load(std::memory_order_acquire);
}

AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    const AudioObjectID device = getDefaultOutput();
    if (device == kAudioObjectUnknown) {
        return AudioRouteClient::Headphones::Unknown;
    }

    UInt32 transport = 0;
    UInt32 size = sizeof(transport);
    const AudioObjectPropertyAddress transportType{kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    if (AudioObjectGetPropertyData(device, &transportType, 0, nullptr, &size, &transport) != noErr) {
        return AudioRouteClient::Headphones::Unknown;
    }

    switch (transport) {
    case kAudioDeviceTransportTypeHDMI:
    case kAudioDeviceTransportTypeDisplayPort:
    case kAudioDeviceTransportTypeAirPlay:
        return AudioRouteClient::Headphones::Disconnected;
    case kAudioDeviceTransportTypeBuiltIn:
        return getBuiltInHeadphones(device);
    default:
        return AudioRouteClient::Headphones::Unknown;
    }
}

AudioObjectID AudioRoute::getDefaultOutput() noexcept {
    AudioObjectID device = kAudioObjectUnknown;
    UInt32 size = sizeof(device);
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &kDefaultOutput, 0, nullptr, &size, &device) != noErr) {
        return kAudioObjectUnknown;
    }

    return device;
}

OSStatus AudioRoute::defaultOutputChanged(AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void* client) {
    return BoundaryGuard::run(__func__, OSStatus{kAudioHardwareUnspecifiedError}, [&] { return static_cast<AudioRoute*>(client)->follow(getDefaultOutput()); });
}

OSStatus AudioRoute::dataSourceChanged(AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void* client) {
    return BoundaryGuard::run(__func__, OSStatus{kAudioHardwareUnspecifiedError}, [&] { return static_cast<AudioRoute*>(client)->count(); });
}

OSStatus AudioRoute::follow(AudioObjectID device) noexcept {
    watch(device);
    return noErr;
}

OSStatus AudioRoute::count() noexcept {
    changes.fetch_add(1, std::memory_order_acq_rel);
    return noErr;
}

// A device without data sources, such as a USB interface, takes no listener, which only the output of a Mac itself needs.
void AudioRoute::watch(AudioObjectID device) noexcept {
    const std::scoped_lock lock(mutex);
    if (device == watched) {
        return;
    }

    if (watched != kAudioObjectUnknown) {
        AudioObjectRemovePropertyListener(watched, &kDataSource, &AudioRoute::dataSourceChanged, this);
    }

    watched = kAudioObjectUnknown;
    if (device != kAudioObjectUnknown && AudioObjectHasProperty(device, &kDataSource) && AudioObjectAddPropertyListener(device, &kDataSource, &AudioRoute::dataSourceChanged, this) == noErr) {
        watched = device;
    }
}

AudioRouteClient::Headphones AudioRoute::getBuiltInHeadphones(AudioObjectID device) noexcept {
    UInt32 source = 0;
    UInt32 size = sizeof(source);
    if (AudioObjectGetPropertyData(device, &kDataSource, 0, nullptr, &size, &source) != noErr) {
        return AudioRouteClient::Headphones::Unknown;
    }

    if (source == kHeadphonesSource) {
        return AudioRouteClient::Headphones::Connected;
    }

    return source == kSpeakersSource ? AudioRouteClient::Headphones::Disconnected : AudioRouteClient::Headphones::Unknown;
}
#else
std::uint32_t AudioRoute::getChannels() noexcept {
    return static_cast<std::uint32_t>(AVAudioSession.sharedInstance.maximumOutputNumberOfChannels);
}

std::uint32_t AudioRoute::getChanges() noexcept {
    return 0;
}

void AudioRoute::request(std::uint32_t channels) {
    NSError* error = nil;
    if ([AVAudioSession.sharedInstance setPreferredOutputNumberOfChannels:static_cast<NSInteger>(channels) error:&error]) {
        return;
    }

    throw std::runtime_error(std::format("The audio session of the system did not take {} channels. {}", channels, error.localizedDescription.UTF8String));
}

// A port of headphones answers before the others, since the session plays a route of several ports, such as the speaker and a headset, to each of them. A Bluetooth port names no kind of device, so a route that plays one is unknown, since it may be a speaker as well as a pair of headphones.
AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    NSArray<AVAudioSessionPortDescription*>* outputs = AVAudioSession.sharedInstance.currentRoute.outputs;
    NSSet<AVAudioSessionPort>* bluetooth = [NSSet setWithObjects:AVAudioSessionPortBluetoothA2DP, AVAudioSessionPortBluetoothLE, AVAudioSessionPortBluetoothHFP, nil];
    NSSet<AVAudioSessionPort>* speakers = [NSSet setWithObjects:AVAudioSessionPortBuiltInSpeaker, AVAudioSessionPortBuiltInReceiver, AVAudioSessionPortHDMI, AVAudioSessionPortAirPlay, AVAudioSessionPortCarAudio, AVAudioSessionPortLineOut, nil];
    bool bluetoothPlays = false;
    bool speakersPlay = false;
    for (AVAudioSessionPortDescription* output in outputs) {
        if ([output.portType isEqualToString:AVAudioSessionPortHeadphones]) {
            return AudioRouteClient::Headphones::Connected;
        }

        bluetoothPlays = bluetoothPlays || [bluetooth containsObject:output.portType];
        speakersPlay = speakersPlay || [speakers containsObject:output.portType];
    }

    if (bluetoothPlays || !speakersPlay) {
        return AudioRouteClient::Headphones::Unknown;
    }

    return AudioRouteClient::Headphones::Disconnected;
}
#endif

} // namespace haylen::platform::apple
