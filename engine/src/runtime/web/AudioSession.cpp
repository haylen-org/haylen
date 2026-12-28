#include "runtime/web/AudioSession.hpp"

#include <emscripten/emscripten.h>

#include <utility>

#include "haylen/platform/ContractAnswers.hpp"
#include "runtime/web/Page.hpp"

// clang-format off
EM_JS(int, haylen_js_audio_session_supported, (), {
    return Module.haylenRuntime.page.audioSession.isSupported() ? 1 : 0;
});

EM_JS(void, haylen_js_audio_session_apply, (const char* type), {
    Module.haylenRuntime.page.audioSession.apply(UTF8ToString(type));
});
// clang-format on

namespace haylen::platform::web {

AudioSession::AudioSession(std::shared_ptr<Page> value) : page(std::move(value)) {}

bool AudioSession::isAvailable() {
    return haylen_js_audio_session_supported() != 0;
}

void AudioSession::apply(const AudioSessionClient::State& state) {
    haylen_js_audio_session_apply(getType(state));
}

void AudioSession::endInterruption(HaylenCallback answer) {
    page->endAudioInterruption(ContractAnswers::hold(answer));
}

// The types of the Audio Session API for the categories of the engine. Recording wins over the category, since only its type takes the microphone, and the API has neither a voice mode nor a playback that mixes with other apps.
const char* AudioSession::getType(const AudioSessionClient::State& state) noexcept {
    if (!state.active) {
        return "ambient";
    }

    if (state.record) {
        return "play-and-record";
    }

    switch (state.category) {
    case AudioSessionClient::Category::Playback:
        return "playback";
    case AudioSessionClient::Category::SoloAmbient:
        return "transient-solo";
    case AudioSessionClient::Category::Ambient:
        break;
    }

    return "ambient";
}

} // namespace haylen::platform::web
