#include "haylen/audio/MiniaudioPlugin.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/MiniaudioDecoder.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/core/Engine.hpp"

namespace haylen::audio {

void MiniaudioPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.audio.miniaudio");
    definition.setName("Miniaudio decoders");
    definition.require(Decoders::kService, decodersObject);
}

void MiniaudioPlugin::start(core::Engine& engine) {
    const auto decoder = std::make_shared<const MiniaudioDecoder>();
    std::vector<std::string> extensions;
    for (const std::string_view extension : decoder->getExtensions()) {
        extensions.emplace_back(extension);
    }

    engine.getService<Decoders>().add(decoder, getLifetime());
    engine.getAssets().addExtensions("sound", std::move(extensions), getLifetime());
}

} // namespace haylen::audio
