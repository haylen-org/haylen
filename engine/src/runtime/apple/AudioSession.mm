#import "runtime/apple/AudioSession.hpp"

#if !TARGET_OS_OSX
#import <AVFoundation/AVFoundation.h>

#include <format>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform::apple {

// Recording wins over the category, since only play and record takes the microphone, which plays on the speaker of a phone rather than its receiver and on the headphones of Bluetooth. UIKit has the voice mode, which tunes the input and the output for a call, only for a session that records. The categories ambient and solo ambient take no option of mixing, since the first always mixes and the second never does.
void AudioSession::apply(const AudioSessionClient::State& state) {
    AVAudioSessionCategory category = AVAudioSessionCategoryAmbient;
    AVAudioSessionCategoryOptions options = 0;
    AVAudioSessionMode mode = AVAudioSessionModeDefault;
    if (state.active && state.record) {
        category = AVAudioSessionCategoryPlayAndRecord;
        options |= AVAudioSessionCategoryOptionAllowBluetoothA2DP;
#if !TARGET_OS_TV
        options |= AVAudioSessionCategoryOptionDefaultToSpeaker;
#endif
        mode = state.voice ? AVAudioSessionModeVoiceChat : AVAudioSessionModeDefault;
    } else if (state.active && state.category == AudioSessionClient::Category::Playback) {
        category = AVAudioSessionCategoryPlayback;
    } else if (state.active && state.category == AudioSessionClient::Category::SoloAmbient) {
        category = AVAudioSessionCategorySoloAmbient;
    }

    const bool takesMixing = category == AVAudioSessionCategoryPlayAndRecord || category == AVAudioSessionCategoryPlayback;
    if (takesMixing && state.mixWithOthers) {
        options |= AVAudioSessionCategoryOptionMixWithOthers;
    }

    AVAudioSession* session = AVAudioSession.sharedInstance;
    NSError* error = nil;
    if (![session setCategory:category mode:mode options:options error:&error]) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The audio session of the system did not take the category of the app. {}", error.localizedDescription.UTF8String));
    }

    if (![session setActive:YES error:&error]) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The audio session of the system did not become active. {}", error.localizedDescription.UTF8String));
    }
}

} // namespace haylen::platform::apple
#endif
