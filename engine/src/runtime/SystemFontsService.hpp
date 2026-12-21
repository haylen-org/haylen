#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/platform/SystemFont.hpp"
#include "haylen/platform/SystemFontsProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.SystemFonts` for a platform from the functions that find and read its faces, such as CoreText on Apple platforms and fontconfig on Linux. The I/O pool calls it one lookup at a time, so it keeps the face it found and the bytes it read until the next call.
class SystemFontsService final : public SystemFontsProvider {
  public:
    using Find = std::function<std::optional<SystemFont>(char32_t codePoint)>;
    using Read = std::function<std::vector<std::uint8_t>(const SystemFont& font)>;

    SystemFontsService(Find finder, Read reader);

    [[nodiscard]] SystemFontsClient::Face find(std::uint32_t codePoint) noexcept override;
    [[nodiscard]] std::span<const std::byte> read(const SystemFontsClient::Face& face) override;

  private:
    Find findFace;
    Read readFace;
    SystemFont found;
    std::string foundFile;
    std::vector<std::uint8_t> bytes;
};

} // namespace haylen::platform
