#pragma once

#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundsProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::core {
class TypeRegistry;
}

namespace haylen::audio {

class Decoders;

// The provider of `haylen.audio.Sounds`, which makes sounds of the engine for plugins of any language and hands the sound assets of the app over as the objects that the mixer takes.
class SoundsService final : public SoundsProvider {
  public:
    explicit SoundsService(const Decoders& source) noexcept : decoders(source) {}

    // Takes the registry, which holds the type `Sound`, once the engine starts the plugin.
    void start(const core::TypeRegistry& registry) noexcept {
        types = &registry;
    }

    [[nodiscard]] SoundClient open(io::PackageReaderClient file, const SoundsClient::Options& options) override;
    [[nodiscard]] SoundClient fromInstance(HaylenInstance instance) override;
    [[nodiscard]] HaylenInstance getInstance(SoundClient sound) override;

  private:
    const Decoders& decoders;
    const core::TypeRegistry* types = nullptr;
};

} // namespace haylen::audio
