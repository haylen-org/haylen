#import "runtime/apple/AudioRoute.hpp"

#if !TARGET_OS_OSX
#import <AVFoundation/AVFoundation.h>

#include <format>
#include <stdexcept>
#endif

namespace haylen::platform::apple {

#if TARGET_OS_OSX
std::uint32_t AudioRoute::getChannels() noexcept {
    return 0;
}

// Core Audio opens every channel of the output, so the mixer never asks a Mac for channels.
void AudioRoute::request(std::uint32_t) {}

AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    AudioObjectID device = kAudioObjectUnknown;
    UInt32 size = sizeof(device);
    const AudioObjectPropertyAddress defaultOutput{kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &defaultOutput, 0, nullptr, &size, &device) != noErr || device == kAudioObjectUnknown) {
        return AudioRouteClient::Headphones::Unknown;
    }

    UInt32 transport = 0;
    size = sizeof(transport);
    const AudioObjectPropertyAddress transportType{kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    if (AudioObjectGetPropertyData(device, &transportType, 0, nullptr, &size, &transport) != noErr) {
        return AudioRouteClient::Headphones::Unknown;
    }

    switch (transport) {
    case kAudioDeviceTransportTypeBluetooth:
    case kAudioDeviceTransportTypeBluetoothLE:
        return AudioRouteClient::Headphones::Connected;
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

AudioRouteClient::Headphones AudioRoute::getBuiltInHeadphones(AudioObjectID device) noexcept {
    UInt32 source = 0;
    UInt32 size = sizeof(source);
    const AudioObjectPropertyAddress dataSource{kAudioDevicePropertyDataSource, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMain};
    if (AudioObjectGetPropertyData(device, &dataSource, 0, nullptr, &size, &source) != noErr) {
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

void AudioRoute::request(std::uint32_t channels) {
    NSError* error = nil;
    if ([AVAudioSession.sharedInstance setPreferredOutputNumberOfChannels:static_cast<NSInteger>(channels) error:&error]) {
        return;
    }

    throw std::runtime_error(std::format("The audio session of the system did not take {} channels. {}", channels, error.localizedDescription.UTF8String));
}

// A port of headphones answers before the others, since the session plays a route of several ports, such as the speaker and a headset, to each of them.
AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    NSArray<AVAudioSessionPortDescription*>* outputs = AVAudioSession.sharedInstance.currentRoute.outputs;
    NSSet<AVAudioSessionPort>* headphones = [NSSet setWithObjects:AVAudioSessionPortHeadphones, AVAudioSessionPortBluetoothA2DP, AVAudioSessionPortBluetoothLE, AVAudioSessionPortBluetoothHFP, nil];
    NSSet<AVAudioSessionPort>* speakers = [NSSet setWithObjects:AVAudioSessionPortBuiltInSpeaker, AVAudioSessionPortBuiltInReceiver, AVAudioSessionPortHDMI, AVAudioSessionPortAirPlay, AVAudioSessionPortCarAudio, AVAudioSessionPortLineOut, nil];
    bool speakersPlay = false;
    for (AVAudioSessionPortDescription* output in outputs) {
        if ([headphones containsObject:output.portType]) {
            return AudioRouteClient::Headphones::Connected;
        }

        speakersPlay = speakersPlay || [speakers containsObject:output.portType];
    }

    return speakersPlay ? AudioRouteClient::Headphones::Disconnected : AudioRouteClient::Headphones::Unknown;
}
#endif

} // namespace haylen::platform::apple
