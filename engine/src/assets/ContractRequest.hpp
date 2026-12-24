#pragma once

#include <cstdint>
#include <vector>

#include "haylen/assets/AssetClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::assets {

// What the asset manager hands the asset types and the converters of plugins for one file.
class ContractRequest final {
  public:
    ContractRequest() = delete;

    // The request of a load as a plugin reads it, with its options as a variant, whose path stays valid while the request of the manager lives.
    [[nodiscard]] static AssetClient::Request ask(const Manager::Request& request);

    // A reader of the bytes of the file, which the plugin releases once it is done with it.
    [[nodiscard]] static io::PackageReaderClient lend(std::vector<std::uint8_t> bytes);
};

} // namespace haylen::assets
