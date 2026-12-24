// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `de76e63c1590eca6c562cece46c9dd0f59c5f05a063274e08859ea079ab52a4a`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VectorFormatClient.hpp"
#include "haylen/graphics/VectorPictureClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.VectorFormat`, whose object fills the table of the contract with the functions of the class.
class VectorFormatProvider {
  public:
    virtual ~VectorFormatProvider() = default;

    VectorFormatProvider(const VectorFormatProvider&) = delete;
    VectorFormatProvider& operator=(const VectorFormatProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VectorFormatClient getClient() noexcept {
        return VectorFormatClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VectorFormatProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VectorFormatProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listExtensions(HaylenSink extensions) noexcept = 0;
    [[nodiscard]] virtual bool recognizes(std::span<const std::byte> file) = 0;
    [[nodiscard]] virtual VectorPictureClient open(std::span<const std::byte> file) = 0;

  protected:
    VectorFormatProvider() = default;

  private:
    static void listExtensionsEntry(void* self, HaylenSink extensions) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<VectorFormatProvider*>(self)->listExtensions(extensions); });
    }

    static HaylenResult recognizesEntry(void* self, HaylenBytes file, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<VectorFormatProvider*>(self)->recognizes(haylen::core::ContractValues::fromC(file)); });
    }

    static HaylenResult openEntry(void* self, HaylenBytes file, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<VectorFormatProvider*>(self)->open(haylen::core::ContractValues::fromC(file)).getObject(); });
    }

    [[nodiscard]] static const HaylenGraphicsVectorFormatTable& getTable() noexcept {
        static constexpr HaylenGraphicsVectorFormatTable table{.listExtensions = &VectorFormatProvider::listExtensionsEntry, .recognizes = &VectorFormatProvider::recognizesEntry, .open = &VectorFormatProvider::openEntry};
        return table;
    }
};

} // namespace haylen::graphics
