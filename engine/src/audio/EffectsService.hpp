#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/audio/Analyzer.hpp"
#include "haylen/audio/Distortion.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/EffectFactory.hpp"
#include "haylen/audio/EffectsProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/JsonReader.hpp"

namespace haylen::core {
class LifetimesService;
class TypeRegistry;
} // namespace haylen::core

namespace haylen::audio {

// The provider of `haylen.audio.Effects`, which makes effects of the engine for plugins of any language and keeps them by their handles until they are released or their owners end.
class EffectsService final : public EffectsProvider {
  public:
    // Takes the registry, which holds the class of every effect, and the owners of the kernel, once the engine starts the plugin.
    void start(const core::TypeRegistry& registry, core::LifetimesService& owners) noexcept;

    // Lets every handle go once the plugin stops.
    void stop();

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const EffectsClient::Options& options) override;
    [[nodiscard]] HaylenHandle fromObject(EffectClient effect, HaylenOwner owner) override;
    [[nodiscard]] EffectClient share(HaylenHandle effect) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle effect) override;
    [[nodiscard]] std::uint64_t readFrequencies(HaylenHandle effect, varn_dataview* levels) override;
    [[nodiscard]] std::uint64_t readWaveform(HaylenHandle effect, varn_dataview* samples) override;
    void release(HaylenHandle effect) override;

  private:
    // The options of an effect in the map that a plugin gives, which holds the names of `EffectFactory`.
    class Values final : public EffectFactory::Options {
      public:
        explicit Values(core::JsonReader values) noexcept;

        void require(std::span<const std::string_view> names) override;
        void read(const char* name, float& value) const override;
        void read(const char* name, std::uint32_t& value) const override;
        void read(const char* name, Distortion::Shape& value) const override;

      private:
        core::JsonReader reader;
    };

    // Returns the effect of a handle, and throws `core::ContractError` with `stale` for one that was released or whose owner ended.
    [[nodiscard]] const std::shared_ptr<Effect>& get(HaylenHandle effect) const;
    [[nodiscard]] Analyzer& getAnalyzer(HaylenHandle effect) const;
    [[nodiscard]] static std::span<float> getFloats(varn_dataview* target);

    const core::TypeRegistry* types = nullptr;
    core::LifetimesService* lifetimes = nullptr;
    core::OwnedEntries<std::shared_ptr<Effect>> effects{[](const std::shared_ptr<Effect>&) {}};
};

} // namespace haylen::audio
