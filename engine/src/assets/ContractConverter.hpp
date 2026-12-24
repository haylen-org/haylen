#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/assets/ConverterClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::assets {

// A converter that a plugin adds through `haylen.assets.Types`, as the asset manager runs it before the reader of an asset type.
class ContractConverter final {
  public:
    explicit ContractConverter(ConverterClient converter) : client(converter) {}

    // Converts the bytes of a request, which the plugin reads through a reader. Throws `LoadError` for options that the converter refuses and `std::runtime_error` for a file that does not convert or that converts into more bytes than a whole read of a package holds.
    [[nodiscard]] std::vector<std::uint8_t> convert(Manager::Request& request) const;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    // The converted bytes, which stop growing at the bound of a whole read, and whether the converter wrote past it.
    struct Written {
        std::vector<std::uint8_t> bytes;
        bool tooLarge = false;
    };

    static void appendChunk(void* user, const void* item);

    ConverterClient client;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The converter of a plugin");
};

} // namespace haylen::assets
