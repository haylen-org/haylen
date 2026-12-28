// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `325b62810dab22b8167c4e49b3b482e5f6e8f8e7c8d3f1b566104e91885a9c01`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Decoder`, which calls the table of its provider. Decodes the files of one sound format, such as a format that a plugin adds or reads in its own way, which `Decoders` holds. Any thread calls a decoder, so it keeps no state of a file, and each file that it opens gets a stream of its own.
class DecoderClient final {
  public:
    // One extension of the files of the format.
    struct Extension {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_DECODER_EXTENSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Decoder.Extension";

        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioDecoderExtension toC(const Extension& value) noexcept {
            HaylenAudioDecoderExtension result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Extension fromC(const HaylenAudioDecoderExtension& value) noexcept {
            Extension result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Decoder";

    DecoderClient() = default;
    explicit DecoderClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioDecoderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->listExtensions == nullptr) {
            return "the function \"listExtensions\"";
        }
        if (table->recognizes == nullptr) {
            return "the function \"recognizes\"";
        }
        if (table->open == nullptr) {
            return "the function \"open\"";
        }
        return {};
    }

    void listExtensions(HaylenSink extensions) const noexcept {
        table->listExtensions(self, extensions);
    }

    [[nodiscard]] bool recognizes(haylen::io::PackageReaderClient file) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->recognizes(self, file.getObject(), &result, failure.getError());
        failure.check(code, kName, "recognizes");
        return result;
    }

    [[nodiscard]] SoundStreamClient open(haylen::io::PackageReaderClient file) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, file.getObject(), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<SoundStreamClient>(result, kName, "open");
        return SoundStreamClient(result);
    }

  private:
    const HaylenAudioDecoderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
