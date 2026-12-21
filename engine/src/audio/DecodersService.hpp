#pragma once

#include <unordered_map>

#include "haylen/audio/DecoderClient.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/DecodersProvider.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::audio {

// The provider of `haylen.audio.Decoders`, which adds the decoders of plugins to the decoders of the audio plugin and opens files through them for plugins of any language.
class DecodersService final : public DecodersProvider {
  public:
    explicit DecodersService(Decoders& value) noexcept : decoders(value) {}

    // Takes the owners of the kernel, which turn the owners of the decoders into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Removes the decoders that plugins added once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(DecoderClient decoder, HaylenOwner owner) override;
    void remove(HaylenHandle decoder) override;
    [[nodiscard]] SoundStreamClient open(io::PackageReaderClient file) override;

  private:
    Decoders& decoders;
    core::LifetimesService* lifetimes = nullptr;
    std::unordered_map<HaylenHandle, core::Connection> added;
    HaylenHandle next = 1;
};

} // namespace haylen::audio
