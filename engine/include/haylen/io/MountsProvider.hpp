// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `647666ea4352321337e6d1a3839782d6313c347c304126a84fb893055d4b829d`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/MountsClient.hpp"
#include "haylen/io/PackageClient.hpp"

namespace haylen::io {

// The base of an implementation of `haylen.io.Mounts`, whose object fills the table of the contract with the functions of the class.
class MountsProvider {
  public:
    virtual ~MountsProvider() = default;

    MountsProvider(const MountsProvider&) = delete;
    MountsProvider& operator=(const MountsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MountsClient getClient() noexcept {
        return MountsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view name, PackageClient package, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle mount) = 0;

  protected:
    MountsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject package, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MountsClient::kName, "add", {}}, [&] { *result = static_cast<MountsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), PackageClient(package), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle mount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MountsClient::kName, "remove", {}}, [&] { static_cast<MountsProvider*>(self)->remove(mount); });
    }

    [[nodiscard]] static const HaylenIoMountsTable& getTable() noexcept {
        static constexpr HaylenIoMountsTable table{.add = &MountsProvider::addEntry, .remove = &MountsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::io
