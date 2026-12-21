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
    for (auto& [id, connection] : added) {
        connection.disconnect();
    }

    added.clear();
    lifetimes = nullptr;
}

HaylenHandle DecodersService::add(DecoderClient decoder, HaylenOwner owner) {
    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);

    std::shared_ptr<const Decoder> contracted;
    try {
        contracted = std::make_shared<ContractDecoder>(decoder);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    const HaylenHandle id = next++;
    added.emplace(id, decoders.add(std::move(contracted), lifetime));
    return id;
}

void DecodersService::remove(HaylenHandle decoder) {
    const auto found = added.find(decoder);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The decoder {} was removed or never added.", decoder));
    }

    found->second.disconnect();
    added.erase(found);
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
