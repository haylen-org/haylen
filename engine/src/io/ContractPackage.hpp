#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::core {
class ContractError;
}

namespace haylen::io {

// A package that reaches its files through `haylen.io.Package`, such as a package that a plugin of any language mounts, whose name names it in messages, and whose location names an app that it holds as `Package::getLocation` does. It releases the package of the plugin as it ends.
class ContractPackage final : public Package {
  public:
    ContractPackage(PackageClient files, std::string label, std::optional<std::string> origin = std::nullopt) noexcept;
    ~ContractPackage() override;

    ContractPackage(const ContractPackage&) = delete;
    ContractPackage& operator=(const ContractPackage&) = delete;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return name;
    }
    [[nodiscard]] std::optional<std::string> getLocation() const override {
        return location;
    }
    [[nodiscard]] bool exists(std::string_view path) const override;
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override;
    [[nodiscard]] std::unique_ptr<PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override;

  private:
    // Takes each file that the provider writes into the sink of a listing.
    static void collect(void* user, const void* item);
    static void throwWaiting(const core::ContractError& failure);

    PackageClient client;
    std::string name;
    std::optional<std::string> location;
};

} // namespace haylen::io
