#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/DecoderClient.hpp"
#include "haylen/core/PluginCalls.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/PackageReaderProvider.hpp"

namespace haylen::audio {

// A decoder of sound files that a plugin adds through `haylen.audio.Decoders`, which the decoders of the engine ask like any other.
class ContractDecoder final : public Decoder {
  public:
    // Lists the extensions of the decoder once. Throws `std::invalid_argument` for a decoder without extensions or with an extension that does not start with a dot.
    explicit ContractDecoder(DecoderClient decoder);

    [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override;
    [[nodiscard]] bool recognizes(io::PackageReader& reader) const override;
    [[nodiscard]] std::unique_ptr<Stream> open(std::shared_ptr<io::PackageReader> reader) const override;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    // A file lent to the decoder for one call, which the decoder never releases, since it ends with the call.
    class Borrowed final : public io::PackageReaderProvider {
      public:
        explicit Borrowed(io::PackageReader& file) noexcept : reader(file) {}

        [[nodiscard]] std::uint64_t getSize() noexcept override;
        [[nodiscard]] std::uint64_t read(std::uint64_t offset, varn_dataview* target) override;
        [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override;
        void release() noexcept override {}

      private:
        io::PackageReader& reader;
    };

    static void collect(void* user, const void* item);

    DecoderClient client;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The sound decoder of a plugin");
    std::vector<std::string> extensions;
    std::vector<std::string_view> views;
};

} // namespace haylen::audio
