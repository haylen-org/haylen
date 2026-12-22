#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/ContractAsset.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/assets/TypeClient.hpp"

namespace haylen::assets {

// An asset type that a plugin adds through `haylen.assets.Types`, as the asset manager adds it next to the types of the engine. Its loads hand out `std::shared_ptr<ContractAsset>`, decode on the task pool from a reader of the bytes that the manager read on the I/O pool, and finalize on the frame thread.
class ContractType final {
  public:
    using Description = Manager::Type<std::shared_ptr<ContractAsset>, std::shared_ptr<ContractAsset>, ContractAsset>;

    // Reads what the type is once. Throws `std::invalid_argument` for a name without the id of a plugin and a dot in front of a name in `camelCase`, and for an extension that is not one dot followed by a name.
    explicit ContractType(TypeClient type);

    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }

    // The type as the asset manager adds it.
    [[nodiscard]] Description describe() const;

  private:
    static void collectExtension(void* user, const void* item);
    static void collectOption(void* user, const void* item);
    static void collectDependency(void* user, const void* item);

    [[nodiscard]] static bool isTypeName(std::string_view text) noexcept;

    // The request of a load as the plugin reads it, with its options as a variant, whose path stays valid while the request of the manager lives.
    [[nodiscard]] static AssetClient::Request ask(const Manager::Request& request);

    // A reader of the bytes of the file, which the plugin releases once it is done with it.
    [[nodiscard]] static io::PackageReaderClient lend(std::vector<std::uint8_t> bytes);

    [[nodiscard]] static std::shared_ptr<ContractAsset> decode(TypeClient type, Manager::Request& request);
    [[nodiscard]] static std::vector<Manager::Dependency> listDependencies(const ContractAsset& asset);
    static void reload(const ContractAsset& asset, Manager::Request& request);

    TypeClient client;
    std::string name;
    bool reloads = false;
    std::vector<std::string> extensions;
    std::vector<std::string> options;
};

} // namespace haylen::assets
