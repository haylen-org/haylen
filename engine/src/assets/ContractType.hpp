#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/ContractAsset.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/assets/TypeClient.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::assets {

// An asset type that a plugin adds through `haylen.assets.Types`, as the asset manager adds it next to the types of the engine. Its loads hand out `std::shared_ptr<ContractAsset>` or the object of the engine that its value names, decode on the task pool from a reader of the bytes that the manager read on the I/O pool, and finalize on the frame thread.
class ContractType final {
  public:
    using Description = Manager::Type<std::shared_ptr<ContractAsset>, std::shared_ptr<ContractAsset>, ContractAsset>;

    // Reads what the type is once. Throws `std::invalid_argument` for a type that replaces none and whose name is not the id of a plugin and a dot in front of a name in `camelCase`.
    ContractType(TypeClient type, bool replacing);

    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }

    // The registered type of the engine whose objects the loads hand out, or an empty name for the objects of the plugin.
    [[nodiscard]] const std::string& getValue() const noexcept {
        return value;
    }

    // The type as the asset manager adds it.
    [[nodiscard]] Description describe() const;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    static void collectExtension(void* user, const void* item);
    static void collectOption(void* user, const void* item);
    static void collectDependency(void* user, const void* item);

    [[nodiscard]] static bool isTypeName(std::string_view text) noexcept;

    [[nodiscard]] static std::shared_ptr<ContractAsset> decode(TypeClient type, core::PluginCalls& calls, Manager::Request& request);
    [[nodiscard]] static std::vector<Manager::Dependency> listDependencies(const ContractAsset& asset);
    static void reload(const ContractAsset& asset, Manager::Request& request);

    TypeClient client;
    std::shared_ptr<core::PluginCalls> calls;
    std::string name;
    std::string value;
    bool reloads = false;
    std::vector<std::string> extensions;
    std::vector<std::string> options;
};

} // namespace haylen::assets
