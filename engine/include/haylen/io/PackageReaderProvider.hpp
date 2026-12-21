// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `c293ac86187e5dbf8af9cbadabe82f95db533982fc18205d1f3a297ef70996b1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

// The base of an implementation of `haylen.io.PackageReader`, whose object fills the table of the contract with the functions of the class.
class PackageReaderProvider {
  public:
    virtual ~PackageReaderProvider() = default;

    PackageReaderProvider(const PackageReaderProvider&) = delete;
    PackageReaderProvider& operator=(const PackageReaderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PackageReaderClient getClient() noexcept {
        return PackageReaderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PackageReaderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PackageReaderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t getSize() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t read(std::uint64_t offset, varn_dataview* target) = 0;
    virtual void release() noexcept = 0;

  protected:
    PackageReaderProvider() = default;

  private:
    static uint64_t getSizeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<PackageReaderProvider*>(self)->getSize(); });
    }

    static HaylenResult readEntry(void* self, uint64_t offset, varn_dataview* target, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<PackageReaderProvider*>(self)->read(offset, target); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<PackageReaderProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenIoPackageReaderTable& getTable() noexcept {
        static constexpr HaylenIoPackageReaderTable table{.getSize = &PackageReaderProvider::getSizeEntry, .read = &PackageReaderProvider::readEntry, .release = &PackageReaderProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::io
