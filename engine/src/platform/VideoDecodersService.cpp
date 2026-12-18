#include "platform/VideoDecodersService.hpp"

#include <memory>
#include <utility>

#include "io/ContractPackageReader.hpp"
#include "platform/VideoDecoderService.hpp"

namespace haylen::platform {

VideoDecodersService::VideoDecodersService(Open opener) noexcept : openDecoder(std::move(opener)) {}

// The reader of the contract owns the lent file from the start, so a decoder that fails to open releases it as it ends.
VideoDecoderClient VideoDecodersService::open(io::PackageReaderClient file, std::string_view path) {
    auto reader = std::make_shared<io::ContractPackageReader>(file);
    std::unique_ptr<NativeVideoDecoder> decoder = openDecoder(reader, path);
    return VideoDecoderService::lend(std::move(decoder), std::move(reader));
}

} // namespace haylen::platform
