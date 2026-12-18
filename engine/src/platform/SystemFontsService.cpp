#include "platform/SystemFontsService.hpp"

#include <filesystem>
#include <utility>

namespace haylen::platform {

SystemFontsService::SystemFontsService(Find finder, Read reader) : findFace(std::move(finder)), readFace(std::move(reader)) {}

// A face that the system does not find leaves the name empty, as the description of the contract says.
SystemFontsClient::Face SystemFontsService::find(std::uint32_t codePoint) noexcept {
    found = findFace(static_cast<char32_t>(codePoint)).value_or(SystemFont{});
    const std::u8string file = found.file.generic_u8string();
    foundFile.assign(file.begin(), file.end());
    return {.name = found.name, .file = foundFile, .index = static_cast<std::uint32_t>(found.face)};
}

std::span<const std::byte> SystemFontsService::read(const SystemFontsClient::Face& face) {
    const std::u8string file(face.file.begin(), face.file.end());
    bytes = readFace({.name = std::string(face.name), .file = std::filesystem::path(file), .face = static_cast<int>(face.index)});
    return std::as_bytes(std::span<const std::uint8_t>(bytes));
}

} // namespace haylen::platform
