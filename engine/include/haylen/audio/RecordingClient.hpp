// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `742a4baa9a09fcc37fe28e372b2687391758aae064ef6b9a392f6fb8f25b6a96`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Recording`, which calls the table of its provider. One opening of the audio input, which the engine starts once it read its format and stops and releases when the app closes the input. The start and the stop never fail, and a recording that stops working after it opened says why through `getFailure`.
class RecordingClient final {
  public:
    // Why a recording stopped working.
    struct Failure {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_RECORDING_FAILURE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Recording.Failure";

        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioRecordingFailure toC(const Failure& value) noexcept {
            HaylenAudioRecordingFailure result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Failure fromC(const HaylenAudioRecordingFailure& value) noexcept {
            Failure result;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // What a recording writes into its sink.
    struct Format {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_RECORDING_FORMAT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Recording.Format";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioRecordingFormat toC(const Format& value) noexcept {
            HaylenAudioRecordingFormat result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenAudioRecordingFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Recording";

    RecordingClient() = default;
    explicit RecordingClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioRecordingTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getFormat == nullptr) {
            return "the function \"getFormat\"";
        }
        if (table->start == nullptr) {
            return "the function \"start\"";
        }
        if (table->stop == nullptr) {
            return "the function \"stop\"";
        }
        if (table->getFailure == nullptr) {
            return "the function \"getFailure\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] RecordingClient::Format getFormat() const noexcept {
        HaylenAudioRecordingFormat result{};
        table->getFormat(self, &result);
        return RecordingClient::Format::fromC(result);
    }

    void start() const noexcept {
        table->start(self);
    }

    void stop() const noexcept {
        table->stop(self);
    }

    [[nodiscard]] RecordingClient::Failure getFailure() const noexcept {
        HaylenAudioRecordingFailure result{};
        table->getFailure(self, &result);
        return RecordingClient::Failure::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenAudioRecordingTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
