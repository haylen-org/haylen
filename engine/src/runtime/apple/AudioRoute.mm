#import "runtime/apple/AudioRoute.hpp"

#if !TARGET_OS_OSX
#import <AVFoundation/AVFoundation.h>

#include <format>
#include <stdexcept>

namespace haylen::platform::apple {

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

} // namespace haylen::platform::apple
#endif
