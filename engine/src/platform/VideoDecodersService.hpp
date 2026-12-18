#pragma once

#include <functional>
#include <memory>
#include <string_view>

#include "haylen/io/PackageReader.hpp"
#include "haylen/platform/VideoDecodersProvider.hpp"
#include "platform/NativeVideoDecoder.hpp"

namespace haylen::platform {

// Provides `haylen.platform.VideoDecoders` for a platform of the engine from the function that opens its decoder, such as AVFoundation on Apple platforms. The function reads the file through the reader that the caller lends, and throws `std::runtime_error` for a file that the platform cannot decode.
class VideoDecodersService final : public VideoDecodersProvider {
  public:
    using Open = std::function<std::unique_ptr<NativeVideoDecoder>(std::shared_ptr<io::PackageReader> file, std::string_view path)>;

    explicit VideoDecodersService(Open opener) noexcept;

    [[nodiscard]] VideoDecoderClient open(io::PackageReaderClient file, std::string_view path) override;

  private:
    Open openDecoder;
};

} // namespace haylen::platform
