#include "audio/ContractDecoder.hpp"

#include <span>
#include <stdexcept>
#include <utility>

#include "audio/ContractSoundStream.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "io/LentPackageReader.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::audio {

ContractDecoder::ContractDecoder(DecoderClient decoder) : client(decoder) {
    client.listExtensions(HaylenSink{.write = &ContractDecoder::collect, .user = &extensions});
    if (extensions.empty()) {
        throw std::invalid_argument("A decoder of a plugin lists no extension of the files of its format.");
    }

    for (const std::string& extension : extensions) {
        if (!extension.starts_with('.')) {
            throw std::invalid_argument("The extension \"" + extension + "\" of a decoder of a plugin does not start with a dot.");
        }

        views.emplace_back(extension);
    }
}

std::span<const std::string_view> ContractDecoder::getExtensions() const noexcept {
    return views;
}

bool ContractDecoder::recognizes(io::PackageReader& reader) const {
    Borrowed file(reader);
    return calls->ask([&] { return client.recognizes(file.getClient()); });
}

std::unique_ptr<Decoder::Stream> ContractDecoder::open(std::shared_ptr<io::PackageReader> reader) const {
    // clang-format off
    return calls->run([&] { return std::make_unique<ContractSoundStream>(client.open(io::LentPackageReader::lend(std::move(reader)))); });
    // clang-format on
}

void ContractDecoder::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const DecoderClient::Extension extension = core::ContractStruct::read<DecoderClient::Extension>(item);
        static_cast<std::vector<std::string>*>(user)->emplace_back(extension.text);
    });
    // clang-format on
}

std::uint64_t ContractDecoder::Borrowed::getSize() noexcept {
    return reader.getSize();
}

bool ContractDecoder::Borrowed::isWaiting(std::uint64_t offset) noexcept {
    return reader.isWaiting(offset);
}

std::uint64_t ContractDecoder::Borrowed::read(std::uint64_t offset, varn_dataview* target) {
    const varn::dataview::DataView view = varn::dataview::DataView::share(target);
    const std::span<std::uint8_t> memory(reinterpret_cast<std::uint8_t*>(view.data()), view.size());
    return reader.read(offset, memory);
}

} // namespace haylen::audio
