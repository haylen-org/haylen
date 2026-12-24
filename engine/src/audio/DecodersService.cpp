#include "audio/DecodersService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "audio/ContractDecoder.hpp"
#include "audio/LentSoundStream.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "io/ContractPackageReader.hpp"

namespace haylen::audio {

void DecodersService::stop() noexcept {
    entries.clear();
    lifetimes = nullptr;
}

HaylenHandle DecodersService::add(DecoderClient decoder, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);

    std::shared_ptr<const ContractDecoder> contracted;
    try {
        contracted = std::make_shared<ContractDecoder>(decoder);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    return entries.add(decoders.add(contracted, lifetime), contracted->getCalls(), lifetime);
}

void DecodersService::remove(HaylenHandle decoder) {
    entries.remove(decoder, std::format("The decoder {}", decoder));
}

// The reader takes the file at once, so a call that fails releases it as the reader ends. A file that no decoder recognizes fails with `unsupported`, while a decoder of a plugin that fails keeps its own result.
SoundStreamClient DecodersService::open(io::PackageReaderClient file) {
    std::shared_ptr<io::PackageReader> reader = std::make_shared<io::ContractPackageReader>(file);
    std::shared_ptr<const Decoder> decoder;
    try {
        decoder = decoders.find(*reader);
    } catch (const core::ContractError&) {
        throw;
    } catch (const std::runtime_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, failure.what());
    }

    return LentSoundStream::lend(decoder->open(std::move(reader)));
}

} // namespace haylen::audio
