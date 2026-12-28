// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `3b316f9e894d518435a98b43966936511b45e1e30cb58632b153d34f414186f1`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/audio/RecordingClient.hpp"
#include "haylen/audio/SinkClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::audio {

// The client of the service `haylen.audio.Input`, which calls the table of its provider. The audio input of the app, such as the microphone of the device, which a plugin of the microphone provides together with its permission, since the engine owns no permission. A recording writes into the sink of the engine from the thread that records, and the audio session of the app records while a recording is open, as a call when it processes the voice.
class InputClient final {
  public:
    // What the input does to the samples before it writes them.
    enum class Processing : std::uint32_t {
        None,
        Voice,
    };

    // The recording that the app asks for.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_INPUT_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Input.Request";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        InputClient::Processing processing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioInputRequest toC(const Request& value) noexcept {
            HaylenAudioInputRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.processing = static_cast<std::uint32_t>(value.processing);
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenAudioInputRequest& value) noexcept {
            Request result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.processing = static_cast<InputClient::Processing>(value.processing);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Input";
    static constexpr std::string_view kAbsent = "The app has no audio input, so `audio.openInput` fails with the code `unsupported`.";

    InputClient() = default;
    explicit InputClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioInputTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] RecordingClient open(const InputClient::Request& request, SinkClient sink) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenAudioInputRequest requestValue = InputClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &requestValue, sink.getObject(), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<RecordingClient>(result, kName, "open");
        return RecordingClient(result);
    }

  private:
    const HaylenAudioInputTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::InputClient::Processing> : EnumTable<haylen::audio::InputClient::Processing> {
    static constexpr std::array<Entry, 2> kNames{{{"none", Value::None}, {"voice", Value::Voice}}};
};

} // namespace haylen::core
