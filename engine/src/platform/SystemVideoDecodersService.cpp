#include "platform/SystemVideoDecodersService.hpp"

#include <memory>
#include <utility>

#include "io/ContractPackageReader.hpp"
#include "platform/VideoReaderService.hpp"

namespace haylen::platform {

SystemVideoDecodersService::SystemVideoDecodersService(Open opener) noexcept : openDecoder(std::move(opener)) {}

// The reader of the contract owns the lent file from the start, so a decoder that fails to open releases it as it ends.
VideoReaderClient SystemVideoDecodersService::open(io::PackageReaderClient file, std::string_view path) {
    auto reader = std::make_shared<io::ContractPackageReader>(file);
    std::unique_ptr<NativeVideoDecoder> decoder = openDecoder(reader, path);
    return VideoReaderService::lend(std::move(decoder), std::move(reader));
}

} // namespace haylen::platform
