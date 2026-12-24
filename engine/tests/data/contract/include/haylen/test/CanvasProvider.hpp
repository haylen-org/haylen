// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `4d5ee61417d126321415dbf983d79318644b28a2416ba4370a8e605a5464e501`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/test/CanvasClient.hpp"

namespace haylen::test {

// The base of an implementation of `haylen.test.Canvas`, whose object fills the table of the contract with the functions of the class.
class CanvasProvider {
  public:
    virtual ~CanvasProvider() = default;

    CanvasProvider(const CanvasProvider&) = delete;
    CanvasProvider& operator=(const CanvasProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CanvasClient getClient() noexcept {
        return CanvasClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CanvasProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CanvasProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void release() noexcept = 0;

  protected:
    CanvasProvider() = default;

  private:
    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<CanvasProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenTestCanvasTable& getTable() noexcept {
        static constexpr HaylenTestCanvasTable table{.release = &CanvasProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::test
