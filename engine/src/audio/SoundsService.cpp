#include "audio/SoundsService.hpp"

#include <memory>
#include <string>
#include <utility>

#include "audio/LentSound.hpp"
#include "audio/SoundData.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "io/ContractPackageReader.hpp"

namespace haylen::audio {

// The reader takes the file at once, so a call that fails releases it as the reader ends.
SoundClient SoundsService::open(io::PackageReaderClient file, const SoundsClient::Options& options) {
    std::shared_ptr<io::PackageReader> reader = std::make_shared<io::ContractPackageReader>(file);
    Sound sound = options.streamed ? Sound::stream(decoders, std::move(reader), std::string(options.name)) : Sound::decode(decoders, std::move(reader), options.name);
    return LentSound::lend(std::move(sound));
}

SoundClient SoundsService::fromInstance(HaylenInstance instance) {
    if (instance.pointer == nullptr || instance.type != types->get<SoundData>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no sound of the engine. Hand over an object of the registered type \"Sound\", such as the value of a sound asset.");
    }

    return LentSound::lend(Sound(static_cast<const SoundData*>(instance.pointer)->shared_from_this()));
}

// The contract hands every object out by one kind of pointer, while only the setters of its type change it, and a sound has none.
HaylenInstance SoundsService::getInstance(SoundClient sound) {
    const Sound found = LentSound::find(sound);
    if (!found.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The sound comes from a plugin, so the engine holds no object of it. Hand over a sound that \"Sounds.open\" or \"Sounds.fromInstance\" returned.");
    }

    return {.type = types->get<SoundData>().getId(), .pointer = const_cast<SoundData*>(found.getData().get())};
}

} // namespace haylen::audio
