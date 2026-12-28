// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `26b16faf7210b0efeb90ab02b7d995bc9feca6fe1d4d6c7d439e267a19e461fe`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Sound`, which calls the table of its provider. Audio that the mixer plays, such as a sound that the engine decoded or streams from a file, or the audio of a plugin, which a mixer of a plugin reads through `open` and the built-in mixer plays as it plays a streamed sound.
class SoundClient final {
  public:
    // What a sound holds.
    struct Info {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SOUND_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Sound.Info";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        std::uint64_t frames{};
        bool streamed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSoundInfo toC(const Info& value) noexcept {
            HaylenAudioSoundInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.frames = value.frames;
            result.streamed = value.streamed;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenAudioSoundInfo& value) noexcept {
            Info result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.frames = value.frames;
            result.streamed = value.streamed;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Sound";

    SoundClient() = default;
    explicit SoundClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioSoundTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getInfo == nullptr) {
            return "the function \"getInfo\"";
        }
        if (table->open == nullptr) {
            return "the function \"open\"";
        }
        if (table->share == nullptr) {
            return "the function \"share\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] SoundClient::Info getInfo() const noexcept {
        HaylenAudioSoundInfo result{};
        table->getInfo(self, &result);
        return SoundClient::Info::fromC(result);
    }

    [[nodiscard]] SoundStreamClient open() const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<SoundStreamClient>(result, kName, "open");
        return SoundStreamClient(result);
    }

    [[nodiscard]] SoundClient share() const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->share(self, &result, failure.getError());
        failure.check(code, kName, "share");
        failure.requireWhole<SoundClient>(result, kName, "share");
        return SoundClient(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenAudioSoundTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
