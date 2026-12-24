#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/PluginCalls.hpp"
#include "haylen/text/FontFormat.hpp"
#include "haylen/text/FontFormatClient.hpp"

namespace haylen::text {

// A font format that a plugin adds through `haylen.text.FontFormats`, which the formats of the engine ask like any other.
class ContractFontFormat final : public FontFormat {
  public:
    // Lists the extensions of the format once.
    explicit ContractFontFormat(FontFormatClient format);

    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override;
    [[nodiscard]] bool recognizes(std::span<const std::uint8_t> file) const override;
    [[nodiscard]] Decoded decode(std::vector<std::uint8_t> file, unsigned int face) const override;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    static void collectExtension(void* user, const void* item);
    static void appendChunk(void* user, const void* item);

    FontFormatClient client;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The font format of a plugin");
    std::vector<std::string> extensions;
    std::vector<std::string_view> views;
};

} // namespace haylen::text
