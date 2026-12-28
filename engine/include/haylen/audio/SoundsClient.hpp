// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `666a7d29bb9d91772434d52da698e6be66bdadbd156894140843aea921c5a3c0`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/audio/SoundClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::audio {

// The client of the service `haylen.audio.Sounds`, which calls the table of its provider. The sounds of the engine for plugins, such as a sound file of the app or a file that a plugin downloaded, decoded or streamed, as the objects that `Mixer.play` and `Mixer.playMusic` take. A sound of a file of the app loads through `haylen.assets.Assets` as an asset of the type `sound`, whose value is an object of the registered type `Sound`.
class SoundsClient final {
  public:
    // How a sound opens.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SOUNDS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Sounds.Options";

        std::string_view name{};
        bool streamed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSoundsOptions toC(const Options& value) noexcept {
            HaylenAudioSoundsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.streamed = value.streamed;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAudioSoundsOptions& value) noexcept {
            Options result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.streamed = value.streamed;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Sounds";

    SoundsClient() = default;
    explicit SoundsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioSoundsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] SoundClient open(haylen::io::PackageReaderClient file, const SoundsClient::Options& options) const {
        const HaylenAudioSoundsOptions optionsValue = SoundsClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, file.getObject(), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<SoundClient>(result, kName, "open");
        return SoundClient(result);
    }

    [[nodiscard]] SoundClient fromInstance(HaylenInstance instance) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        failure.requireWhole<SoundClient>(result, kName, "fromInstance");
        return SoundClient(result);
    }

    [[nodiscard]] HaylenInstance getInstance(SoundClient sound) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, sound.getObject(), &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

  private:
    const HaylenAudioSoundsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
