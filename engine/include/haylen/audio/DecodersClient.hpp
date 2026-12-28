// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `549c0bd3df1618f968cebc969bd63f1089c3ebc21687b842514a7c096cbde4eb`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/audio/DecoderClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::audio {

// The client of the service `haylen.audio.Decoders`, which calls the table of its provider. The decoders of sound files, which the `sound` asset type and every sound read their files through, starting with the decoders of the engine, of Ogg Vorbis, of Ogg Opus and of WAV, FLAC and MP3. A file whose first bytes a decoder of a plugin recognizes opens through it before the decoders of the engine.
class DecodersClient final {
  public:
    static constexpr std::string_view kName = "haylen.audio.Decoders";

    DecodersClient() = default;
    explicit DecodersClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioDecodersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(DecoderClient decoder, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, decoder.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle decoder) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, decoder, failure.getError());
        failure.check(code, kName, "remove");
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
    const HaylenAudioDecodersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
