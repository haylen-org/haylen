#include "assets/ContractRequest.hpp"

#include <memory>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "io/LentPackageReader.hpp"

namespace haylen::assets {

AssetClient::Request ContractRequest::ask(const Manager::Request& request) {
    return {.path = request.path, .options = core::VariantJson::fromJson(request.options)};
}

io::PackageReaderClient ContractRequest::lend(std::vector<std::uint8_t> bytes) {
    auto content = std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
    return io::LentPackageReader::lend(std::make_shared<io::MemoryReader>(std::move(content)));
}

} // namespace haylen::assets
