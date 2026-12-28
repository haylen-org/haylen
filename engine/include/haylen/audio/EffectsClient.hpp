// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `b97816fd0ac86945c13160e0629bd0f790fb2179cbcfa9e8c0ad832c8237a73d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/audio/EffectClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::audio {

// The client of the service `haylen.audio.Effects`, which calls the table of its provider. The effects of the engine for plugins, such as a reverb, an echo or a filter, which a plugin makes by the name of their kind and hands the mixer as the objects that `Mixer.addEffect` and `Mixer.addBusEffect` take. Each effect is an object of a registered type, such as `FilterEffect` or `Reverb`, so `haylen.core.Types` reads and writes its properties by name and `haylen.tweens.Tweens` animates them while it plays.
class EffectsClient final {
  public:
    // The effect to make.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_EFFECTS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Effects.Options";

        std::string_view kind{};
        haylen::core::Variant values{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioEffectsOptions toC(const Options& value) {
            HaylenAudioEffectsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = haylen::core::ContractValues::toC(value.kind);
            result.values = haylen::core::ContractValues::toC(value.values);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAudioEffectsOptions& value) {
            Options result;
            result.kind = haylen::core::ContractValues::fromC(value.kind);
            result.values = haylen::core::ContractValues::fromC(value.values);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Effects";

    EffectsClient() = default;
    explicit EffectsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioEffectsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const EffectsClient::Options& options) const {
        const HaylenAudioEffectsOptions optionsValue = EffectsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle fromObject(EffectClient effect, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromObject(self, effect.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "fromObject");
        return result;
    }

    [[nodiscard]] EffectClient share(HaylenHandle effect) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->share(self, effect, &result, failure.getError());
        failure.check(code, kName, "share");
        failure.requireWhole<EffectClient>(result, kName, "share");
        return EffectClient(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle effect) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, effect, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] std::uint64_t readFrequencies(HaylenHandle effect, varn_dataview* levels) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readFrequencies(self, effect, levels, &result, failure.getError());
        failure.check(code, kName, "readFrequencies");
        return result;
    }

    [[nodiscard]] std::uint64_t readWaveform(HaylenHandle effect, varn_dataview* samples) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readWaveform(self, effect, samples, &result, failure.getError());
        failure.check(code, kName, "readWaveform");
        return result;
    }

    void release(HaylenHandle effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, effect, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAudioEffectsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
