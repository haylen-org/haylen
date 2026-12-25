#pragma once

#include <optional>

#include "core/PluginEntries.hpp"
#include "haylen/audio/DecoderClient.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/DecodersProvider.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Owners.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::audio {

// The provider of `haylen.audio.Decoders`, which adds the decoders of plugins to the decoders of the audio plugin and opens files through them for plugins of any language.
class DecodersService final : public DecodersProvider {
  public:
    explicit DecodersService(Decoders& value) noexcept : decoders(value) {}

    // Takes the owners of the kernel, which turn the owners of the decoders into their lifetimes, once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    // Removes the decoders that plugins added once the plugin stops.
    void stop() noexcept;

    HaylenHandle add(DecoderClient decoder, HaylenOwner owner) override;
    void remove(HaylenHandle decoder) override;
    [[nodiscard]] SoundStreamClient open(io::PackageReaderClient file) override;

  private:
    Decoders& decoders;
    std::optional<core::Owners> owners;
    core::PluginEntries entries;
};

} // namespace haylen::audio
