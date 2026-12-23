#include "text/ContractFontFormat.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

#include "platform/BoundaryGuard.hpp"
#include "text/ContractFontFace.hpp"

namespace haylen::text {

ContractFontFormat::ContractFontFormat(FontFormatClient format) : client(format) {
    client.listExtensions(HaylenSink{.write = &ContractFontFormat::collectExtension, .user = &extensions});
    views.assign(extensions.begin(), extensions.end());
}

std::span<const std::string_view> ContractFontFormat::getExtensions() const noexcept {
    return views;
}

bool ContractFontFormat::recognizes(std::span<const std::uint8_t> file) const {
    return client.recognizes(std::as_bytes(file));
}

// Moving the bytes of the file keeps them where they are, so the face that opened over them reads them for as long as it lives.
FontFormat::Decoded ContractFontFormat::decode(std::vector<std::uint8_t> file, unsigned int face) const {
    const std::span<const std::byte> bytes = std::as_bytes(std::span<const std::uint8_t>(file));
    if (client.getKind(bytes) == FontFormatClient::Kind::OpenType) {
        Decoded unpacked;
        client.unpack(bytes, HaylenSink{.write = &ContractFontFormat::appendChunk, .user = &unpacked.bytes});
        return unpacked;
    }

    const FontFaceClient opened = client.open(bytes, face);
    if (!opened.isPresent()) {
        throw std::runtime_error("The font format of a plugin opened no face of the font. Report it to the author of the plugin.");
    }

    return {.bytes = std::move(file), .face = std::make_shared<ContractFontFace>(opened)};
}

void ContractFontFormat::collectExtension(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const FontFormatClient::Extension extension = FontFormatClient::Extension::fromC(*static_cast<const HaylenTextFontFormatExtension*>(item));
        static_cast<std::vector<std::string>*>(user)->emplace_back(extension.text);
    });
    // clang-format on
}

void ContractFontFormat::appendChunk(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const FontFormatClient::Chunk chunk = FontFormatClient::Chunk::fromC(*static_cast<const HaylenTextFontFormatChunk*>(item));
        const auto* first = reinterpret_cast<const std::uint8_t*>(chunk.data.data());
        auto& bytes = *static_cast<std::vector<std::uint8_t>*>(user);
        bytes.insert(bytes.end(), first, first + chunk.data.size());
    });
    // clang-format on
}

} // namespace haylen::text
